#include "include/team2_circulation/borrowservice.h"

#include "include/database/librarydatabase.h"

#include <QStringList>
#include <algorithm>

namespace Library::Team2 {

BorrowService::BorrowService(QList<Book> &books, QList<Loan> &loans,
                             QList<Reservation> &reservations, QList<Reader> &readers,
                             const IInformationService *information)
    : books(books), loans(loans), reservationStore(reservations), readers(readers),
      information(information)
{
}

BorrowRules BorrowService::rules() const
{
    BorrowRules result;
    if (!information) {
        return result;
    }
    const auto system = information->information();
    result.loanDays = qBound(1, system.loanDays, 365);
    result.maxRenewals = qBound(0, system.maxRenewals, 10);
    result.fineCentsPerDay = qMax(0, system.overdueFineCentsPerDay);
    return result;
}

QDate BorrowService::today() const
{
    // 测试可以注入固定日期；业务代码不传日期，始终使用系统日期。
    return fixedToday.isValid() ? fixedToday : QDate::currentDate();
}

void BorrowService::setToday(const QDate &date)
{
    fixedToday = date;
}

bool BorrowService::reloadAfterDatabaseWrite(QString &warning)
{
    if (!database || !database->isReady()) {
        warning = QStringLiteral("数据库连接不可用，无法刷新本地业务数据。");
        return false;
    }

    QList<Book> latestBooks;
    QList<Reader> latestReaders;
    QList<Loan> latestLoans;
    QList<Reservation> latestReservations;
    QList<Library::Kind> latestKinds;
    QList<Library::Worker> latestWorkers;
    int nextBookId = 1000;
    int nextReaderId = 1;
    int nextWorkerId = 10000;
    if (!database->load(latestBooks, latestReaders, latestLoans, latestReservations,
                        latestKinds, nextBookId, nextReaderId)
        || !database->loadUserAccounts(latestReaders, latestWorkers, nextWorkerId)) {
        warning = database->lastError();
        return false;
    }

    books = std::move(latestBooks);
    readers = std::move(latestReaders);
    loans = std::move(latestLoans);
    reservationStore = std::move(latestReservations);
    warning.clear();
    return true;
}

bool BorrowService::isOverdue(const Loan &loan) const
{
    return !loan.returned && loan.dueDate.isValid() && loan.dueDate < today();
}

int BorrowService::overdueDays(const Loan &loan) const
{
    if (!loan.dueDate.isValid()) {
        return 0;
    }
    // 已归还的记录按实际归还日计算，这样历史罚金不会随着时间继续增长。
    const QDate end = (loan.returned && loan.returnDate.isValid()) ? loan.returnDate : today();
    if (end <= loan.dueDate) {
        return 0;
    }
    return static_cast<int>(loan.dueDate.daysTo(end));
}

int BorrowService::fineCents(const Loan &loan) const
{
    return overdueDays(loan) * rules().fineCentsPerDay;
}

QString LoanView::statusText() const
{
    if (loan.returned) {
        return QStringLiteral("已归还");
    }
    if (overdue) {
        return QStringLiteral("已逾期 %1 天").arg(overdueDays);
    }
    return QStringLiteral("借阅中");
}

QString LoanView::fineText() const
{
    if (fineCents <= 0) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1 元").arg(QString::number(fineCents / 100.0, 'f', 2));
}

LoanView BorrowService::buildView(const Loan &loan, const BorrowRules &rule) const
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

LoanView BorrowService::view(const Loan &loan) const
{
    return buildView(loan, rules());
}

QString BorrowService::readerLabel(int readerId) const
{
    for (const auto &reader : readers) {
        if (reader.id == readerId) {
            return QString::number(reader.id) + " - " + reader.name;
        }
    }
    return QStringLiteral("%1 - 未知读者").arg(readerId);
}

QString BorrowService::bookLabel(int bookId) const
{
    for (const auto &book : books) {
        if (book.id == bookId) {
            return QString::number(book.id) + " - " + book.title;
        }
    }
    return QStringLiteral("%1 - 未知图书").arg(bookId);
}

Book *BorrowService::findBook(int bookId)
{
    for (auto &book : books) {
        if (book.id == bookId) {
            return &book;
        }
    }
    return nullptr;
}

const Book *BorrowService::findBook(int bookId) const
{
    for (const auto &book : books) {
        if (book.id == bookId) {
            return &book;
        }
    }
    return nullptr;
}

Reader *BorrowService::findReader(int readerId)
{
    for (auto &reader : readers) {
        if (reader.id == readerId) {
            return &reader;
        }
    }
    return nullptr;
}

OperationResult BorrowService::validateReader(const Reader &reader) const
{
    if (!reader.enabled) {
        return OperationResult::failure(QStringLiteral("该读者账号已停用，不能办理借阅。"));
    }
    if (reader.blacklisted) {
        return OperationResult::failure(QStringLiteral("该读者已被列入黑名单，不能办理借阅。"));
    }
    return OperationResult::success();
}

const Loan *BorrowService::findActiveLoan(int readerId, int bookId) const
{
    for (const auto &loan : loans) {
        if (loan.readerId == readerId && loan.bookId == bookId && !loan.returned) {
            return &loan;
        }
    }
    return nullptr;
}

const Reservation *BorrowService::findActiveReservation(int readerId, int bookId) const
{
    for (const auto &reservation : reservationStore) {
        if (reservation.readerId == readerId && reservation.bookId == bookId
            && (reservation.state == ReservationState::Waiting
                || reservation.state == ReservationState::Ready)) {
            return &reservation;
        }
    }
    return nullptr;
}

bool BorrowService::hasOtherActiveReservation(int bookId, int readerId) const
{
    for (const auto &reservation : reservationStore) {
        if (reservation.bookId == bookId && reservation.readerId != readerId
            && (reservation.state == ReservationState::Waiting
                || reservation.state == ReservationState::Ready)) {
            return true;
        }
    }
    return false;
}

int BorrowService::nextReservationId() const
{
    int next = 1;
    for (const auto &reservation : reservationStore) {
        next = qMax(next, reservation.id + 1);
    }
    return next;
}

int BorrowService::queuePosition(int bookId, int reservationId) const
{
    const Reservation *target = nullptr;
    for (const auto &reservation : reservationStore) {
        if (reservation.id == reservationId) {
            target = &reservation;
            break;
        }
    }
    if (!target) {
        return 0;
    }

    int position = 0;
    for (const auto &reservation : reservationStore) {
        if (reservation.bookId != bookId || reservation.state != ReservationState::Waiting) {
            continue;
        }
        const bool before = reservation.createdDate < target->createdDate
                            || (reservation.createdDate == target->createdDate
                                && reservation.id <= target->id);
        if (before) {
            ++position;
        }
    }
    return position;
}

int BorrowService::promoteNextReservation(int bookId)
{
    const Book *book = findBook(bookId);
    if (!book) {
        return 0;
    }

    auto readyCount = std::count_if(reservationStore.cbegin(), reservationStore.cend(),
                                    [bookId](const Reservation &reservation) {
                                        return reservation.bookId == bookId
                                               && reservation.state == ReservationState::Ready;
                                    });

    int promoted = 0;
    // 待取书数量不能超过当前可借册数，否则读者到馆会拿不到书。
    while (readyCount < book->available) {
        int candidateId = 0;
        QDate candidateDate;
        for (const auto &reservation : reservationStore) {
            if (reservation.bookId != bookId || reservation.state != ReservationState::Waiting) {
                continue;
            }
            const bool earlier = candidateId == 0 || reservation.createdDate < candidateDate
                                 || (reservation.createdDate == candidateDate
                                     && reservation.id < candidateId);
            if (earlier) {
                candidateId = reservation.id;
                candidateDate = reservation.createdDate;
            }
        }
        if (candidateId == 0) {
            break;
        }
        for (auto &reservation : reservationStore) {
            if (reservation.id == candidateId) {
                reservation.state = ReservationState::Ready;
                reservation.readyDate = today();
                break;
            }
        }
        ++readyCount;
        ++promoted;
    }
    return promoted;
}

OperationResult BorrowService::borrowBook(int readerId, int bookId)
{
    if (database) {
        Loan createdLoan;
        auto result = database->borrowBook(readerId, bookId, today(),
                                            rules().loanDays, createdLoan);
        if (!result.ok) {
            return result;
        }
        QString warning;
        if (!reloadAfterDatabaseWrite(warning)) {
            result.message += QStringLiteral(" 数据库已提交，但本地刷新失败：%1").arg(warning);
        }
        return result;
    }

    auto *reader = findReader(readerId);
    if (!reader) {
        return OperationResult::failure(QStringLiteral("读者不存在。"));
    }
    const auto readerCheck = validateReader(*reader);
    if (!readerCheck.ok) {
        return readerCheck;
    }

    auto *book = findBook(bookId);
    if (!book) {
        return OperationResult::failure(QStringLiteral("图书不存在。"));
    }
    if (book->archived) {
        return OperationResult::failure(QStringLiteral("该图书已下架，不能借阅。"));
    }
    if (book->available <= 0) {
        if (findActiveReservation(readerId, bookId)) {
            return OperationResult::failure(QStringLiteral("该书暂无库存，该读者已在预约队列中。"));
        }
        return OperationResult::failure(QStringLiteral("该书暂无可借库存，可以先预约。"));
    }
    if (findActiveLoan(readerId, bookId)) {
        return OperationResult::failure(QStringLiteral("该读者已借阅此书，尚未归还。"));
    }

    const auto borrowDate = today();
    const auto dueDate = borrowDate.addDays(rules().loanDays);
    loans.append({readerId, bookId, borrowDate, dueDate, {}, false, 0});
    --book->available;

    // 本人预约过该书，借出即视为预约履约。
    for (auto &reservation : reservationStore) {
        if (reservation.readerId == readerId && reservation.bookId == bookId
            && (reservation.state == ReservationState::Waiting
                || reservation.state == ReservationState::Ready)) {
            reservation.state = ReservationState::Fulfilled;
            reservation.readyDate = QDate();
        }
    }

    return OperationResult::success(
        QStringLiteral("借书成功，应还日期 %1。").arg(dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
}

OperationResult BorrowService::returnBook(int readerId, int bookId)
{
    if (database) {
        Loan returnedLoan;
        int promoted = 0;
        auto result = database->returnBook(readerId, bookId, today(),
                                           returnedLoan, promoted);
        if (!result.ok) {
            return result;
        }
        const int days = overdueDays(returnedLoan);
        const int fine = days * rules().fineCentsPerDay;
        result.message = QStringLiteral("还书成功");
        if (days > 0) {
            result.message += QStringLiteral("，逾期 %1 天，罚金 %2 元")
                                  .arg(days)
                                  .arg(QString::number(fine / 100.0, 'f', 2));
        }
        result.message += QStringLiteral("。");
        if (promoted > 0) {
            result.message += QStringLiteral("已按预约顺序通知 %1 位排队读者。").arg(promoted);
        }
        QString warning;
        if (!reloadAfterDatabaseWrite(warning)) {
            result.message += QStringLiteral(" 数据库已提交，但本地刷新失败：%1").arg(warning);
        }
        return result;
    }

    Loan *loan = nullptr;
    for (auto &item : loans) {
        if (item.readerId == readerId && item.bookId == bookId && !item.returned) {
            loan = &item;
            break;
        }
    }
    if (!loan) {
        return OperationResult::failure(QStringLiteral("没有找到该读者这本书的待归还记录。"));
    }

    loan->returned = true;
    loan->returnDate = today();

    auto *book = findBook(bookId);
    if (book) {
        // 防御性上限：库存不会超过总册数。
        book->available = qMin(book->total, book->available + 1);
    }

    // 归还后再计算逾期天数，overdueDays() 会使用归还日期。
    const int days = overdueDays(*loan);
    const int fine = days * rules().fineCentsPerDay;
    const int promoted = promoteNextReservation(bookId);

    QString message = QStringLiteral("还书成功");
    if (days > 0) {
        message += QStringLiteral("，逾期 %1 天，罚金 %2 元")
                       .arg(days)
                       .arg(QString::number(fine / 100.0, 'f', 2));
    }
    message += QStringLiteral("。");
    if (promoted > 0) {
        message += QStringLiteral("已按预约顺序通知 %1 位排队读者。").arg(promoted);
    }
    return OperationResult::success(message);
}

OperationResult BorrowService::renewBook(int readerId, int bookId)
{
    if (database) {
        Loan renewedLoan;
        const auto rule = rules();
        auto result = database->renewBook(readerId, bookId, today(),
                                           rule.loanDays, rule.maxRenewals,
                                           renewedLoan);
        if (!result.ok) {
            return result;
        }
        QString warning;
        if (!reloadAfterDatabaseWrite(warning)) {
            result.message += QStringLiteral(" 数据库已提交，但本地刷新失败：%1").arg(warning);
        }
        return result;
    }

    Loan *loan = nullptr;
    for (auto &item : loans) {
        if (item.readerId == readerId && item.bookId == bookId && !item.returned) {
            loan = &item;
            break;
        }
    }
    if (!loan) {
        return OperationResult::failure(QStringLiteral("没有找到该读者这本书的借阅记录。"));
    }
    if (isOverdue(*loan)) {
        return OperationResult::failure(
            QStringLiteral("该书已逾期 %1 天，请先归还后再借。").arg(overdueDays(*loan)));
    }

    const auto rule = rules();
    if (loan->renewCount >= rule.maxRenewals) {
        return OperationResult::failure(
            QStringLiteral("最多续借 %1 次，已达上限，请先归还。").arg(rule.maxRenewals));
    }
    if (hasOtherActiveReservation(bookId, readerId)) {
        return OperationResult::failure(QStringLiteral("该书有其他读者预约，不能续借。"));
    }

    // 从原应还日期顺延，而不是从今天重新计算，避免续借把书“借得更久”。
    loan->dueDate = loan->dueDate.addDays(rule.loanDays);
    ++loan->renewCount;
    return OperationResult::success(
        QStringLiteral("续借成功，新的应还日期 %1（已续借 %2 次）。")
            .arg(loan->dueDate.toString(QStringLiteral("yyyy-MM-dd")))
            .arg(loan->renewCount));
}

OperationResult BorrowService::reserveBook(int readerId, int bookId)
{
    if (database) {
        Reservation createdReservation;
        auto result = database->reserveBook(readerId, bookId, today(),
                                            createdReservation);
        if (!result.ok) {
            return result;
        }
        QString warning;
        if (!reloadAfterDatabaseWrite(warning)) {
            result.message = QStringLiteral("预约已提交，当前排队位置可能尚未刷新。");
        } else {
            result.message = QStringLiteral("预约成功，当前排在第 %1 位。")
                                 .arg(queuePosition(bookId, createdReservation.id));
        }
        return result;
    }

    auto *reader = findReader(readerId);
    if (!reader) {
        return OperationResult::failure(QStringLiteral("读者不存在。"));
    }
    const auto readerCheck = validateReader(*reader);
    if (!readerCheck.ok) {
        return readerCheck;
    }

    auto *book = findBook(bookId);
    if (!book) {
        return OperationResult::failure(QStringLiteral("图书不存在。"));
    }
    if (book->archived) {
        return OperationResult::failure(QStringLiteral("该图书已下架，不能预约。"));
    }
    if (book->available > 0) {
        return OperationResult::failure(QStringLiteral("该书当前有可借库存，直接借阅即可，无需预约。"));
    }
    if (findActiveLoan(readerId, bookId)) {
        return OperationResult::failure(QStringLiteral("该读者正在借阅此书，不能预约。"));
    }
    if (findActiveReservation(readerId, bookId)) {
        return OperationResult::failure(QStringLiteral("该读者已经预约过这本书了。"));
    }

    Reservation reservation{nextReservationId(), readerId, bookId, today(),
                            ReservationState::Waiting, {}};
    reservationStore.append(reservation);
    return OperationResult::success(
        QStringLiteral("预约成功，当前排在第 %1 位。").arg(queuePosition(bookId, reservation.id)));
}

OperationResult BorrowService::cancelReservation(int reservationId)
{
    if (database) {
        const auto found = std::find_if(
            reservationStore.cbegin(), reservationStore.cend(),
            [reservationId](const Reservation &reservation) {
                return reservation.id == reservationId;
            });
        if (found == reservationStore.cend()) {
            return OperationResult::failure(QStringLiteral("预约记录不存在。"));
        }
        int promoted = 0;
        auto result = database->cancelReservation(reservationId, today(), promoted);
        if (!result.ok) {
            return result;
        }
        QString warning;
        if (!reloadAfterDatabaseWrite(warning)) {
            result.message += QStringLiteral(" 数据库已提交，但本地刷新失败：%1").arg(warning);
        } else if (promoted == 0) {
            result.message = QStringLiteral("已取消预约。");
        } else {
            result.message = QStringLiteral("已取消预约，并按顺序通知了下一位预约读者。");
        }
        return result;
    }

    Reservation *target = nullptr;
    for (auto &reservation : reservationStore) {
        if (reservation.id == reservationId) {
            target = &reservation;
            break;
        }
    }
    if (!target) {
        return OperationResult::failure(QStringLiteral("预约记录不存在。"));
    }
    if (target->state != ReservationState::Waiting && target->state != ReservationState::Ready) {
        return OperationResult::failure(QStringLiteral("该预约已经结束，不能取消。"));
    }

    const bool wasReady = target->state == ReservationState::Ready;
    const int bookId = target->bookId;
    target->state = ReservationState::Cancelled;
    target->readyDate = QDate();

    // 取消“待取书”会让出一个库存位置，下一位排队读者应当补上。
    const int promoted = wasReady ? promoteNextReservation(bookId) : 0;
    if (promoted > 0) {
        return OperationResult::success(QStringLiteral("已取消预约，并按顺序通知了下一位预约读者。"));
    }
    return OperationResult::success(QStringLiteral("已取消预约。"));
}

QList<Reservation> BorrowService::reservations(int readerId) const
{
    QList<Reservation> result;
    for (const auto &reservation : reservationStore) {
        if (readerId > 0 && reservation.readerId != readerId) {
            continue;
        }
        result.append(reservation);
    }
    std::sort(result.begin(), result.end(), [](const Reservation &left, const Reservation &right) {
        return left.id < right.id;
    });
    return result;
}

QList<Reservation> BorrowService::activeReservations(int readerId) const
{
    QList<Reservation> result;
    for (const auto &reservation : reservations(readerId)) {
        if (reservation.state == ReservationState::Waiting
            || reservation.state == ReservationState::Ready) {
            result.append(reservation);
        }
    }
    return result;
}

QList<Loan> BorrowService::currentLoans(int readerId) const
{
    QList<Loan> result;
    for (const auto &loan : loans) {
        if (loan.returned) {
            continue;
        }
        if (readerId > 0 && loan.readerId != readerId) {
            continue;
        }
        result.append(loan);
    }
    return result;
}

int BorrowService::activeLoanCount(int readerId) const
{
    return static_cast<int>(currentLoans(readerId).size());
}

int BorrowService::overdueLoanCount(int readerId) const
{
    int count = 0;
    for (const auto &loan : loans) {
        if (isOverdue(loan) && (readerId <= 0 || loan.readerId == readerId)) {
            ++count;
        }
    }
    return count;
}

QList<LoanView> BorrowService::searchLoans(const BorrowQuery &query) const
{
    const auto rule = rules();
    const auto keyword = query.keyword.trimmed();
    QList<LoanView> rows;

    for (const auto &loan : loans) {
        if (query.readerId > 0 && loan.readerId != query.readerId) {
            continue;
        }

        auto row = buildView(loan, rule);
        if (!keyword.isEmpty()
            && !row.readerLabel.contains(keyword, Qt::CaseInsensitive)
            && !row.bookLabel.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        if (query.status == 1 && (loan.returned || row.overdue)) {
            continue;
        }
        if (query.status == 2 && !row.overdue) {
            continue;
        }
        if (query.status == 3 && !loan.returned) {
            continue;
        }
        rows.append(row);
    }

    // 未归还的排在前面，同期按应还日期升序，逾期记录自然浮到最上面。
    std::sort(rows.begin(), rows.end(), [](const LoanView &left, const LoanView &right) {
        if (left.loan.returned != right.loan.returned) {
            return !left.loan.returned;
        }
        if (left.loan.dueDate != right.loan.dueDate) {
            return left.loan.dueDate < right.loan.dueDate;
        }
        return left.loan.bookId < right.loan.bookId;
    });
    return rows;
}

} // namespace Library::Team2
