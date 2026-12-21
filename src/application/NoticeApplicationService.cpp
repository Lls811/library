#include "application/NoticeApplicationService.h"

namespace Library::Application {

NoticeApplicationService::NoticeApplicationService(INoticeRepository &repository,
                                                   const IAuthorizationService &authorization)
    : repository(repository), authorization(authorization)
{
}

QueryResult<Notice> NoticeApplicationService::page(const PageRequest &request) const
{
    if (!request.isValid()) {
        return QueryResult<Notice>::failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    }
    PageResult<Notice> result;
    const auto loaded = repository.list(request, result);
    if (!loaded.ok) return QueryResult<Notice>::failure(loaded);
    return QueryResult<Notice>::success(result.items, request, result.totalItems);
}

QueryResult<Notice> NoticeApplicationService::all() const
{
    return loadAllPages<Notice>([this](const PageRequest &request, PageResult<Notice> &page) {
        return repository.list(request, page);
    });
}

OperationResult NoticeApplicationService::add(const Session &actor, const QString &title,
                                              const QString &content)
{
    if (const auto permitted = requirePermission(authorization.canManageWorkers(actor), actor,
                                                 QStringLiteral("当前账号无权管理公告。"));
        !permitted.ok) return permitted;
    if (title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("公告标题不能为空。"), ErrorCode::Validation);
    }
    Notice notice;
    notice.title = title.trimmed();
    notice.content = content.trimmed();
    notice.published = true;
    notice.createdAt = QDateTime::currentDateTime();
    if (const auto saved = repository.insert(notice); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("公告已添加。"));
}

OperationResult NoticeApplicationService::update(const Session &actor, int id, const QString &title,
                                                 const QString &content)
{
    if (const auto permitted = requirePermission(authorization.canManageWorkers(actor), actor,
                                                 QStringLiteral("当前账号无权管理公告。"));
        !permitted.ok) return permitted;
    if (title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("公告标题不能为空。"), ErrorCode::Validation);
    }
    Notice notice;
    notice.id = id;
    notice.title = title.trimmed();
    notice.content = content.trimmed();
    if (const auto saved = repository.update(notice); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("公告已更新。"));
}

OperationResult NoticeApplicationService::remove(const Session &actor, int id)
{
    if (const auto permitted = requirePermission(authorization.canManageWorkers(actor), actor,
                                                 QStringLiteral("当前账号无权管理公告。"));
        !permitted.ok) return permitted;
    if (const auto removed = repository.remove(id); !removed.ok) return removed;
    return OperationResult::success(QStringLiteral("公告已删除。"));
}

OperationResult NoticeApplicationService::setPublished(const Session &actor, int id, bool published)
{
    if (const auto permitted = requirePermission(authorization.canManageWorkers(actor), actor,
                                                 QStringLiteral("当前账号无权管理公告。"));
        !permitted.ok) return permitted;
    if (const auto saved = repository.setPublished(id, published); !saved.ok) return saved;
    return OperationResult::success(published ? QStringLiteral("公告已发布。") : QStringLiteral("公告已下架。"));
}

} // namespace Library::Application
