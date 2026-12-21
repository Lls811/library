#ifndef LIBRARY_INFRASTRUCTURE_MYSQLREPOSITORYBASE_H
#define LIBRARY_INFRASTRUCTURE_MYSQLREPOSITORYBASE_H

#include "common/OperationResult.h"
#include "infrastructure/mysql/MySqlConnection.h"

namespace Library::Infrastructure {

class MySqlRepositoryBase
{
protected:
    explicit MySqlRepositoryBase(MySqlConnection &connection);
    QSqlDatabase *db() const;
    OperationResult failure(const QString &message,
                            ErrorCode code = ErrorCode::Persistence) const;
    OperationResult checkReady() const;
    void setError(const QString &message) const { errorMessage = message; }
    bool lockCoreRevision(QString &error) const;
    bool incrementRevision(const QString &domain, QString &error) const;

    MySqlConnection &connection;
    mutable QString errorMessage;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_MYSQLREPOSITORYBASE_H
