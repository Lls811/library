#ifndef LIBRARY_INFRASTRUCTURE_MYSQLAUTHENTICATIONREPOSITORY_H
#define LIBRARY_INFRASTRUCTURE_MYSQLAUTHENTICATIONREPOSITORY_H

#include "application/ports/Repositories.h"
#include "infrastructure/mysql/MySqlConnection.h"

namespace Library::Infrastructure {

class MySqlAuthenticationRepository final
    : public Application::IAuthenticationRepository
{
public:
    explicit MySqlAuthenticationRepository(MySqlConnection &connection);

    OperationResult findAccount(const QString &username,
                                Application::AuthenticationAccount &account) const override;
    OperationResult recordLogin(int id, bool workerAccount,
                                const QDateTime &dateTime) override;

private:
    MySqlConnection &connection;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_MYSQLAUTHENTICATIONREPOSITORY_H
