#ifndef LIBRARY_APPLICATION_USERAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_USERAPPLICATIONSERVICE_H

#include "application/Authorization.h"
#include "application/contracts/ServiceContracts.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "common/QueryResult.h"
#include "common/Session.h"
#include "domain/User.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <optional>

namespace Library::Application {

struct WorkerQuery {
    QString keyword;
    bool filterByRole = false;
    WorkerRole role = WorkerRole::Librarian;
    int status = 0; // 0 全部，1 启用，2 停用
};

struct WorkerSummary {
    int total = 0;
    int enabled = 0;
    int librarians = 0;
    int administrators = 0;
    int superAdministrators = 0;
};

class UserApplicationService final : public IUserService, public IWorkerService
{
public:
    UserApplicationService(IReaderRepository &readers, IUserRepository &users,
                           const IAuthorizationService &authorization);

    bool canManageWorkers(const Session &actor) const;
    bool canManageAdministrators(const Session &actor) const;
    bool canManageWorker(const Session &actor, const Worker &target) const;

    QueryResult<Reader> allReaders(const QString &keyword = {}) const override;
    QueryResult<Reader> searchReaders(const QString &keyword, const PageRequest &page) const;
    // 供人员管理界面同步展示读者黑名单（含跨客户端变更），只读、不改变授权边界。
    QueryResult<Reader> blacklistedReaders() const;
    OperationResult saveReader(const Session &actor, const Reader &reader) override;
    OperationResult setReaderEnabled(const Session &actor, int readerId, bool enabled) override;
    OperationResult setReaderBlacklisted(const Session &actor, int readerId,
                                         bool blacklisted) override;
    OperationResult changeReaderPassword(const Session &actor, int readerId,
                                         const QString &password) override;
    OperationResult recordReaderLogin(int readerId, const QDateTime &dateTime) override;
    OperationResult createReader(const Session &actor, Reader reader, const QString &password);
    std::optional<Reader> findReader(int readerId) const;

    QueryResult<Worker> allWorkers() const override;
    QueryResult<Worker> searchWorkers(const WorkerQuery &query, const PageRequest &page) const;
    QueryResult<WorkerSummary> workerSummary() const;
    OperationResult saveWorker(const Session &actor, const Worker &worker) override;
    OperationResult disableWorker(const Session &actor, int workerId) override;
    OperationResult setWorkerEnabled(const Session &actor, int workerId, bool enabled) override;
    OperationResult changeWorkerPassword(const Session &actor, int workerId,
                                         const QString &password) override;
    OperationResult recordWorkerLogin(int workerId, const QDate &date) override;
    OperationResult createWorker(const Session &actor, Worker worker, const QString &password);
    std::optional<Worker> findWorker(int workerId) const;

private:
    OperationResult requireReaderManager(const Session &actor) const;
    OperationResult requireWorkerAdmin(const Session &actor) const;
    int nextReaderId() const;
    int nextWorkerId() const;
    OperationResult persist(const Reader &reader, bool isNew = false,
                            const Reader *expected = nullptr);
    OperationResult persist(const Worker &worker, bool isNew = false,
                            const Worker *expected = nullptr);
    OperationResult updateWorker(const Worker &existing, Worker updated,
                                 const QString &successMessage);

    IReaderRepository &readers;
    IUserRepository &users;
    const IAuthorizationService &authorization;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_USERAPPLICATIONSERVICE_H
