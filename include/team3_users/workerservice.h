#ifndef LIBRARY_TEAM3_WORKERSERVICE_H
#define LIBRARY_TEAM3_WORKERSERVICE_H

// 队员 3：用户与馆员管理。
// 负责读者、馆员、角色、账号状态、密码和黑名单。
// 不负责主窗口导航和全局登录会话。

#include "../common/library_api.h"

class LibraryDatabase;

namespace Library::Team3 {

class WorkerService final : public IWorkerService
{
public:
    WorkerService(QList<Worker> &workers, const QList<Reader> &readers);

    QList<Worker> listWorkers() const override;
    QList<Worker> searchWorkers(const QString &keyword) const override;
    OperationResult saveWorker(const Worker &worker) override;
    OperationResult disableWorker(int workerId) override;
    OperationResult setWorkerEnabled(int workerId, bool enabled) override;
    OperationResult changeWorkerPassword(int workerId, const QString &password) override;
    OperationResult recordWorkerLogin(int workerId, const QDate &date) override;
    OperationResult createWorker(Worker worker, const QString &password);
    void setDatabase(LibraryDatabase *database) { this->database = database; }

private:
    OperationResult persist(const Worker &worker, bool isNew = false,
                            const Worker *expected = nullptr);

    QList<Worker> &workers;
    const QList<Reader> &readers;
    LibraryDatabase *database = nullptr;
};

}

#endif // LIBRARY_TEAM3_WORKERSERVICE_H
