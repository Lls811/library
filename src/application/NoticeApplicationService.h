#ifndef LIBRARY_APPLICATION_NOTICEAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_NOTICEAPPLICATIONSERVICE_H

#include "application/Authorization.h"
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

class NoticeApplicationService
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

private:
    INoticeRepository &repository;
    const IAuthorizationService &authorization;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_NOTICEAPPLICATIONSERVICE_H
