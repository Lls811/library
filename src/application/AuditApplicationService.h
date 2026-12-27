#ifndef LIBRARY_APPLICATION_AUDITAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_AUDITAPPLICATIONSERVICE_H

#include "application/Authorization.h"
#include "application/contracts/PresentationContracts.h"
#include "application/dto/AuditRecord.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "common/QueryResult.h"
#include "common/Session.h"

#include <QList>
#include <QString>

namespace Library::Application {

using AuditEntry = Library::AuditRecord;

class AuditApplicationService : public IAuditFacade
{
public:
    AuditApplicationService(IAuditRepository &repository,
                            const IAuthorizationService &authorization);

    OperationResult record(const Session &actor, const QString &action,
                           const QString &detail = {});
    QueryResult<AuditEntry> entries() const;
    QueryResult<AuditEntry> page(const PageRequest &request) const;
    OperationResult clear(const Session &actor);

private:
    IAuditRepository &repository;
    const IAuthorizationService &authorization;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_AUDITAPPLICATIONSERVICE_H
