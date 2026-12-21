#include "application/AuditApplicationService.h"

namespace Library::Application {

AuditApplicationService::AuditApplicationService(IAuditRepository &repository,
                                         const IAuthorizationService &authorization)
    : repository(repository), authorization(authorization)
{
}

QueryResult<AuditEntry> AuditApplicationService::page(const PageRequest &request) const
{
    if (!request.isValid()) {
        return QueryResult<AuditEntry>::failure(QStringLiteral("分页参数无效。"),
                                        ErrorCode::Validation);
    }
    PageResult<AuditEntry> result;
    const auto loaded = repository.list(request, result);
    if (!loaded.ok) return QueryResult<AuditEntry>::failure(loaded);
    return QueryResult<AuditEntry>::success(result.items, request, result.totalItems);
}

QueryResult<AuditEntry> AuditApplicationService::entries() const
{
    return loadAllPages<AuditEntry>([this](const PageRequest &request,
                                           PageResult<AuditEntry> &page) {
        return repository.list(request, page);
    });
}

OperationResult AuditApplicationService::record(const Session &actor, const QString &action,
                                        const QString &detail)
{
    if (const auto permitted = requirePermission(actor.authenticated, actor,
                                         QStringLiteral("登录状态已失效，请重新登录。"));
        !permitted.ok) return permitted;
    AuditEntry entry;
    entry.time = QDateTime::currentDateTime();
    entry.operatorName = actor.displayName.isEmpty() ? actor.username : actor.displayName;
    entry.action = action;
    entry.detail = detail;
    qint64 id = 0;
    return repository.append(entry, id);
}

OperationResult AuditApplicationService::clear(const Session &actor)
{
    if (const auto permitted = requirePermission(authorization.canManageWorkers(actor), actor,
                                         QStringLiteral("当前账号无权清空操作日志。"));
        !permitted.ok) return permitted;
    const auto result = repository.clear();
    if (!result.ok) return result;
    return OperationResult::success(QStringLiteral("操作日志已清空。"));
}

 } // namespace Library::Application
