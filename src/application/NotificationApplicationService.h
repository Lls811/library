#ifndef LIBRARY_APPLICATION_NOTIFICATIONAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_NOTIFICATIONAPPLICATIONSERVICE_H

#include "application/dto/NotificationSnapshot.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/QueryResult.h"
#include "common/Session.h"

namespace Library::Application {

class NotificationApplicationService
{
public:
    NotificationApplicationService(ILoanRepository &loans, INoticeRepository &notices,
                                   IBookRepository &books);

    OperationResult load(const Session &actor, NotificationSnapshot &snapshot) const;

private:
    ILoanRepository &loanRepository;
    INoticeRepository &noticeRepository;
    IBookRepository &bookRepository;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_NOTIFICATIONAPPLICATIONSERVICE_H
