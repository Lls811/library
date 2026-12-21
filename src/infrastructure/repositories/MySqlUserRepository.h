#ifndef LIBRARY_INFRASTRUCTURE_MYSQLUSERREPOSITORY_H
#define LIBRARY_INFRASTRUCTURE_MYSQLUSERREPOSITORY_H

#include "application/ports/Repositories.h"
#include "infrastructure/repositories/MySqlRepositoryBase.h"

namespace Library::Infrastructure {

// Reader profiles and staff accounts share the users/user_roles tables.
class MySqlUserRepository final : public Application::IReaderRepository,
                                  public Application::IUserRepository,
                                  protected MySqlRepositoryBase
{
public:
    explicit MySqlUserRepository(MySqlConnection &connection);
    OperationResult findById(int id, Reader &reader, bool &found) const override;
    OperationResult search(const QString &keyword, const PageRequest &page,
                           PageResult<Reader> &result) const override;
    OperationResult save(const Reader &reader, bool isNew,
                         const Reader *expected = nullptr) override;
    OperationResult setEnabled(int id, bool enabled) override;
    OperationResult setBlacklisted(int id, bool blacklisted) override;
    OperationResult recordLogin(int id, const QDateTime &dateTime) override;
    OperationResult findWorkerById(int id, Worker &worker, bool &found) const override;
    OperationResult searchWorkers(const QString &keyword, const PageRequest &page,
                                  PageResult<Worker> &result) const override;
    OperationResult usernameExists(const QString &username, int exceptId,
                                   bool &exists) const override;
    OperationResult saveWorker(const Worker &worker, bool isNew,
                               const Worker *expected = nullptr) override;
    OperationResult setWorkerEnabled(int id, bool enabled) override;
    OperationResult recordWorkerLogin(int id, const QDate &date) override;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_MYSQLUSERREPOSITORY_H
