#ifndef LIBRARY_INFRASTRUCTURE_REMOTE_REMOTESERVICEREGISTRY_H
#define LIBRARY_INFRASTRUCTURE_REMOTE_REMOTESERVICEREGISTRY_H

#include "application/ApplicationServices.h"
#include "application/contracts/PresentationContracts.h"

#include "network/Json.h"
#include <QNetworkAccessManager>
#include <QCache>
#include <memory>
#include <QString>

namespace Library::Infrastructure {

class RemoteServiceRegistry : public Application::IRemoteSession,
                              public Application::IAuthFacade,
                              public Application::IBookFacade,
                              public Application::ILoanFacade,
                              public Application::IUserFacade,
                              public Application::IStatisticsFacade,
                              public Application::ISettingsFacade,
                              public Application::INoticeFacade,
                              public Application::IAuditFacade,
                              public Application::IDashboardFacade,
                              public Application::INotificationFacade
{
public:
    explicit RemoteServiceRegistry(const QString &baseUrl = {});

    const QString &baseUrl() const { return endpoint; }
    Application::ServiceRegistry registry();
    bool loggedIn() const { return !token.isEmpty(); }
    bool busy() const { return waiting; }
    void loginAsync(const QString &username, const QString &password,
                    QObject *context, LoginCallback callback) override;
    void logout() override;
    OperationResult changeOwnPassword(const QString &current, const QString &password) override;
    void catalogAsync(QObject *context, std::function<void(QueryResult<Book>)> callback) override;
    void coverAsync(int id, QObject *context, std::function<void(QByteArray)> callback) override;
    void poll(QObject *context, std::function<void(OperationResult, DataRevisions)> callback);
    static bool validEndpoint(const QString &endpoint);

    OperationResult authenticate(const QString &username, const QString &password,
                                 Session &session) override;
    OperationResult verifyPassword(const Session &session,
                                   const QString &password) const override;
    bool canManageBooks(const Session &session) const override;
    bool canManageReaders(const Session &session) const override;
    bool canManageWorkers(const Session &session) const override;
    bool canViewStatistics(const Session &session) const override;

    QueryResult<Book> searchBooks(const Application::BookQuery &query,
                                  const PageRequest &page) const override;
    QueryResult<Book> searchAllBooks(const Application::BookQuery &query) const override;
    OperationResult addBook(const Session &actor, const Book &book) override;
    OperationResult updateBook(const Session &actor, const Book &book) override;
    OperationResult removeBook(const Session &actor, int bookId) override;
    OperationResult archiveBook(const Session &actor, int bookId) override;
    OperationResult restoreBook(const Session &actor, int bookId) override;
    std::optional<Book> findBook(int bookId) const override;
    QueryResult<Application::StockSummary> summary() const override;
    QStringList categoryOptions() const override;
    QueryResult<Kind> queryKinds(bool enabledOnly) const override;
    OperationResult saveKind(const Session &actor, const Kind &kind) override;
    OperationResult disableKind(const Session &actor, int kindId) override;
    OperationResult enableKind(const Session &actor, int kindId) override;
    OperationResult removeKind(const Session &actor, int kindId) override;
    std::optional<Kind> findKind(int kindId) const override;
    std::optional<Kind> findKindByName(const QString &name) const override;
    int bookCount(const QString &kindName) const override;

    OperationResult borrowBook(const Session &actor, int readerId, int bookId) override;
    OperationResult returnBook(const Session &actor, int readerId, int bookId) override;
    OperationResult renewBook(const Session &actor, int readerId, int bookId) override;
    QueryResult<Loan> currentLoans(const Session &actor, int readerId) const override;
    OperationResult reserveBook(const Session &actor, int readerId, int bookId) override;
    OperationResult cancelReservation(const Session &actor, int reservationId) override;
    QueryResult<Reservation> reservations(const Session &actor,
                                          int readerId) const override;
    QueryResult<Application::LoanView> searchLoans(const Session &actor,
                                                   const Application::BorrowQuery &query) const override;
    QueryResult<Application::LoanOverview> overview(const Session &actor,
                                                    int readerId) const override;
    int queuePosition(int bookId, int reservationId) const override;
    QString readerLabel(int readerId) const override;
    QString bookLabel(int bookId) const override;
    QueryResult<Book> allBooks() const override;
    QueryResult<Reader> allReaders() const override;

    bool canManageAdministrators(const Session &actor) const override;
    bool canManageWorker(const Session &actor, const Worker &target) const override;
    QueryResult<Reader> allReaders(const QString &keyword) const override;
    QueryResult<Reader> searchReaders(const QString &keyword,
                                      const PageRequest &page) const override;
    QueryResult<Reader> blacklistedReaders() const override;
    OperationResult saveReader(const Session &actor, const Reader &reader) override;
    OperationResult setReaderEnabled(const Session &actor, int readerId,
                                     bool enabled) override;
    OperationResult setReaderBlacklisted(const Session &actor, int readerId,
                                         bool blacklisted) override;
    OperationResult changeReaderPassword(const Session &actor, int readerId,
                                         const QString &password) override;
    OperationResult createReader(const Session &actor, Reader reader,
                                 const QString &password) override;
    std::optional<Reader> findReader(int readerId) const override;
    QueryResult<Worker> allWorkers() const override;
    QueryResult<Worker> searchWorkers(const Application::WorkerQuery &query,
                                      const PageRequest &page) const override;
    QueryResult<Application::WorkerSummary> workerSummary() const override;
    OperationResult saveWorker(const Session &actor, const Worker &worker) override;
    OperationResult setWorkerEnabled(const Session &actor, int workerId,
                                     bool enabled) override;
    OperationResult changeWorkerPassword(const Session &actor, int workerId,
                                         const QString &password) override;
    OperationResult createWorker(const Session &actor, Worker worker,
                                 const QString &password) override;
    std::optional<Worker> findWorker(int workerId) const override;

    QueryResult<Statistics> summary(const Session &actor) const override;
    QueryResult<QPair<QDate, int>> dailyBorrows(const Session &actor,
                                                int days) const override;
    QueryResult<QPair<QString, int>> topBooks(const Session &actor,
                                              int limit) const override;
    QueryResult<QPair<QString, int>> topCategories(const Session &actor,
                                                   int limit) const override;

    OperationResult reload() override;
    SystemInformation information() const override;
    OperationResult updateInformation(const Session &actor,
                                      const SystemInformation &information) override;

    QueryResult<Application::Notice> all() const override;
    OperationResult add(const Session &actor, const QString &title,
                        const QString &content) override;
    OperationResult update(const Session &actor, int id, const QString &title,
                           const QString &content) override;
    OperationResult remove(const Session &actor, int id) override;
    OperationResult setPublished(const Session &actor, int id, bool published) override;
    OperationResult sendDueReminder(const Session &actor,
                                    const QList<LoanReminder> &dueSoon,
                                    const QList<LoanReminder> &overdue,
                                    int &remindedCount) override;

    OperationResult record(const Session &actor, const QString &action,
                           const QString &detail) override;
    QueryResult<Application::AuditEntry> entries() const override;
    OperationResult clear(const Session &actor) override;

    OperationResult load(const Session &actor, DashboardSnapshot &snapshot) const override;
    OperationResult load(const Session &actor,
                         NotificationSnapshot &snapshot) const override;

private:
    using Callback = std::function<void(Network::Reply)>;
    void send(QString route, QJsonObject params, QObject *context, Callback callback) const;
    Network::Reply call(const QString &route, const QJsonObject &params = {}) const;
    OperationResult acceptLogin(const Network::Reply &reply, Session &session);
    void fetchPage(QObject *context, int page, QList<Book> items,
                   std::function<void(QueryResult<Book>)> callback);
    QString endpoint;
    QString token;
    Session currentSession;
    SystemInformation settings;
    mutable std::unique_ptr<QNetworkAccessManager> http;
    mutable bool waiting = false;
    mutable qint64 backoffUntil = 0;
    mutable QCache<int, QByteArray> covers{16 * 1024};
    mutable std::optional<QueryResult<Book>> cachedBooks;
    qint64 catalogRevision = -1;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_REMOTE_REMOTESERVICEREGISTRY_H
