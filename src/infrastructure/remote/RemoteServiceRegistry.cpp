#include "infrastructure/remote/RemoteServiceRegistry.h"

#include <QEventLoop>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QPointer>
#include <QTimer>
#include <QUrlQuery>
#include <QUuid>

namespace Library::Infrastructure {
using namespace Application;
using namespace Network;
namespace {
OperationResult unavailable()
{
    return OperationResult::failure("无法连接服务器，请检查地址和网络。", ErrorCode::Unavailable);
}

template<class T> std::optional<T> optional(const Reply &reply)
{
    T item{};
    if (!reply.result.ok || !decode(reply.data, item)) return std::nullopt;
    return item;
}

template<class T> OperationResult loadInto(const Reply &reply, T &out)
{
    if (!reply.result.ok) return reply.result;
    return decode(reply.data, out) ? reply.result : invalidResponse();
}

QJsonObject pageParams(const BookQuery &query, const PageRequest &page)
{
    auto p = encode(query).toObject();
    p["page"] = page.page;
    p["pageSize"] = page.pageSize;
    return p;
}
} // namespace

RemoteServiceRegistry::RemoteServiceRegistry(const QString &baseUrl) : endpoint(baseUrl.trimmed())
{
    while (endpoint.endsWith('/')) endpoint.chop(1);
}

ServiceRegistry RemoteServiceRegistry::registry()
{
    return {*this, *this, *this, *this, *this, *this, *this, *this, *this, *this, this};
}

bool RemoteServiceRegistry::validEndpoint(const QString &endpoint)
{
    const QUrl url(endpoint, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || url.hasQuery() || url.hasFragment()
        || !url.userInfo().isEmpty()) return false;
    return url.scheme() == "https" || (url.scheme() == "http" &&
        (url.host() == "127.0.0.1" || url.host() == "localhost" || url.host() == "::1"));
}

void RemoteServiceRegistry::send(QString route, QJsonObject params, QObject *context,
                                 Callback callback) const
{
    if (!validEndpoint(endpoint) || QDateTime::currentMSecsSinceEpoch() < backoffUntil) {
        callback(unavailable());
        return;
    }
    if (!http) http = std::make_unique<QNetworkAccessManager>();
    const auto method = route.section(' ', 0, 0).toLatin1();
    QUrl url(endpoint + "/api/v1" + route.section(' ', 1));
    QByteArray body;
    if (method == "GET") {
        QUrlQuery query;
        for (auto i = params.begin(); i != params.end(); ++i)
            query.addQueryItem(i.key(), QString::fromLatin1(QUrl::toPercentEncoding(i.value().toVariant().toString())));
        url.setQuery(query);
    } else {
        body = QJsonDocument(params).toJson(QJsonDocument::Compact);
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    if (method != "GET") request.setRawHeader("Idempotency-Key", QUuid::createUuid().toByteArray());
    if (!token.isEmpty()) request.setRawHeader("Authorization", "Bearer " + token.toLatin1());
    auto *reply = http->sendCustomRequest(request, method, body);
    QTimer::singleShot(12000, reply, [reply] { if (!reply->isFinished()) reply->abort(); });
    QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QObject::connect(reply, &QNetworkReply::finished, context,
        [this, reply, callback, method, tokenAtSend = token] {
            if (tokenAtSend != token) {
                callback(OperationResult::failure("会话已切换。", ErrorCode::Unauthenticated));
                return;
            }
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (!status) {
                backoffUntil = QDateTime::currentMSecsSinceEpoch() + 1500;
                auto op = unavailable();
                if (method != "GET") op.message += " 操作结果未确认，请刷新后核对。";
                callback(op);
                return;
            }
            callback(Reply::parse(reply->readAll(), status));
        });
}

// Adapter for existing return-value facades. Suppress reentrant clicks and polling while
// waiting. Login, catalog, covers and background synchronization use send() directly.
Reply RemoteServiceRegistry::call(const QString &route, const QJsonObject &params) const
{
    if (waiting || !validEndpoint(endpoint)) return unavailable();
    QEventLoop loop;
    Reply reply = unavailable();
    bool done = false;
    waiting = true;
    send(route, params, &loop, [&](Reply r) {
        reply = r;
        done = true;
        loop.quit();
    });
    if (!done) loop.exec(QEventLoop::ExcludeUserInputEvents);
    waiting = false;
    if (reply.result.ok && !route.startsWith("GET ") && !route.endsWith("/search")) {
        cachedBooks.reset();
        covers.clear();
    }
    return reply;
}

OperationResult RemoteServiceRegistry::acceptLogin(const Reply &reply, Session &session)
{
    session = {};
    token.clear();
    currentSession = {};
    covers.clear();
    cachedBooks.reset();
    catalogRevision = -1;
    settings = {};
    if (!reply.result.ok) return reply.result;
    const auto data = reply.data.toObject();
    Session actor;
    if (!decode(data["user"], actor) || !actor.authenticated || data["token"].toString().isEmpty())
        return invalidResponse();
    token = data["token"].toString();
    session = currentSession = actor;
    return reply.result;
}

OperationResult RemoteServiceRegistry::authenticate(const QString &username, const QString &password,
                                                    Session &session)
{
    return acceptLogin(call("POST /auth/login", {{"username", username}, {"password", password}}), session);
}

void RemoteServiceRegistry::loginAsync(const QString &username, const QString &password,
                                       QObject *context, LoginCallback callback)
{
    send("POST /auth/login", {{"username", username}, {"password", password}}, context,
         [this, callback](Reply reply) {
             Session actor;
             auto result = acceptLogin(reply, actor);
             callback(result, actor);
         });
}

void RemoteServiceRegistry::logout()
{
    if (loggedIn()) call("POST /auth/logout");
    token.clear();
    currentSession = {};
    settings = {};
    cachedBooks.reset();
    covers.clear();
}

OperationResult RemoteServiceRegistry::verifyPassword(const Session &, const QString &password) const
{
    return call("POST /auth/verify", {{"password", password}}).result;
}

OperationResult RemoteServiceRegistry::changeOwnPassword(const QString &current, const QString &password)
{
    return call("PUT /auth/password", {{"currentPassword", current}, {"password", password}}).result;
}

void RemoteServiceRegistry::poll(QObject *context, std::function<void(OperationResult, DataRevisions)> callback)
{
    const auto previousToken = token;
    send("GET /revisions", {}, context, [this, previousToken, callback](Reply reply) {
        if (previousToken != token) return;
        DataRevisions revisions;
        auto op = loadInto(reply, revisions);
        if (op.ok && catalogRevision != revisions.core) {
            cachedBooks.reset();
            catalogRevision = revisions.core;
            covers.clear();
        }
        callback(op, revisions);
    });
}

void RemoteServiceRegistry::catalogAsync(QObject *context, std::function<void(QueryResult<Book>)> callback)
{
    fetchPage(context, 1, {}, callback);
}

void RemoteServiceRegistry::fetchPage(QObject *context, int page, QList<Book> items,
                                      std::function<void(QueryResult<Book>)> callback)
{
    send("GET /books", pageParams({}, {page, PageRequest::MaximumPageSize}), context,
         [this, context, page, items = std::move(items), callback](Reply reply) mutable {
             auto result = readList<Book>(reply);
             if (!result.ok) return callback(result);
             items.append(result.items);
             if (!result.items.isEmpty() && items.size() < result.totalItems)
                 return fetchPage(context, page + 1, std::move(items), callback);
             result.items = std::move(items);
             callback(result);
         });
}

void RemoteServiceRegistry::coverAsync(int id, QObject *context, std::function<void(QByteArray)> callback)
{
    if (auto bytes = covers.object(id)) return callback(*bytes);
    send(QString("GET /books/%1/cover").arg(id), {}, context,
         [this, id, callback, revision = catalogRevision](Reply reply) {
             const auto bytes = optional<QByteArray>(reply);
             if (bytes && revision == catalogRevision) {
                 covers.insert(id, new QByteArray(*bytes), int(bytes->size() / 1024) + 1);
                 callback(*bytes);
             } else callback({});
         });
}

bool RemoteServiceRegistry::canManageBooks(const Session &s) const
{
    return s.authenticated && s.role == WorkerRole::Librarian;
}

bool RemoteServiceRegistry::canManageReaders(const Session &s) const { return canManageBooks(s); }
bool RemoteServiceRegistry::canManageWorkers(const Session &s) const
{
    return s.authenticated && s.role == WorkerRole::Administrator;
}
bool RemoteServiceRegistry::canManageAdministrators(const Session &s) const
{
    return canManageWorkers(s) && s.isSuperAdmin;
}
bool RemoteServiceRegistry::canManageWorker(const Session &s, const Worker &target) const
{
    return canManageWorkers(s) && (target.role != WorkerRole::Administrator || s.isSuperAdmin);
}
bool RemoteServiceRegistry::canViewStatistics(const Session &s) const
{
    return canManageBooks(s) || canManageWorkers(s);
}

QueryResult<Book> RemoteServiceRegistry::searchBooks(const BookQuery &query, const PageRequest &page) const
{
    return readList<Book>(call("GET /books", pageParams(query, page)));
}

QueryResult<Book> RemoteServiceRegistry::searchAllBooks(const BookQuery &query) const
{
    return loadAllPages<Book>([&](const PageRequest &page, PageResult<Book> &out) {
        auto result = searchBooks(query, page);
        if (!result.ok) return OperationResult::failure(result.message, result.code);
        out = result.page();
        return OperationResult::success();
    });
}

QueryResult<Book> RemoteServiceRegistry::allBooks() const
{
    if (cachedBooks) return *cachedBooks;
    const auto books = searchAllBooks({});
    if (books.ok) cachedBooks = books;
    return books;
}

QueryResult<Reader> RemoteServiceRegistry::allReaders() const
{
    if (currentSession.role == WorkerRole::Reader && loggedIn()) {
        Reader self;
        auto op = loadInto(call("GET /readers/self"), self);
        if (!op.ok) return QueryResult<Reader>::failure(op);
        return QueryResult<Reader>::success({self}, {}, 1);
    }
    return allReaders(QString());
}

OperationResult RemoteServiceRegistry::addBook(const Session &, const Book &book)
{
    return call("POST /books", encode(book).toObject()).result;
}

OperationResult RemoteServiceRegistry::updateBook(const Session &, const Book &book)
{
    return call(QString("PUT /books/%1").arg(book.id), encode(book).toObject()).result;
}

OperationResult RemoteServiceRegistry::removeBook(const Session &, int bookId)
{
    return call(QString("DELETE /books/%1").arg(bookId)).result;
}

OperationResult RemoteServiceRegistry::archiveBook(const Session &, int bookId)
{
    return call("POST /books/archive", {{"id", bookId}}).result;
}

OperationResult RemoteServiceRegistry::restoreBook(const Session &, int bookId)
{
    return call("POST /books/restore", {{"id", bookId}}).result;
}

std::optional<Book> RemoteServiceRegistry::findBook(int bookId) const
{
    return optional<Book>(call(QString("GET /books/%1").arg(bookId)));
}

QueryResult<StockSummary> RemoteServiceRegistry::summary() const
{
    return readList<StockSummary>(call("GET /books/summary"));
}

QStringList RemoteServiceRegistry::categoryOptions() const
{
    return optional<QStringList>(call("GET /categories/options")).value_or(QStringList{});
}

QueryResult<Kind> RemoteServiceRegistry::queryKinds(bool enabledOnly) const
{
    return readList<Kind>(call("GET /categories", {{"enabledOnly", enabledOnly}}));
}

OperationResult RemoteServiceRegistry::saveKind(const Session &, const Kind &kind)
{
    return call("PUT /categories", encode(kind).toObject()).result;
}

OperationResult RemoteServiceRegistry::disableKind(const Session &, int kindId)
{
    return call("POST /categories/disable", {{"id", kindId}}).result;
}

OperationResult RemoteServiceRegistry::enableKind(const Session &, int kindId)
{
    return call("POST /categories/enable", {{"id", kindId}}).result;
}

OperationResult RemoteServiceRegistry::removeKind(const Session &, int kindId)
{
    return call("DELETE /categories", {{"id", kindId}}).result;
}

std::optional<Kind> RemoteServiceRegistry::findKind(int kindId) const
{
    return optional<Kind>(call("GET /categories/find", {{"id", kindId}}));
}

std::optional<Kind> RemoteServiceRegistry::findKindByName(const QString &name) const
{
    return optional<Kind>(call("GET /categories/by-name", {{"name", name}}));
}

int RemoteServiceRegistry::bookCount(const QString &kindName) const
{
    return optional<int>(call("GET /categories/count", {{"name", kindName}})).value_or(int{});
}

OperationResult RemoteServiceRegistry::borrowBook(const Session &, int readerId, int bookId)
{
    return call("POST /loans/borrow", {{"readerId", readerId}, {"bookId", bookId}}).result;
}

OperationResult RemoteServiceRegistry::returnBook(const Session &, int readerId, int bookId)
{
    return call("POST /loans/return", {{"readerId", readerId}, {"bookId", bookId}}).result;
}

OperationResult RemoteServiceRegistry::renewBook(const Session &, int readerId, int bookId)
{
    return call("POST /loans/renew", {{"readerId", readerId}, {"bookId", bookId}}).result;
}

QueryResult<Loan> RemoteServiceRegistry::currentLoans(const Session &, int readerId) const
{
    return readList<Loan>(call("GET /loans/current", {{"readerId", readerId}}));
}

OperationResult RemoteServiceRegistry::reserveBook(const Session &, int readerId, int bookId)
{
    return call("POST /reservations", {{"readerId", readerId}, {"bookId", bookId}}).result;
}

OperationResult RemoteServiceRegistry::cancelReservation(const Session &, int reservationId)
{
    return call("DELETE /reservations", {{"id", reservationId}}).result;
}

QueryResult<Reservation> RemoteServiceRegistry::reservations(const Session &, int readerId) const
{
    return readList<Reservation>(call("GET /reservations", {{"readerId", readerId}}));
}

QueryResult<LoanView> RemoteServiceRegistry::searchLoans(const Session &, const BorrowQuery &query) const
{
    return readList<LoanView>(call("GET /loans", encode(query).toObject()));
}

QueryResult<LoanOverview> RemoteServiceRegistry::overview(const Session &, int readerId) const
{
    return readList<LoanOverview>(call("GET /loans/overview", {{"readerId", readerId}}));
}

int RemoteServiceRegistry::queuePosition(int bookId, int reservationId) const
{
    return optional<int>(call("GET /reservations/position", {{"bookId", bookId}, {"id", reservationId}})).value_or(int{});
}

QString RemoteServiceRegistry::readerLabel(int readerId) const
{
    return optional<QString>(call("GET /loans/reader", {{"readerId", readerId}})).value_or(QString{});
}

QString RemoteServiceRegistry::bookLabel(int bookId) const
{
    return optional<QString>(call("GET /loans/book", {{"bookId", bookId}})).value_or(QString{});
}

QueryResult<Reader> RemoteServiceRegistry::allReaders(const QString &keyword) const
{
    return readList<Reader>(call("GET /readers", {{"keyword", keyword}}));
}

QueryResult<Reader> RemoteServiceRegistry::searchReaders(const QString &keyword, const PageRequest &page) const
{
    return readList<Reader>(call("POST /readers/search", {{"keyword", keyword}, {"request", encode(page)}}));
}

QueryResult<Reader> RemoteServiceRegistry::blacklistedReaders() const
{
    return readList<Reader>(call("GET /readers/blacklist"));
}

OperationResult RemoteServiceRegistry::saveReader(const Session &, const Reader &reader)
{
    return call("PUT /readers", {{"reader", encode(reader)}}).result;
}

OperationResult RemoteServiceRegistry::setReaderEnabled(const Session &, int readerId, bool enabled)
{
    return call("POST /readers/enabled", {{"id", readerId}, {"enabled", enabled}}).result;
}

OperationResult RemoteServiceRegistry::setReaderBlacklisted(const Session &, int readerId, bool blacklisted)
{
    return call("POST /readers/blacklist", {{"id", readerId}, {"blacklisted", blacklisted}}).result;
}

OperationResult RemoteServiceRegistry::changeReaderPassword(const Session &, int readerId, const QString &password)
{
    return call("PUT /readers/password", {{"id", readerId}, {"password", password}}).result;
}

OperationResult RemoteServiceRegistry::createReader(const Session &, Reader reader, const QString &password)
{
    return call("POST /readers", {{"reader", encode(reader)}, {"password", password}}).result;
}

std::optional<Reader> RemoteServiceRegistry::findReader(int readerId) const
{
    return optional<Reader>(call("GET /readers/find", {{"id", readerId}}));
}

QueryResult<Worker> RemoteServiceRegistry::allWorkers() const
{
    return readList<Worker>(call("GET /workers"));
}

QueryResult<Worker> RemoteServiceRegistry::searchWorkers(const WorkerQuery &query, const PageRequest &page) const
{
    return readList<Worker>(call("POST /workers/search", {{"query", encode(query)}, {"request", encode(page)}}));
}

QueryResult<WorkerSummary> RemoteServiceRegistry::workerSummary() const
{
    return readList<WorkerSummary>(call("GET /workers/summary"));
}

OperationResult RemoteServiceRegistry::saveWorker(const Session &, const Worker &worker)
{
    return call("PUT /workers", {{"worker", encode(worker)}}).result;
}

OperationResult RemoteServiceRegistry::setWorkerEnabled(const Session &, int workerId, bool enabled)
{
    return call("POST /workers/enabled", {{"id", workerId}, {"enabled", enabled}}).result;
}

OperationResult RemoteServiceRegistry::changeWorkerPassword(const Session &, int workerId, const QString &password)
{
    return call("PUT /workers/password", {{"id", workerId}, {"password", password}}).result;
}

OperationResult RemoteServiceRegistry::createWorker(const Session &, Worker worker, const QString &password)
{
    return call("POST /workers", {{"worker", encode(worker)}, {"password", password}}).result;
}

std::optional<Worker> RemoteServiceRegistry::findWorker(int workerId) const
{
    return optional<Worker>(call("GET /workers/find", {{"id", workerId}}));
}

QueryResult<Statistics> RemoteServiceRegistry::summary(const Session &) const
{
    return readList<Statistics>(call("GET /statistics"));
}

QueryResult<QPair<QDate, int>> RemoteServiceRegistry::dailyBorrows(const Session &, int days) const
{
    return readList<QPair<QDate, int>>(call("GET /statistics/daily", {{"days", days}}));
}

QueryResult<QPair<QString, int>> RemoteServiceRegistry::topBooks(const Session &, int limit) const
{
    return readList<QPair<QString, int>>(call("GET /statistics/books", {{"limit", limit}}));
}

QueryResult<QPair<QString, int>> RemoteServiceRegistry::topCategories(const Session &, int limit) const
{
    return readList<QPair<QString, int>>(call("GET /statistics/categories", {{"limit", limit}}));
}

QueryResult<Notice> RemoteServiceRegistry::all() const
{
    return readList<Notice>(call("GET /notices"));
}

OperationResult RemoteServiceRegistry::add(const Session &, const QString &title, const QString &content)
{
    return call("POST /notices", {{"title", title}, {"content", content}}).result;
}

OperationResult RemoteServiceRegistry::update(const Session &, int id, const QString &title, const QString &content)
{
    return call("PUT /notices", {{"id", id}, {"title", title}, {"content", content}}).result;
}

OperationResult RemoteServiceRegistry::remove(const Session &, int id)
{
    return call("DELETE /notices", {{"id", id}}).result;
}

OperationResult RemoteServiceRegistry::setPublished(const Session &, int id, bool published)
{
    return call("POST /notices/publish", {{"id", id}, {"published", published}}).result;
}

QueryResult<AuditEntry> RemoteServiceRegistry::entries() const
{
    return readList<AuditEntry>(call("GET /audit"));
}

OperationResult RemoteServiceRegistry::clear(const Session &)
{
    return call("DELETE /audit").result;
}

OperationResult RemoteServiceRegistry::load(const Session &, DashboardSnapshot &snapshot) const
{
    return loadInto(call("GET /dashboard"), snapshot);
}

OperationResult RemoteServiceRegistry::load(const Session &, NotificationSnapshot &snapshot) const
{
    return loadInto(call("GET /notifications"), snapshot);
}

OperationResult RemoteServiceRegistry::reload()
{
    return loadInto(call("GET /settings"), settings);
}
SystemInformation RemoteServiceRegistry::information() const { return settings; }

OperationResult RemoteServiceRegistry::updateInformation(const Session &, const SystemInformation &info)
{
    auto op = call("PUT /settings", encode(info).toObject()).result;
    if (op.ok) settings = info;
    return op;
}

OperationResult RemoteServiceRegistry::sendDueReminder(const Session &, const QList<LoanReminder> &,
                                                        const QList<LoanReminder> &, int &count)
{
    count = 0;
    return loadInto(call("POST /notices/reminders"), count);
}

OperationResult RemoteServiceRegistry::record(const Session &, const QString &, const QString &)
{
    // Actions are recorded by the server after successful execution.
    return OperationResult::failure("远程日志由服务器生成。", ErrorCode::Forbidden);
}

} // namespace Library::Infrastructure
