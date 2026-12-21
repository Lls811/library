#include "infrastructure/repositories/MySqlAuthenticationRepository.h"

#include "infrastructure/mysql/DatabaseTransaction.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace Library::Infrastructure {

MySqlAuthenticationRepository::MySqlAuthenticationRepository(
    MySqlConnection &connection)
    : connection(connection)
{
}

OperationResult MySqlAuthenticationRepository::findAccount(
    const QString &username, Application::AuthenticationAccount &account) const
{
    auto *database = connection.database();
    if (!connection.isOpen() || !database) {
        return OperationResult::failure(QStringLiteral("数据库未就绪。"), ErrorCode::Unavailable);
    }

    QSqlQuery readerQuery(*database);
    readerQuery.prepare(
        "SELECT u.id,u.username,u.password_salt,u.password_hash,u.enabled,"
        "u.blacklisted,u.last_login,r.name,r.type,r.phone "
        "FROM users u JOIN readers r ON r.id=u.id WHERE u.username=?");
    readerQuery.addBindValue(username);
    if (!readerQuery.exec()) {
        return OperationResult::failure(readerQuery.lastError().text(),
                                        ErrorCode::Persistence);
    }
    if (readerQuery.next()) {
        Reader reader;
        reader.id = readerQuery.value(0).toInt();
        reader.username = readerQuery.value(1).toString();
        reader.passwordSalt = readerQuery.value(2).toByteArray();
        reader.passwordHash = readerQuery.value(3).toByteArray();
        reader.enabled = readerQuery.value(4).toBool();
        reader.blacklisted = readerQuery.value(5).toBool();
        reader.lastLogin = readerQuery.value(6).toDateTime();
        reader.name = readerQuery.value(7).toString();
        reader.type = readerQuery.value(8).toString();
        reader.phone = readerQuery.value(9).toString();
        account.workerAccount = false;
        account.reader = reader;
        return OperationResult::success();
    }

    QSqlQuery workerQuery(*database);
    workerQuery.prepare(
        "SELECT u.id,w.employee_no,u.username,u.password_salt,u.password_hash,"
        "u.enabled,u.last_login,ur.role_code,p.name,p.phone "
        "FROM workers w JOIN users u ON u.id=w.user_id "
        "JOIN users_profile p ON p.id=u.id "
        "LEFT JOIN user_roles ur ON ur.user_id=u.id WHERE u.username=?");
    workerQuery.addBindValue(username);
    if (!workerQuery.exec()) {
        return OperationResult::failure(workerQuery.lastError().text(),
                                        ErrorCode::Persistence);
    }
    if (workerQuery.next()) {
        Worker worker;
        worker.id = workerQuery.value(0).toInt();
        worker.employeeNo = workerQuery.value(1).toString();
        worker.username = workerQuery.value(2).toString();
        worker.passwordSalt = workerQuery.value(3).toByteArray();
        worker.passwordHash = workerQuery.value(4).toByteArray();
        worker.enabled = workerQuery.value(5).toBool();
        worker.lastLoginDate = workerQuery.value(6).toDateTime().date();
        worker.name = workerQuery.value(8).toString();
        worker.phone = workerQuery.value(9).toString();
        worker.role = WorkerRole::Librarian;
        const auto role = workerQuery.value(7).toString();
        if (role == QStringLiteral("administrator")) {
            worker.role = WorkerRole::Administrator;
        } else if (role == QStringLiteral("statistician")) {
            worker.role = WorkerRole::Statistician;
        }
        account.workerAccount = true;
        account.worker = worker;
        return OperationResult::success();
    }

    return OperationResult::failure(QStringLiteral("账户不存在。"), ErrorCode::NotFound);
}

OperationResult MySqlAuthenticationRepository::recordLogin(int id, bool workerAccount,
                                                              const QDateTime &dateTime)
{
    auto *database = connection.database();
    if (!connection.isOpen() || !database) {
        return OperationResult::failure(QStringLiteral("数据库未就绪。"), ErrorCode::Unavailable);
    }
    DatabaseTransaction transaction(*database);
    if (!transaction.started()) {
        return OperationResult::failure(database->lastError().text(), ErrorCode::Persistence);
    }
    QSqlQuery update(*database);
    update.prepare(workerAccount
        ? QStringLiteral("UPDATE users SET last_login=? WHERE id=? AND EXISTS "
                         "(SELECT 1 FROM workers WHERE workers.user_id=users.id)")
        : QStringLiteral("UPDATE users SET last_login=? WHERE id=? AND EXISTS "
                         "(SELECT 1 FROM readers WHERE readers.id=users.id)"));
    update.addBindValue(dateTime);
    update.addBindValue(id);
    if (!update.exec()) return OperationResult::failure(update.lastError().text(), ErrorCode::Persistence);
    if (update.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare(workerAccount ? QStringLiteral("SELECT 1 FROM workers WHERE user_id=?")
                                     : QStringLiteral("SELECT 1 FROM readers WHERE id=?"));
        exists.addBindValue(id);
        if (!exists.exec() || !exists.next()) {
            return OperationResult::failure(workerAccount ? QStringLiteral("馆员账号不存在。")
                                                          : QStringLiteral("读者账号不存在。"),
                                            ErrorCode::NotFound);
        }
    }
    QSqlQuery revision(*database);
    if (!revision.exec(QStringLiteral("UPDATE data_revisions SET revision=revision+1 WHERE domain='core'"))
        || !transaction.commit()) {
        return OperationResult::failure(database->lastError().text(), ErrorCode::Persistence);
    }
    return OperationResult::success();
}

} // namespace Library::Infrastructure
