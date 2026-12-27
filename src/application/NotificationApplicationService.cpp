#include "application/NotificationApplicationService.h"

#include "application/Authorization.h"

#include <QDate>
#include <QHash>
#include <algorithm>

namespace Library::Application {

NotificationApplicationService::NotificationApplicationService(ILoanRepository &loans,
                                                               INoticeRepository &notices,
                                                               IBookRepository &books)
    : loanRepository(loans), noticeRepository(notices), bookRepository(books)
{
}

OperationResult NotificationApplicationService::load(const Session &actor,
                                                     NotificationSnapshot &snapshot) const
{
    if (const auto permitted = requirePermission(actor.authenticated, actor,
                                                 QStringLiteral("登录状态已失效，请重新登录。"));
        !permitted.ok) return permitted;

    const auto notices = loadAllPages<NoticeRecord>(
        [this](const PageRequest &request, PageResult<NoticeRecord> &page) {
            return noticeRepository.list(request, page);
        });
    if (!notices.ok) return OperationResult::failure(notices.message, notices.code);

    NotificationSnapshot result;
    for (const auto &notice : notices.items) {
        if (notice.published) result.publishedNotices.append(notice);
    }

    // 管理员只处理系统公告，不参与借阅提醒；借阅提醒面向馆员和读者本人。
    if (actor.role == WorkerRole::Administrator) {
        snapshot = result;
        return OperationResult::success();
    }

    QList<Book> books;
    if (const auto loaded = bookRepository.listMetadata(books); !loaded.ok) return loaded;
    const auto loans = loadAllPages<Loan>(
        [this](const PageRequest &request, PageResult<Loan> &page) {
            return loanRepository.list(0, request, page);
        });
    if (!loans.ok) return OperationResult::failure(loans.message, loans.code);

    QHash<int, QString> labels;
    for (const auto &book : books) {
        labels.insert(book.id, QStringLiteral("%1 - %2").arg(book.id).arg(book.title));
    }

    const QDate today = QDate::currentDate();
    const QDate soonLimit = today.addDays(7);
    for (const auto &loan : loans.items) {
        if (loan.returned || !loan.dueDate.isValid()) continue;
        if (actor.role == WorkerRole::Reader && loan.readerId != actor.userId) continue;
        if (loan.dueDate > soonLimit) continue;
        LoanReminder reminder;
        reminder.bookId = loan.bookId;
        reminder.bookLabel = labels.value(loan.bookId,
                                          QStringLiteral("%1 - 未知图书").arg(loan.bookId));
        reminder.dueDate = loan.dueDate;
        reminder.overdueDays = loan.dueDate < today ? int(loan.dueDate.daysTo(today)) : 0;
        if (loan.dueDate < today) {
            result.overdueLoans.append(reminder);
        } else {
            result.dueSoonLoans.append(reminder);
        }
    }
    const auto byDueDate = [](const LoanReminder &left, const LoanReminder &right) {
        if (left.dueDate != right.dueDate) return left.dueDate < right.dueDate;
        return left.bookId < right.bookId;
    };
    std::sort(result.overdueLoans.begin(), result.overdueLoans.end(), byDueDate);
    std::sort(result.dueSoonLoans.begin(), result.dueSoonLoans.end(), byDueDate);

    snapshot = result;
    return OperationResult::success();
}

} // namespace Library::Application
