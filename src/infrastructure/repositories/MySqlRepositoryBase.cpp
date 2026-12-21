#include "infrastructure/repositories/MySqlRepositoryBase.h"

#include "infrastructure/mysql/DatabaseTransaction.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace Library::Infrastructure {

MySqlRepositoryBase::MySqlRepositoryBase(MySqlConnection &connection)
    : connection(connection)
{
}

QSqlDatabase *MySqlRepositoryBase::db() const
{
    return connection.database();
}

OperationResult MySqlRepositoryBase::failure(const QString &message, ErrorCode code) const
{
    return OperationResult::failure(message, code);
}

OperationResult MySqlRepositoryBase::checkReady() const
{
    if (!connection.isOpen() || !db()) {
        return failure(QStringLiteral("数据库未就绪。"), ErrorCode::Unavailable);
    }
    return OperationResult::success();
}

bool MySqlRepositoryBase::lockCoreRevision(QString &error) const
{
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT revision FROM data_revisions "
                                   "WHERE domain='core' FOR UPDATE"))
        || !query.next()) {
        error = query.lastError().text().isEmpty()
                    ? QStringLiteral("无法锁定核心数据版本记录。")
                    : query.lastError().text();
        return false;
    }
    query.finish();
    return true;
}

bool MySqlRepositoryBase::incrementRevision(const QString &domain, QString &error) const
{
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("UPDATE data_revisions SET revision=revision+1 WHERE domain=?"));
    query.addBindValue(domain);
    if (!query.exec()) {
        error = query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() != 1) {
        error = QStringLiteral("数据版本记录不存在：%1").arg(domain);
        return false;
    }
    return true;
}

} // namespace Library::Infrastructure
