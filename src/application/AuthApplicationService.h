#ifndef LIBRARY_APPLICATION_AUTHAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_AUTHAPPLICATIONSERVICE_H

#include "application/Authorization.h"
#include "application/contracts/PresentationContracts.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Session.h"

namespace Library::Application {

class AuthApplicationService final : public IAuthorizationService, public IAuthFacade
{
public:
    explicit AuthApplicationService(IAuthenticationRepository &repository);

    OperationResult authenticate(const QString &username, const QString &password,
                                 Session &session);
    OperationResult verifyPassword(const Session &session, const QString &password) const;
    bool canManageBooks(const Session &session) const override;
    bool canManageReaders(const Session &session) const override;
    bool canManageWorkers(const Session &session) const override;
    bool canManageAdministrators(const Session &session) const override;
    bool canManageWorker(const Session &session, const Worker &target) const override;
    bool canAssignWorkerRole(const Session &session, WorkerRole role) const override;
    bool canViewStatistics(const Session &session) const override;
    bool canActForReader(const Session &session, int readerId) const override;

private:
    IAuthenticationRepository &repository;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_AUTHAPPLICATIONSERVICE_H
