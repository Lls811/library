#include "include/team3_users/workerservice.h"

#include "include/team3_users/accountsecurity.h"
#include "include/database/librarydatabase.h"

namespace Library::Team3 {
namespace {

bool usernameAvailable(const QString &username, int exceptId,
                       const QList<Reader> &readers, const QList<Worker> &workers)
{
    for (const auto &reader : readers) {
        if (reader.id != exceptId
            && reader.username.compare(username, Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    for (const auto &worker : workers) {
        if (worker.id != exceptId
            && worker.username.compare(username, Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    return true;
}

bool validStaffRole(WorkerRole role)
{
    return role == WorkerRole::Librarian || role == WorkerRole::Administrator
           || role == WorkerRole::Statistician;
}

}

WorkerService::WorkerService(QList<Worker> &workerList, const QList<Reader> &readerList)
    : workers(workerList), readers(readerList)
{
}

OperationResult WorkerService::persist(const Worker &worker, bool isNew,
                                       const Worker *expected)
{
    return database ? database->saveWorkerAccount(worker, isNew, expected)
                    : OperationResult::success();
}

QList<Worker> WorkerService::listWorkers() const
{
    return workers;
}

QList<Worker> WorkerService::searchWorkers(const QString &keyword) const
{
    if (keyword.trimmed().isEmpty()) {
        return workers;
    }

    QList<Worker> result;
    for (const auto &worker : workers) {
        const auto text = QStringList{QString::number(worker.id), worker.employeeNo,
                                      worker.name, worker.phone, worker.username}.join(' ');
        if (text.contains(keyword.trimmed(), Qt::CaseInsensitive)) {
            result.append(worker);
        }
    }
    return result;
}

OperationResult WorkerService::saveWorker(const Worker &worker)
{
    if (worker.employeeNo.trimmed().isEmpty() || worker.name.trimmed().isEmpty()
        || worker.username.trimmed().isEmpty()) {
        return OperationResult::failure(
            QStringLiteral("工号、姓名和登录账号不能为空。"));
    }
    if (!validStaffRole(worker.role)) {
        return OperationResult::failure(QStringLiteral("请选择有效的馆员角色。"));
    }
    if (!usernameAvailable(worker.username.trimmed(), worker.id, readers, workers)) {
        return OperationResult::failure(QStringLiteral("登录账号已被使用。"));
    }
    for (const auto &reader : readers) {
        if (reader.id == worker.id) {
            return OperationResult::failure(QStringLiteral("用户编号已被占用。"));
        }
    }

    for (auto &existing : workers) {
        if (existing.id == worker.id) {
            for (const auto &other : workers) {
                if (other.id != worker.id
                    && other.employeeNo.compare(worker.employeeNo.trimmed(),
                                                Qt::CaseInsensitive) == 0) {
                    return OperationResult::failure(QStringLiteral("工号已被使用。"));
                }
            }
            auto updated = worker;
            updated.employeeNo = updated.employeeNo.trimmed();
            updated.name = updated.name.trimmed();
            updated.username = updated.username.trimmed();
            updated.passwordSalt = existing.passwordSalt;
            updated.passwordHash = existing.passwordHash;
            updated.lastLoginDate = existing.lastLoginDate;
            const auto saved = persist(updated, false, &existing);
            if (!saved.ok) {
                return saved;
            }
            existing = updated;
            return OperationResult::success(QStringLiteral("馆员信息已更新。"));
        }
    }
    return OperationResult::failure(QStringLiteral("馆员不存在。"));
}

OperationResult WorkerService::createWorker(Worker worker, const QString &password)
{
    if (worker.id <= 0 || worker.employeeNo.trimmed().isEmpty()
        || worker.name.trimmed().isEmpty() || worker.username.trimmed().isEmpty()) {
        return OperationResult::failure(
            QStringLiteral("馆员编号、工号、姓名和登录账号不能为空。"));
    }
    if (!validStaffRole(worker.role)) {
        return OperationResult::failure(QStringLiteral("请选择有效的馆员角色。"));
    }
    if (!AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("初始密码至少需要 5 个字符。"));
    }
    if (!usernameAvailable(worker.username.trimmed(), worker.id, readers, workers)) {
        return OperationResult::failure(QStringLiteral("登录账号已被使用。"));
    }
    for (const auto &reader : readers) {
        if (reader.id == worker.id) {
            return OperationResult::failure(QStringLiteral("用户编号已被占用。"));
        }
    }
    for (const auto &existing : workers) {
        if (existing.id == worker.id) {
            return OperationResult::failure(QStringLiteral("馆员编号已存在。"));
        }
        if (existing.employeeNo.compare(worker.employeeNo.trimmed(),
                                        Qt::CaseInsensitive) == 0) {
            return OperationResult::failure(QStringLiteral("工号已被使用。"));
        }
    }

    worker.employeeNo = worker.employeeNo.trimmed();
    worker.name = worker.name.trimmed();
    worker.username = worker.username.trimmed();
    worker.passwordSalt = AccountSecurity::createSalt();
    worker.passwordHash = AccountSecurity::hashPassword(password, worker.passwordSalt);
    const auto saved = persist(worker, true);
    if (!saved.ok) {
        return saved;
    }
    workers.append(worker);
    return OperationResult::success(QStringLiteral("馆员账号已创建。"));
}

OperationResult WorkerService::disableWorker(int workerId)
{
    return setWorkerEnabled(workerId, false);
}

OperationResult WorkerService::setWorkerEnabled(int workerId, bool enabled)
{
    for (auto &worker : workers) {
        if (worker.id == workerId) {
            auto updated = worker;
            updated.enabled = enabled;
            const auto saved = persist(updated, false, &worker);
            if (!saved.ok) {
                return saved;
            }
            worker = updated;
            return OperationResult::success(enabled ? QStringLiteral("馆员账号已启用。")
                                                    : QStringLiteral("馆员账号已停用。"));
        }
    }
    return OperationResult::failure(QStringLiteral("馆员不存在。"));
}

OperationResult WorkerService::changeWorkerPassword(int workerId, const QString &password)
{
    if (!AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("密码至少需要 5 个字符。"));
    }
    for (auto &worker : workers) {
        if (worker.id == workerId) {
            auto updated = worker;
            updated.passwordSalt = AccountSecurity::createSalt();
            updated.passwordHash = AccountSecurity::hashPassword(password, updated.passwordSalt);
            const auto saved = persist(updated, false, &worker);
            if (!saved.ok) {
                return saved;
            }
            worker = updated;
            return OperationResult::success(QStringLiteral("馆员密码已修改。"));
        }
    }
    return OperationResult::failure(QStringLiteral("馆员不存在。"));
}

OperationResult WorkerService::recordWorkerLogin(int workerId, const QDate &date)
{
    for (auto &worker : workers) {
        if (worker.id == workerId) {
            if (database) {
                const auto saved = database->recordWorkerLogin(workerId, date);
                if (!saved.ok) {
                    return saved;
                }
            }
            worker.lastLoginDate = date;
            return OperationResult::success();
        }
    }
    return OperationResult::failure(QStringLiteral("馆员不存在。"));
}

}
