#ifndef LIBRARY_APPLICATION_CONTRACTS_PRESENTATIONCONTRACTS_H
#define LIBRARY_APPLICATION_CONTRACTS_PRESENTATIONCONTRACTS_H

// 表现层服务契约（门面接口）。
//
// 这些接口描述"页面与主窗口实际能调用的应用能力"，与具体 *ApplicationService 实现解耦：
//   - 本地装配：Infrastructure::ApplicationServices::registry() 返回具体服务向上转型的引用；
//   - 网络装配：由远程代理实现同一组接口，页面与 MainWindow 不需要改动。
// 授权仍由应用服务在服务端入口强制，接口中的 can* 查询只用于导航显隐等交互体验。
// 方法签名必须与具体服务保持一致；新增表现层用例时先扩展这里的契约。

#include "application/contracts/PresentationTypes.h"
#include "application/dto/DashboardSnapshot.h"
#include "application/dto/NotificationSnapshot.h"
#include "application/dto/Statistics.h"
#include "application/dto/SystemInformation.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "common/QueryResult.h"
#include "common/Session.h"

#include <QDate>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <optional>

namespace Library::Application {

class IAuthFacade
{
public:
    virtual ~IAuthFacade() = default;
    virtual OperationResult authenticate(const QString &username, const QString &password,
                                         Session &session) = 0;
    virtual OperationResult verifyPassword(const Session &session,
                                           const QString &password) const = 0;
    virtual bool canManageBooks(const Session &session) const = 0;
    virtual bool canManageReaders(const Session &session) const = 0;
    virtual bool canManageWorkers(const Session &session) const = 0;
    virtual bool canViewStatistics(const Session &session) const = 0;
};

class IBookFacade
{
public:
    virtual ~IBookFacade() = default;
    virtual QueryResult<Book> searchBooks(const BookQuery &query,
                                          const PageRequest &page) const = 0;
    virtual QueryResult<Book> searchAllBooks(const BookQuery &query = {}) const = 0;
    virtual OperationResult addBook(const Session &actor, const Book &book) = 0;
    virtual OperationResult updateBook(const Session &actor, const Book &book) = 0;
    virtual OperationResult removeBook(const Session &actor, int bookId) = 0;
    virtual OperationResult archiveBook(const Session &actor, int bookId) = 0;
    virtual OperationResult restoreBook(const Session &actor, int bookId) = 0;
    virtual std::optional<Book> findBook(int bookId) const = 0;
    virtual QueryResult<StockSummary> summary() const = 0;
    virtual QStringList categoryOptions() const = 0;
    virtual QueryResult<Kind> queryKinds(bool enabledOnly = false) const = 0;
    virtual OperationResult saveKind(const Session &actor, const Kind &kind) = 0;
    virtual OperationResult disableKind(const Session &actor, int kindId) = 0;
    virtual OperationResult enableKind(const Session &actor, int kindId) = 0;
    virtual OperationResult removeKind(const Session &actor, int kindId) = 0;
    virtual std::optional<Kind> findKind(int kindId) const = 0;
    virtual std::optional<Kind> findKindByName(const QString &name) const = 0;
    virtual int bookCount(const QString &kindName) const = 0;
};

class ILoanFacade
{
public:
    virtual ~ILoanFacade() = default;
    virtual OperationResult borrowBook(const Session &actor, int readerId, int bookId) = 0;
    virtual OperationResult returnBook(const Session &actor, int readerId, int bookId) = 0;
    virtual OperationResult renewBook(const Session &actor, int readerId, int bookId) = 0;
    virtual QueryResult<Loan> currentLoans(const Session &actor, int readerId = 0) const = 0;
    virtual OperationResult reserveBook(const Session &actor, int readerId, int bookId) = 0;
    virtual OperationResult cancelReservation(const Session &actor, int reservationId) = 0;
    virtual QueryResult<Reservation> reservations(const Session &actor,
                                                  int readerId = 0) const = 0;
    virtual QueryResult<LoanView> searchLoans(const Session &actor,
                                              const BorrowQuery &query) const = 0;
    virtual QueryResult<LoanOverview> overview(const Session &actor,
                                               int readerId = 0) const = 0;
    virtual int queuePosition(int bookId, int reservationId) const = 0;
    virtual QString readerLabel(int readerId) const = 0;
    virtual QString bookLabel(int bookId) const = 0;
    virtual QueryResult<Book> allBooks() const = 0;
    virtual QueryResult<Reader> allReaders() const = 0;
};

class IUserFacade
{
public:
    virtual ~IUserFacade() = default;
    virtual bool canManageWorkers(const Session &actor) const = 0;
    virtual bool canManageAdministrators(const Session &actor) const = 0;
    virtual bool canManageWorker(const Session &actor, const Worker &target) const = 0;
    virtual QueryResult<Reader> allReaders(const QString &keyword = {}) const = 0;
    virtual QueryResult<Reader> searchReaders(const QString &keyword,
                                              const PageRequest &page) const = 0;
    virtual QueryResult<Reader> blacklistedReaders() const = 0;
    virtual OperationResult saveReader(const Session &actor, const Reader &reader) = 0;
    virtual OperationResult setReaderEnabled(const Session &actor, int readerId,
                                             bool enabled) = 0;
    virtual OperationResult setReaderBlacklisted(const Session &actor, int readerId,
                                                 bool blacklisted) = 0;
    virtual OperationResult changeReaderPassword(const Session &actor, int readerId,
                                                 const QString &password) = 0;
    virtual OperationResult createReader(const Session &actor, Reader reader,
                                         const QString &password) = 0;
    virtual std::optional<Reader> findReader(int readerId) const = 0;
    virtual QueryResult<Worker> allWorkers() const = 0;
    virtual QueryResult<Worker> searchWorkers(const WorkerQuery &query,
                                              const PageRequest &page) const = 0;
    virtual QueryResult<WorkerSummary> workerSummary() const = 0;
    virtual OperationResult saveWorker(const Session &actor, const Worker &worker) = 0;
    virtual OperationResult setWorkerEnabled(const Session &actor, int workerId,
                                             bool enabled) = 0;
    virtual OperationResult changeWorkerPassword(const Session &actor, int workerId,
                                                 const QString &password) = 0;
    virtual OperationResult createWorker(const Session &actor, Worker worker,
                                         const QString &password) = 0;
    virtual std::optional<Worker> findWorker(int workerId) const = 0;
};

class IStatisticsFacade
{
public:
    virtual ~IStatisticsFacade() = default;
    virtual QueryResult<Statistics> summary(const Session &actor) const = 0;
    virtual QueryResult<QPair<QDate, int>> dailyBorrows(const Session &actor,
                                                        int days) const = 0;
    virtual QueryResult<QPair<QString, int>> topBooks(const Session &actor,
                                                      int limit) const = 0;
    virtual QueryResult<QPair<QString, int>> topCategories(const Session &actor,
                                                           int limit) const = 0;
};

class ISettingsFacade
{
public:
    virtual ~ISettingsFacade() = default;
    virtual OperationResult reload() = 0;
    virtual SystemInformation information() const = 0;
    virtual OperationResult updateInformation(const Session &actor,
                                              const SystemInformation &information) = 0;
};

class INoticeFacade
{
public:
    virtual ~INoticeFacade() = default;
    // 分页查询在网络版阶段 2 统一以 listPage 命名接入，避免与 IAuditFacade 的
    // 同名方法在单一远程代理类上产生"同参不同返回类型"的覆盖冲突。
    virtual QueryResult<Notice> all() const = 0;
    virtual OperationResult add(const Session &actor, const QString &title,
                                const QString &content) = 0;
    virtual OperationResult update(const Session &actor, int id, const QString &title,
                                   const QString &content) = 0;
    virtual OperationResult remove(const Session &actor, int id) = 0;
    virtual OperationResult setPublished(const Session &actor, int id, bool published) = 0;
    virtual OperationResult sendDueReminder(const Session &actor,
                                            const QList<LoanReminder> &dueSoon,
                                            const QList<LoanReminder> &overdue,
                                            int &remindedCount) = 0;
};

class IAuditFacade
{
public:
    virtual ~IAuditFacade() = default;
    virtual OperationResult record(const Session &actor, const QString &action,
                                   const QString &detail = {}) = 0;
    virtual QueryResult<AuditEntry> entries() const = 0;
    virtual OperationResult clear(const Session &actor) = 0;
};

class IDashboardFacade
{
public:
    virtual ~IDashboardFacade() = default;
    virtual OperationResult load(const Session &actor, DashboardSnapshot &snapshot) const = 0;
};

class INotificationFacade
{
public:
    virtual ~INotificationFacade() = default;
    virtual OperationResult load(const Session &actor,
                                 NotificationSnapshot &snapshot) const = 0;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_CONTRACTS_PRESENTATIONCONTRACTS_H
