#ifndef LIBRARY_APPLICATION_LOANAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_LOANAPPLICATIONSERVICE_H

// 借阅应用服务：负责借阅、归还、续借、预约及罚款计算的 DTO 与规则。

#include "application/Authorization.h"
#include "application/contracts/ServiceContracts.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "common/QueryResult.h"
#include "common/Session.h"
#include "domain/Book.h"
#include "domain/Loan.h"
#include "domain/User.h"

#include <QDate>
#include <QList>
#include <QString>
#include <functional>

namespace Library::Application {

struct BorrowRules {
    int loanDays = 30;
    int maxRenewals = 1;
    int fineCentsPerDay = 0;
};

struct BorrowQuery {
    // status 语义：0 全部、1 借阅中（不含逾期）、2 已逾期、3 已归还、
    // 4 即将到期（7 天内）、5 当前借阅（未归还，含逾期）。
    static constexpr int CurrentLoans = 5;

    QString keyword;
    int readerId = 0;
    int status = 0;
    QDate today;
};

struct LoanView {
    Loan loan;
    QString readerLabel;
    QString bookLabel;
    bool overdue = false;
    int overdueDays = 0;
    int fineCents = 0;
    QString statusText() const;
    QString fineText() const;
};

struct LoanOverview {
    int activeLoans = 0;
    int dueSoonLoans = 0;
    int overdueLoans = 0;
    int availableCopies = 0;
};

class LoanApplicationService final : public IBorrowService
{
public:
    LoanApplicationService(ILoanRepository &loans,
                           IReservationRepository &reservations,
                           IBookRepository &books,
                           IReaderRepository &readers,
                           const IAuthorizationService &authorization,
                           const IInformationService *information = nullptr);

    OperationResult borrowBook(const Session &actor, int readerId, int bookId) override;
    OperationResult returnBook(const Session &actor, int readerId, int bookId) override;
    OperationResult renewBook(const Session &actor, int readerId, int bookId) override;
    QueryResult<Loan> currentLoans(const Session &actor, int readerId = 0) const override;

    OperationResult reserveBook(const Session &actor, int readerId, int bookId);
    OperationResult cancelReservation(const Session &actor, int reservationId);
    QueryResult<Reservation> reservations(const Session &actor, int readerId = 0) const;

    QueryResult<LoanView> searchLoans(const Session &actor, const BorrowQuery &query) const;
    QueryResult<LoanOverview> overview(const Session &actor, int readerId = 0) const;
    LoanView view(const Loan &loan) const;

    BorrowRules rules() const;
    bool isOverdue(const Loan &loan) const;
    int overdueDays(const Loan &loan) const;
    int fineCents(const Loan &loan) const;
    QDate today() const;
    void setToday(const QDate &date);

    int queuePosition(int bookId, int reservationId) const;
    QString readerLabel(int readerId) const;
    QString bookLabel(int bookId) const;
    QueryResult<Book> allBooks() const;
    QueryResult<Reader> allReaders() const;

private:
    OperationResult requireReaderScope(const Session &actor, int readerId,
                                       const QString &message) const;
    // 黑名单/停用规则属于应用层：所有仓储实现与所有入口都必须在业务写入前拦截。
    OperationResult requireBorrowableReader(int readerId) const;
    QueryResult<int> effectiveReaderScope(const Session &actor, int readerId,
                                          const QString &message) const;
    QueryResult<Loan> allLoans(int readerId = 0) const;
    QueryResult<Reservation> allReservations(int readerId = 0) const;
    LoanView buildView(const Loan &loan, const BorrowRules &rules) const;

    ILoanRepository &loanRepository;
    IReservationRepository &reservationRepository;
    IBookRepository &bookRepository;
    IReaderRepository &readerRepository;
    const IAuthorizationService &authorization;
    const IInformationService *information = nullptr;
    QDate fixedToday;
};

} // namespace Library::Application
#endif // LIBRARY_APPLICATION_LOANAPPLICATIONSERVICE_H
