#include "server/Api.h"
#include "infrastructure/ApplicationServices.h"
#include "infrastructure/mysql/DataRevisionReader.h"

#include <QCryptographicHash>
#include <QDebug>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSqlQuery>
#include <QSqlDatabase>
#include <QRegularExpression>
#include <mutex>
#include <shared_mutex>

namespace Library::Server {
using namespace Network;
using Infrastructure::ApplicationServices;
namespace {

Reply fail(ErrorCode code, const QString &message)
{
    return OperationResult::failure(message, code);
}

Reply invalid() { return fail(ErrorCode::Validation, "请求参数无效。"); }
Reply denied() { return fail(ErrorCode::Forbidden, "当前账号没有该权限。"); }
Reply expired() { return fail(ErrorCode::Unauthenticated, "登录已过期，请重新登录。"); }
Reply missing() { return fail(ErrorCode::NotFound, "记录或接口不存在。"); }

template<class T> Reply value(const T &item)
{
    return {OperationResult::success(), encode(item)};
}

template<class T> Reply found(const std::optional<T> &item)
{
    return item ? value(*item) : missing();
}

QByteArray fingerprint(const QJsonObject &obj)
{
    return QCryptographicHash::hash(QJsonDocument(obj).toJson(QJsonDocument::Compact),
                                    QCryptographicHash::Sha256).toHex();
}

QString versionOf(Book book)
{
    book.version.clear();
    return QString::fromLatin1(fingerprint(encode(book).toObject()));
}

QString makeToken()
{
    quint32 words[8];
    QRandomGenerator::system()->fillRange(words);
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(words), sizeof words).toHex());
}

struct Login {
    Session actor;
    QByteArray credential;
    qint64 expires;
};

struct SavedWrite {
    QByteArray digest;
    Reply reply;
    qint64 expires;
};

// Concurrent reads, serialized state changes and replay checks within one server process.
std::shared_mutex gate;
QHash<QString, Login> sessions;
QHash<QString, SavedWrite> completed;
QHash<QString, QList<qint64>> failures;

template<class Map> void prune(Map &map, qint64 now)
{
    for (auto i = map.begin(); i != map.end(); )
        if (i->expires <= now) i = map.erase(i);
        else ++i;
}

OperationResult checkAccount(ApplicationServices &db, const Session &actor, QByteArray &credential)
{
    AuthenticationAccount account;
    auto loaded = db.authenticationRepository.findAccount(actor.username, account);
    if (!loaded.ok && loaded.code != ErrorCode::NotFound) return loaded;
    if (!loaded.ok || account.workerAccount != (actor.role != WorkerRole::Reader))
        return expired().result;
    if (account.workerAccount) {
        const auto &w = account.worker;
        if (!w.enabled || w.id != actor.userId || w.role != actor.role
            || w.isSuperAdmin != actor.isSuperAdmin) return expired().result;
        credential = w.passwordHash;
    } else {
        const auto &r = account.reader;
        if (!r.enabled || r.blacklisted || r.id != actor.userId) return expired().result;
        credential = r.passwordHash;
    }
    return OperationResult::success();
}

void audit(ApplicationServices &db, const Session &actor, const QString &action, const QString &detail)
{
    const auto logged = db.auditService.record(actor, action, detail);
    if (!logged.ok) qWarning() << "Audit append failed:" << logged.message;
}

Reply login(ApplicationServices &db, const Request &req, qint64 now)
{
    const auto username = req.params["username"].toString().trimmed();
    const auto password = req.params["password"].toString();
    if (username.isEmpty() || password.isEmpty() || username.size() > 128 || password.size() > 1024)
        return invalid();
    prune(sessions, now);
    for (auto i = failures.begin(); i != failures.end();) {
        while (!i->isEmpty() && i->first() <= now - 60) i->removeFirst();
        if (i->isEmpty()) i = failures.erase(i);
        else ++i;
    }
    const auto key = req.peer + "/" + username.toCaseFolded();
    if (failures.value(key).size() >= 8 || failures.size() >= 1024 || sessions.size() >= 4096)
        return fail(ErrorCode::Forbidden, "请求过于频繁，请稍后重试。");
    Session actor;
    auto auth = db.authService.authenticate(username, password, actor);
    if (!auth.ok) {
        if (auth.code == ErrorCode::Persistence || auth.code == ErrorCode::Unavailable) return auth;
        failures[key].append(now);
        return fail(ErrorCode::Unauthenticated, "账号或密码无效，或账号不可用。");
    }
    failures.remove(key);
    QByteArray credential;
    if (auto checked = checkAccount(db, actor, credential); !checked.ok) return checked;
    const auto token = makeToken();
    sessions.insert(token, {actor, credential, now + 7200});
    audit(db, actor, "登录", actor.username);
    return {OperationResult::success(), QJsonObject{{"token", token}, {"expiresIn", 7200},
                                                     {"user", encode(actor)}}};
}

Reply books(ApplicationServices &db, const Session &actor, const QString &route, const QJsonObject &p)
{
    auto &b = db.bookService;
    const bool manager = db.authService.canManageBooks(actor);
    if (route == "GET /books") {
        const PageRequest page{p.value("page").toInt(1), p.value("pageSize").toInt(20)};
        BookQuery filter{p["keyword"].toString(), p["kindName"].toString(),
                         p["onlyAvailable"].toBool(), manager && p["includeArchived"].toBool()};
        return listReply(db.bookRepository.catalog(filter, page));
    }
    if (route == "GET /books/summary") return listReply(b.summary());
    if (route == "GET /categories/options") return value(b.categoryOptions());
    if (route == "GET /categories") return listReply(b.queryKinds(!manager || p["enabledOnly"].toBool()));
    static const QRegularExpression detail("^(GET|PUT|DELETE) /books/([1-9][0-9]*)(/cover)?$");
    const auto match = detail.match(route);
    if (match.hasMatch()) {
        const int id = match.captured(2).toInt();
        Book book;
        bool exists = false;
        auto op = db.bookRepository.findById(id, book, exists);
        if (!op.ok) return op;
        if (!exists || (book.archived && !manager)) return missing();
        if (match.captured(1) == "GET") {
            if (!match.captured(3).isEmpty()) return value(book.coverData);
            book.version = versionOf(book);
            book.coverPath.clear();
            return value(book);
        }
        if (!manager) return denied();
        if (!match.captured(3).isEmpty()) return missing();
        if (match.captured(1) == "DELETE") return b.removeBook(actor, id);
        Book next;
        if (!decode(p, next) || next.id != id) return invalid();
        if (next.version != versionOf(book))
            return fail(ErrorCode::Conflict, "图书已被其他用户修改，请刷新后重试。");
        next.coverPath.clear();
        return b.updateBook(actor, next);
    }
    if (!manager) return denied();
    const int id = p["id"].toInt();
    if (route == "POST /books") {
        Book book;
        if (!decode(p, book)) return invalid();
        book.coverPath.clear();
        return b.addBook(actor, book);
    }
    if (route == "POST /books/archive") return b.archiveBook(actor, id);
    if (route == "POST /books/restore") return b.restoreBook(actor, id);
    if (route == "GET /categories/find") return found(b.findKind(id));
    if (route == "GET /categories/by-name") return found(b.findKindByName(p["name"].toString()));
    if (route == "GET /categories/count") return value(b.bookCount(p["name"].toString()));
    if (route == "PUT /categories") {
        Kind kind;
        if (!decode(p, kind)) return invalid();
        return b.saveKind(actor, kind);
    }
    if (route == "POST /categories/disable") return b.disableKind(actor, id);
    if (route == "POST /categories/enable") return b.enableKind(actor, id);
    if (route == "DELETE /categories") return b.removeKind(actor, id);
    return missing();
}

Reply loans(ApplicationServices &db, const Session &actor, const QString &route, const QJsonObject &p)
{
    if (actor.role == WorkerRole::Administrator) return denied();
    auto &l = db.loanService;
    int reader = p["readerId"].toInt();
    const int book = p["bookId"].toInt();
    const int id = p["id"].toInt();
    if (actor.role == WorkerRole::Reader) {
        if (reader && reader != actor.userId) return denied();
        reader = actor.userId;
    }
    if (route == "POST /loans/borrow") return l.borrowBook(actor, reader, book);
    if (route == "POST /loans/return") return l.returnBook(actor, reader, book);
    if (route == "POST /loans/renew") return l.renewBook(actor, reader, book);
    if (route == "POST /reservations") return l.reserveBook(actor, reader, book);
    if (route == "DELETE /reservations") return l.cancelReservation(actor, id);
    if (route == "GET /reservations") return listReply(l.reservations(actor, reader));
    if (route == "GET /reservations/position") {
        auto rows = l.reservations(actor, reader);
        if (!rows.ok) return OperationResult::failure(rows.message, rows.code);
        for (const auto &r : rows.items)
            if (r.id == id && r.bookId == book) return value(l.queuePosition(book, id));
        return missing();
    }
    if (route == "GET /loans/current") return listReply(l.currentLoans(actor, reader));
    if (route == "GET /loans/overview") return listReply(l.overview(actor, reader));
    if (route == "GET /loans/reader") return value(l.readerLabel(reader));
    if (route == "GET /loans/book") return value(l.bookLabel(book));
    if (route == "GET /loans") {
        BorrowQuery q{p["keyword"].toString(), reader, p["status"].toInt(), QDate::currentDate()};
        return listReply(l.searchLoans(actor, q));
    }
    return missing();
}

Reply users(ApplicationServices &db, const Session &actor, const QString &route, const QJsonObject &p)
{
    auto &u = db.userService;
    const int id = p["id"].toInt();
    const auto password = p["password"].toString();
    if (password.size() > 1024 || p["currentPassword"].toString().size() > 1024) return invalid();
    if (route == "PUT /auth/password") {
        const auto verified = db.authService.verifyPassword(actor, p["currentPassword"].toString());
        if (!verified.ok) return verified;
        return actor.role == WorkerRole::Reader
            ? u.changeReaderPassword(actor, actor.userId, password)
            : u.changeWorkerPassword(actor, actor.userId, password);
    }
    if (route == "GET /readers/blacklist" && actor.role == WorkerRole::Administrator)
        return listReply(u.blacklistedReaders());
    if (route.contains(" /readers")) {
        if (actor.role == WorkerRole::Reader && route == "GET /readers/self")
            return found(u.findReader(actor.userId));
        if (!db.authService.canManageReaders(actor)) return denied();
        if (route == "GET /readers") return listReply(u.allReaders(p["keyword"].toString()));
        if (route == "GET /readers/find") return found(u.findReader(id));
        if (route == "GET /readers/blacklist") return listReply(u.blacklistedReaders());
        if (route == "POST /readers/search") {
            PageRequest page;
            if (!decode(p["request"], page)) return invalid();
            return listReply(u.searchReaders(p["keyword"].toString(), page));
        }
        if (route == "POST /readers/enabled" && p["enabled"].isBool())
            return u.setReaderEnabled(actor, id, p["enabled"].toBool());
        if (route == "POST /readers/blacklist" && p["blacklisted"].isBool())
            return u.setReaderBlacklisted(actor, id, p["blacklisted"].toBool());
        if (route == "PUT /readers/password") return u.changeReaderPassword(actor, id, password);
        Reader r;
        if (!decode(p["reader"], r)) return invalid();
        if (route == "POST /readers") return u.createReader(actor, r, password);
        if (route == "PUT /readers") return u.saveReader(actor, r);
    } else {
        if (!db.authService.canManageWorkers(actor)) return denied();
        if (route == "GET /workers") return listReply(u.allWorkers());
        if (route == "GET /workers/find") return found(u.findWorker(id));
        if (route == "GET /workers/summary") return listReply(u.workerSummary());
        if (route == "POST /workers/search") {
            WorkerQuery q;
            PageRequest page;
            if (!decode(p["query"], q) || !decode(p["request"], page)) return invalid();
            return listReply(u.searchWorkers(q, page));
        }
        if (route == "POST /workers/enabled" && p["enabled"].isBool())
            return u.setWorkerEnabled(actor, id, p["enabled"].toBool());
        if (route == "PUT /workers/password") {
            if (id == actor.userId) return denied();
            return u.changeWorkerPassword(actor, id, password);
        }
        Worker w;
        if (!decode(p["worker"], w)) return invalid();
        if (route == "POST /workers") return u.createWorker(actor, w, password);
        if (route == "PUT /workers") return u.saveWorker(actor, w);
    }
    return missing();
}
} // namespace
} // namespace Library::Server

namespace Library::Server {
namespace {
Reply execute(ApplicationServices &db, const Session &actor, const Request &req)
{
    const auto &route = req.route;
    const auto &p = req.params;
    const bool admin = db.authService.canManageWorkers(actor);
    if (route == "GET /auth/me") return value(actor);
    if (route == "POST /auth/verify") {
        if (p["password"].toString().size() > 1024) return invalid();
        return db.authService.verifyPassword(actor, p["password"].toString());
    }
    if (route == "POST /auth/logout") {
        sessions.remove(req.token);
        return OperationResult::success();
    }
    if (route == "GET /revisions") {
        DataRevisions rev;
        QString error;
        if (!readDataRevisions(db.connection, rev, error)) return fail(ErrorCode::Persistence, error);
        if (!admin) rev.audit = 0;
        return value(rev);
    }
    if (route.contains(" /books") || route.contains(" /categories")) return books(db, actor, route, p);
    if (route.contains(" /loans") || route.contains(" /reservations")) return loans(db, actor, route, p);
    if (route.contains(" /workers") || route.contains(" /readers") || route == "PUT /auth/password")
        return users(db, actor, route, p);
    if (route == "GET /dashboard") {
        DashboardSnapshot data;
        auto op = db.dashboardService.load(actor, data);
        if (!op.ok) return op;
        for (auto &book : data.recommendedBooks) book.coverPath.clear();
        return value(data);
    }
    if (route == "GET /notifications" || route == "POST /notices/reminders") {
        NotificationSnapshot data;
        auto op = db.notificationService.load(actor, data);
        if (!op.ok) return op;
        if (route == "GET /notifications") return value(data);
        int count = 0;
        op = db.noticeService.sendDueReminder(actor, data.dueSoonLoans, data.overdueLoans, count);
        return {op, count};
    }
    if (route == "GET /settings") return value(db.settingsService.information());
    if (route == "GET /statistics") return listReply(db.statisticsService.summary(actor));
    if (route == "GET /statistics/daily")
        return listReply(db.statisticsService.dailyBorrows(actor, qBound(1, p["days"].toInt(), 366)));
    const auto limit = qBound(1, p["limit"].toInt(), 100);
    if (route == "GET /statistics/books") return listReply(db.statisticsService.topBooks(actor, limit));
    if (route == "GET /statistics/categories") return listReply(db.statisticsService.topCategories(actor, limit));
    if (!admin) return denied();
    if (route == "PUT /settings") {
        SystemInformation info;
        if (!decode(p, info)) return invalid();
        return db.settingsService.updateInformation(actor, info);
    }
    auto &n = db.noticeService;
    const int id = p["id"].toInt();
    const auto title = p["title"].toString(), content = p["content"].toString();
    if (route == "GET /notices") return listReply(n.all());
    if (route == "POST /notices") return n.add(actor, title, content);
    if (route == "PUT /notices") return n.update(actor, id, title, content);
    if (route == "DELETE /notices") return n.remove(actor, id);
    if (route == "POST /notices/publish" && p["published"].isBool())
        return n.setPublished(actor, id, p["published"].toBool());
    if (route == "GET /audit") return listReply(db.auditService.entries());
    if (route == "DELETE /audit") return db.auditService.clear(actor);
    return missing();
}

Reply process(ApplicationServices &db, const Request &req, bool write)
{
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (req.route == "POST /auth/login") return login(db, req, now);
    const auto session = sessions.constFind(req.token);
    if (session == sessions.cend() || session->expires <= now) return expired();
    const auto actor = session->actor;
    QByteArray credential;
    if (auto op = checkAccount(db, actor, credential); !op.ok) return op;
    if (credential != session->credential) return expired();
    if (req.route.contains(" /loans") || req.route == "GET /settings") {
        const auto settings = db.settingsService.reload();
        if (!settings.ok && settings.code != ErrorCode::NotFound) return settings;
    }
    if (!write) return execute(db, actor, req);
    prune(completed, now);
    const bool replayable = !req.requestId.isEmpty() && !req.route.contains(" /auth/");
    const QString key = req.token + "/" + req.requestId;
    const QByteArray digest = req.route.toUtf8() + fingerprint(req.params);
    if (replayable) {
        if (req.requestId.size() > 80) return invalid();
        const auto saved = completed.constFind(key);
        if (saved != completed.cend()) {
            if (saved->digest != digest) return fail(ErrorCode::Conflict, "请求编号已用于其他操作。");
            return saved->reply;
        }
        if (completed.size() >= 10000) return fail(ErrorCode::Unavailable, "服务繁忙。");
    }
    auto reply = execute(db, actor, req);
    if (reply.result.ok) {
        audit(db, actor, req.route, reply.result.message);
        if (replayable) completed.insert(key, {digest, reply, now + 600});
        if (req.route.endsWith("/password") || req.route.endsWith("/enabled")
            || req.route.endsWith("/blacklist") || req.route == "PUT /workers" || req.route == "PUT /readers") {
            int target = req.params["id"].toInt();
            if (req.route == "PUT /auth/password") target = actor.userId;
            if (req.route == "PUT /workers") target = req.params["worker"].toObject()["id"].toInt();
            if (req.route == "PUT /readers") target = req.params["reader"].toObject()["id"].toInt();
            for (auto i = sessions.begin(); i != sessions.end(); )
                if (i->actor.userId == target) i = sessions.erase(i);
                else ++i;
        }
    }
    return reply;
}
} // namespace

Network::Reply dispatch(const Request &req)
{
    // Each HTTP worker owns its QSqlDatabase and service graph for its entire lifetime.
    thread_local ApplicationServices db;
    if (!db.connection.isOpen() || !QSqlQuery("SELECT 1", *db.connection.database()).isActive()) {
        db.connection.close();
        if (!db.connection.open()) return fail(ErrorCode::Unavailable, db.connection.lastError());
    }
    if (req.route == "GET /health") return value(QStringLiteral("ready"));
    const bool write = !req.route.startsWith("GET ") && !req.route.endsWith("/search");
    if (write) {
        std::unique_lock lock(gate);
        return process(db, req, true);
    }
    std::shared_lock lock(gate);
    return process(db, req, false);
}
} // namespace Library::Server
