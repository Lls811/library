#ifndef LIBRARY_APPLICATION_NOTICEAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_NOTICEAPPLICATIONSERVICE_H

#include "application/Authorization.h"
#include "application/contracts/PresentationContracts.h"
#include "application/dto/NotificationSnapshot.h"
#include "application/dto/NoticeRecord.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "common/QueryResult.h"
#include "common/Session.h"

#include <QList>
#include <QString>

namespace Library::Application {

using Notice = Library::NoticeRecord;

class NoticeApplicationService : public INoticeFacade
{
public:
    NoticeApplicationService(INoticeRepository &repository,
                             const IAuthorizationService &authorization);

    QueryResult<Notice> all() const;
    QueryResult<Notice> page(const PageRequest &request) const;
    OperationResult add(const Session &actor, const QString &title, const QString &content);
    OperationResult update(const Session &actor, int id, const QString &title,
                           const QString &content);
    OperationResult remove(const Session &actor, int id);
    OperationResult setPublished(const Session &actor, int id, bool published);
    // 馆员在借阅管理页发送「图书借阅到期提醒」：把即将到期/已逾期借阅汇总成一条
    // 已发布公告，读者在通知中心即可看到。管理员不代办借阅，故用 canManageBooks 授权。
    OperationResult sendDueReminder(const Session &actor,
                                    const QList<LoanReminder> &dueSoon,
                                    const QList<LoanReminder> &overdue,
                                    int &remindedCount);

private:
    INoticeRepository &repository;
    const IAuthorizationService &authorization;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_NOTICEAPPLICATIONSERVICE_H
