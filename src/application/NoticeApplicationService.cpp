#include "application/NoticeApplicationService.h"

#include <QDate>
#include <QDateTime>
#include <QStringList>

namespace Library::Application {
namespace {

constexpr int kMaxReminderLines = 20;

QString reminderLine(const LoanReminder &reminder, bool overdue)
{
    if (overdue) {
        return QStringLiteral("- %1，应还 %2，已逾期 %3 天")
            .arg(reminder.bookLabel,
                 reminder.dueDate.toString(QStringLiteral("yyyy-MM-dd")))
            .arg(reminder.overdueDays);
    }
    return QStringLiteral("- %1，应还 %2")
        .arg(reminder.bookLabel,
             reminder.dueDate.toString(QStringLiteral("yyyy-MM-dd")));
}

} // namespace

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

OperationResult NoticeApplicationService::sendDueReminder(const Session &actor,
                                                          const QList<LoanReminder> &dueSoon,
                                                          const QList<LoanReminder> &overdue,
                                                          int &remindedCount)
{
    remindedCount = 0;
    if (const auto permitted = requirePermission(authorization.canManageBooks(actor), actor,
                                                 QStringLiteral("当前账号无权发送借阅到期提醒。"));
        !permitted.ok) return permitted;
    if (dueSoon.isEmpty() && overdue.isEmpty()) {
        return OperationResult::success(QStringLiteral("当前没有即将到期或已逾期的借阅，无需发送提醒。"));
    }

    const int total = dueSoon.size() + overdue.size();
    QStringList lines;
    lines << QStringLiteral("以下图书即将到期或已逾期，请及时归还或办理续借：");
    for (const auto &reminder : overdue) {
        if (lines.size() > kMaxReminderLines) break;
        lines << reminderLine(reminder, true);
    }
    for (const auto &reminder : dueSoon) {
        if (lines.size() > kMaxReminderLines) break;
        lines << reminderLine(reminder, false);
    }
    if (total + 1 > lines.size()) {
        lines << QStringLiteral("……另有 %1 条，请在借阅管理页查看。")
                     .arg(total + 1 - lines.size());
    }

    Notice notice;
    notice.title = QStringLiteral("图书借阅到期提醒（%1）")
                       .arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    notice.content = lines.join(QLatin1Char('\n'));
    notice.published = true;
    notice.createdAt = QDateTime::currentDateTime();
    if (const auto saved = repository.insert(notice); !saved.ok) return saved;

    remindedCount = total;
    return OperationResult::success(
        QStringLiteral("已发送借阅到期提醒，覆盖 %1 条即将到期/逾期借阅。").arg(total));
}

} // namespace Library::Application
