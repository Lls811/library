#ifndef LIBRARY_APPLICATION_AUTHORIZATION_H
#define LIBRARY_APPLICATION_AUTHORIZATION_H

#include "common/OperationResult.h"
#include "common/Session.h"

#include <QString>

namespace Library::Application {

// 统一权限策略端口：应用服务通过它在业务入口强制授权。
class IAuthorizationService
{
public:
    virtual ~IAuthorizationService() = default;
    virtual bool canManageBooks(const Session &session) const = 0;
    virtual bool canManageReaders(const Session &session) const = 0;
    virtual bool canManageWorkers(const Session &session) const = 0;
    virtual bool canManageAdministrators(const Session &session) const = 0;
    virtual bool canManageWorker(const Session &session, const Worker &target) const = 0;
    virtual bool canAssignWorkerRole(const Session &session, WorkerRole role) const = 0;
    virtual bool canViewStatistics(const Session &session) const = 0;
    virtual bool canActForReader(const Session &session, int readerId) const = 0;
};

inline OperationResult requirePermission(bool allowed, const Session &actor,
                                         const QString &message)
{
    if (!actor.authenticated) {
        return OperationResult::failure(QStringLiteral("登录状态已失效，请重新登录。"),
                                        ErrorCode::Unauthenticated);
    }
    if (!allowed) {
        return OperationResult::failure(message, ErrorCode::Forbidden);
    }
    return OperationResult::success();
}

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_AUTHORIZATION_H
