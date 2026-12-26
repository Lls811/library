#include "application/LoanApplicationService.h"

#include <QStringList>
#include <algorithm>

namespace Library::Application {

LoanApplicationService::LoanApplicationService(ILoanRepository &loans,
                                                IReservationRepository &reservations,
                                                IBookRepository &books,
                                                IReaderRepository &readers,
                                                const IAuthorizationService &authorization,
                                                const IInformationService *information)
    : loanRepository(loans), reservationRepository(reservations), bookRepository(books),
      readerRepository(readers), authorization(authorization), information(information)
{
}

OperationResult LoanApplicationService::requireReaderScope(const Session &actor, int readerId,
                                                            const QString &message) const
{
    return requirePermission(authorization.canActForReader(actor, readerId), actor, message);
}

OperationResult LoanApplicationService::requireBorrowableReader(int readerId) const
{
    Reader reader;
    bool found = false;
    const auto loaded = readerRepository.findById(readerId, reader, found);
    if (!loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    if (!reader.enabled) {
        return OperationResult::failure(QStringLiteral("该读者账号已停用，不能办理借阅。"),
                                        ErrorCode::Forbidden);
    }
    if (reader.blacklisted) {
        return OperationResult::failure(QStringLiteral("该读者已被列入黑名单，不能办理借阅。"),
                                        ErrorCode::Forbidden);
    }
    return OperationResult::success();
}

QueryResult<int> LoanApplicationService::effectiveReaderScope(const Session &actor, int readerId,
                                                               const QString &message) const
{
    if (!actor.authenticated) {
        return QueryResult<int>::failure(QStringLiteral("登录状态已失效，请重新登录。"),
                                         ErrorCode::Unauthenticated);
    }
    if (actor.role == WorkerRole::Reader) {
        return QueryResult<int>::success(QList<int>{actor.userId},
                                         PageRequest{1, PageRequest::MaximumPageSize}, 1);
    }
    if (!authorization.canManageBooks(actor)) {
        return QueryResult<int>::failure(message, ErrorCode::Forbidden);
    }
    return QueryResult<int>::success(QList<int>{qMax(0, readerId)},
                                     PageRequest{1, PageRequest::MaximumPageSize}, 1);
}

BorrowRules LoanApplicationService::rules() const
{
    BorrowRules result;
    if (!information) return result;
    const auto system = information->information();
    result.loanDays = qBound(1, system.loanDays, 365);
    result.maxRenewals = qBound(0, system.maxRenewals, 10);
    result.fineCentsPerDay = qMax(0, system.overdueFineCentsPerDay);
    return result;
}

QDate LoanApplicationService::today() const
{
    return fixedToday.isValid() ? fixedToday : QDate::currentDate();
}

void LoanApplicationService::setToday(const QDate &date)
{
    fixedToday = date;
}

bool LoanApplicationService::isOverdue(const Loan &loan) const
{
    return !loan.returned && loan.dueDate.isValid() && loan.dueDate < today();
}

int LoanApplicationService::overdueDays(const Loan &loan) const
{
    if (!loan.dueDate.isValid()) return 0;
    const QDate end = (loan.returned && loan.returnDate.isValid()) ? loan.returnDate : today();
    if (end <= loan.dueDate) return 0;
    return int(loan.dueDate.daysTo(end));
}

int LoanApplicationService::fineCents(const Loan &loan) const
{
    return overdueDays(loan) * rules().fineCentsPerDay;
}

QString LoanView::statusText() const
{
    if (loan.returned) return QStringLiteral("已归还");
    if (overdue) return QStringLiteral("已逾期 %1 天").arg(overdueDays);
    return QStringLiteral("借阅中");
}

QString LoanView::fineText() const
{
    if (fineCents <= 0) return QStringLiteral("—");
    return QStringLiteral("%1 元").arg(QString::number(fineCents / 100.0, 'f', 2));
}

QueryResult<Loan> LoanApplicationService::allLoans(int readerId) const
{
    return loadAllPages<Loan>([this, readerId](const PageRequest &request, PageResult<Loan> &page) {
        return loanRepository.list(readerId, request, page);
    });
}

QueryResult<Reservation> LoanApplicationService::allReservations(int readerId) const
{
    return loadAllPages<Reservation>([this, readerId](const PageRequest &request,
                                                       PageResult<Reservation> &page) {
        return reservationRepository.list(readerId, request, page);
    });
}

LoanView LoanApplicationService::buildView(const Loan &loan, const BorrowRules &rule) const
{
    LoanView row;
    row.loan = loan;
    row.readerLabel = readerLabel(loan.readerId);
    row.bookLabel = bookLabel(loan.bookId);
    row.overdue = isOverdue(loan);
    row.overdueDays = overdueDays(loan);
    row.fineCents = row.overdueDays * rule.fineCentsPerDay;
    return row;
}

LoanView LoanApplicationService::view(const Loan &loan) const
{
    return buildView(loan, rules());
}

QString LoanApplicationService::readerLabel(int readerId) const
{
    Reader reader; bool found = false;
    if (readerRepository.findById(readerId, reader, found).ok && found) {
        return QString::number(reader.id) + " - " + reader.name;
    }
    return QStringLiteral("%1 - 未知读者").arg(readerId);
}

QString LoanApplicationService::bookLabel(int bookId) const
{
    Book book; bool found = false;
    if (bookRepository.findById(bookId, book, found).ok && found) {
        return QString::number(book.id) + " - " + book.title;
    }
    return QStringLiteral("%1 - 未知图书").arg(bookId);
}

QueryResult<Book> LoanApplicationService::allBooks() const
{
    QList<Book> result;
    const auto listed = bookRepository.list(result);
    if (!listed.ok) return QueryResult<Book>::failure(listed);
    return QueryResult<Book>::success(result, PageRequest{1, PageRequest::MaximumPageSize},
                                      result.size());
}

QueryResult<Reader> LoanApplicationService::allReaders() const
{
    return loadAllPages<Reader>([this](const PageRequest &request, PageResult<Reader> &page) {
        return readerRepository.search({}, request, page);
    });
}

OperationResult LoanApplicationService::borrowBook(const Session &actor, int readerId, int bookId)
{
    if (const auto permitted = requireReaderScope(actor, readerId,
                                                  QStringLiteral("当前账号无权为该读者办理借阅。"));
        !permitted.ok) return permitted;
    if (const auto eligible = requireBorrowableReader(readerId); !eligible.ok) return eligible;
    Loan created;
    const auto result = loanRepository.borrow(readerId, bookId, today(), rules().loanDays, created);
    if (!result.ok) return result;
    return OperationResult::success(
        QStringLiteral("借书成功，应还日期 %1。").arg(created.dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
}

OperationResult LoanApplicationService::returnBook(const Session &actor, int readerId, int bookId)
{
    if (const auto permitted = requireReaderScope(actor, readerId,
                                                  QStringLiteral("当前账号无权为该读者办理归还。"));
        !permitted.ok) return permitted;
    Loan returned;
    int promoted = 0;
    const auto result = loanRepository.returnBook(readerId, bookId, today(), returned, promoted);
    if (!result.ok) return result;
    const int days = overdueDays(returned);
    const int fine = days * rules().fineCentsPerDay;
    QString message = QStringLiteral("还书成功");
    if (days > 0) {
        message += QStringLiteral("，逾期 %1 天，罚金 %2 元")
                       .arg(days).arg(QString::number(fine / 100.0, 'f', 2));
    }
    message += QStringLiteral("。");
    if (promoted > 0) message += QStringLiteral("已按预约顺序通知 %1 位排队读者。").arg(promoted);
    return OperationResult::success(message);
}

OperationResult LoanApplicationService::renewBook(const Session &actor, int readerId, int bookId)
{
    if (const auto permitted = requireReaderScope(actor, readerId,
                                                  QStringLiteral("当前账号无权为该读者办理续借。"));
        !permitted.ok) return permitted;
    if (const auto eligible = requireBorrowableReader(readerId); !eligible.ok) return eligible;
    Loan renewed;
    const auto rule = rules();
    return loanRepository.renew(readerId, bookId, today(), rule.loanDays, rule.maxRenewals, renewed);
}

OperationResult LoanApplicationService::reserveBook(const Session &actor, int readerId, int bookId)
{
    if (const auto permitted = requireReaderScope(actor, readerId,
                                                  QStringLiteral("当前账号无权为该读者办理预约。"));
        !permitted.ok) return permitted;
    if (const auto eligible = requireBorrowableReader(readerId); !eligible.ok) return eligible;
    Reservation created;
    const auto result = reservationRepository.reserve(readerId, bookId, today(), created);
    if (!result.ok) return result;
    return OperationResult::success(
        QStringLiteral("预约成功，当前排在第 %1 位。").arg(queuePosition(bookId, created.id)));
}

OperationResult LoanApplicationService::cancelReservation(const Session &actor, int reservationId)
{
    Reservation target;
    bool found = false;
    const auto lookup = reservationRepository.findById(reservationId, target, found);
    if (!lookup.ok) return lookup;
    if (!found) return OperationResult::failure(QStringLiteral("预约记录不存在。"), ErrorCode::NotFound);
    if (const auto permitted = requireReaderScope(actor, target.readerId,
                                                  QStringLiteral("当前账号无权取消该预约。"));
        !permitted.ok) return permitted;
    int promoted = 0;
    const auto result = reservationRepository.cancel(reservationId, today(), promoted);
    if (!result.ok) return result;
    return OperationResult::success(promoted > 0
        ? QStringLiteral("已取消预约，并按顺序通知了下一位预约读者。")
        : QStringLiteral("已取消预约。"));
}

QueryResult<Reservation> LoanApplicationService::reservations(const Session &actor, int readerId) const
{
    const auto scope = effectiveReaderScope(actor, readerId,
                                            QStringLiteral("当前账号无权查看预约记录。"));
    if (!scope.ok) return QueryResult<Reservation>::failure(scope.message, scope.code);
    auto result = allReservations(scope.items.first());
    if (!result.ok) return result;
    std::sort(result.items.begin(), result.items.end(), [](const Reservation &left,
                                                            const Reservation &right) {
        return left.id < right.id;
    });
    return result;
}

QueryResult<Loan> LoanApplicationService::currentLoans(const Session &actor, int readerId) const
{
    const auto scope = effectiveReaderScope(actor, readerId,
                                            QStringLiteral("当前账号无权查看借阅记录。"));
    if (!scope.ok) return QueryResult<Loan>::failure(scope.message, scope.code);
    auto result = allLoans(scope.items.first());
    if (!result.ok) return result;
    result.items.erase(std::remove_if(result.items.begin(), result.items.end(),
                                      [](const Loan &loan) { return loan.returned; }),
                       result.items.end());
    result.totalItems = result.items.size();
    return result;
}

QueryResult<LoanOverview> LoanApplicationService::overview(const Session &actor, int readerId) const
{
    const auto scope = effectiveReaderScope(actor, readerId,
                                            QStringLiteral("当前账号无权查看借阅概览。"));
    if (!scope.ok) return QueryResult<LoanOverview>::failure(scope.message, scope.code);
    const auto loans = allLoans(scope.items.first());
    if (!loans.ok) return QueryResult<LoanOverview>::failure(loans.message, loans.code);
    const auto books = allBooks();
    if (!books.ok) return QueryResult<LoanOverview>::failure(books.message, books.code);

    LoanOverview result;
    const QDate current = today();
    for (const auto &loan : loans.items) {
        if (loan.returned) continue;
        ++result.activeLoans;
        if (isOverdue(loan)) {
            ++result.overdueLoans;
        } else if (loan.dueDate.isValid() && loan.dueDate >= current
                   && loan.dueDate <= current.addDays(7)) {
            ++result.dueSoonLoans;
        }
    }
    for (const auto &book : books.items) {
        if (!book.archived) result.availableCopies += book.available;
    }
    return QueryResult<LoanOverview>::success(QList<LoanOverview>{result},
                                              PageRequest{1, PageRequest::MaximumPageSize}, 1);
}

int LoanApplicationService::queuePosition(int bookId, int reservationId) const
{
    std::optional<Reservation> target;
    const auto loaded = allReservations();
    if (!loaded.ok) return 0;
    for (const auto &reservation : loaded.items) {
        if (reservation.id == reservationId) { target = reservation; break; }
    }
    if (!target) return 0;
    int position = 0;
    for (const auto &reservation : loaded.items) {
        if (reservation.bookId != bookId || reservation.state != ReservationState::Waiting) continue;
        if (reservation.createdDate < target->createdDate
            || (reservation.createdDate == target->createdDate && reservation.id <= target->id)) {
            ++position;
        }
    }
    return position;
}

QueryResult<LoanView> LoanApplicationService::searchLoans(const Session &actor,
                                                           const BorrowQuery &query) const
{
    const auto scope = effectiveReaderScope(actor, query.readerId,
                                            QStringLiteral("当前账号无权查看借阅记录。"));
    if (!scope.ok) return QueryResult<LoanView>::failure(scope.message, scope.code);
    const auto loans = allLoans(scope.items.first());
    if (!loans.ok) return QueryResult<LoanView>::failure(loans.message, loans.code);

    const auto rule = rules();
    const auto keyword = query.keyword.trimmed();
    const QDate current = today();
    const QDate soonLimit = current.addDays(7);
    QList<LoanView> rows;
    for (const auto &loan : loans.items) {
        auto row = buildView(loan, rule);
        if (!keyword.isEmpty()
            && !row.readerLabel.contains(keyword, Qt::CaseInsensitive)
            && !row.bookLabel.contains(keyword, Qt::CaseInsensitive)) continue;
        if (query.status == 1 && (loan.returned || row.overdue)) continue;
        if (query.status == 2 && !row.overdue) continue;
        if (query.status == 3 && !loan.returned) continue;
        if (query.status == 4
            && (loan.returned || !loan.dueDate.isValid()
                || loan.dueDate < current || loan.dueDate > soonLimit)) continue;
        // 我的借阅：只显示尚未归还的记录，逾期图书仍留在当前借阅列表中。
        if (query.status == BorrowQuery::CurrentLoans && loan.returned) continue;
        rows.append(row);
    }
    std::sort(rows.begin(), rows.end(), [](const LoanView &left, const LoanView &right) {
        if (left.loan.returned != right.loan.returned) return !left.loan.returned;
        if (left.loan.dueDate != right.loan.dueDate) return left.loan.dueDate < right.loan.dueDate;
        return left.loan.bookId < right.loan.bookId;
    });
    return QueryResult<LoanView>::success(rows, PageRequest{1, PageRequest::MaximumPageSize},
                                          rows.size());
}

} // namespace Library::Application
