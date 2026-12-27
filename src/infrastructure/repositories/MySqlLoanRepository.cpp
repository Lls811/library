#include "infrastructure/repositories/MySqlLoanRepository.h"

#include "infrastructure/mysql/DatabaseTransaction.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace Library::Infrastructure {
namespace {

// available 的唯一真相是 loans 中尚未归还的记录数，而不是在旧值上做 ±1 累加。
// 增量式更新一旦遇到历史漂移、人工修改总量或并发重试，误差会被永久固化；
// 每次借/还后重算即可自愈，并顺带修复旧库已有的不一致。
bool syncBookAvailability(QSqlDatabase *database, int bookId, QString *error)
{
    QSqlQuery query(*database);
    query.prepare(QStringLiteral(
        "UPDATE books SET available = GREATEST(0, LEAST(total, total - "
        "(SELECT COUNT(*) FROM loans WHERE book_id=? AND returned=0))) WHERE id=?"));
    query.addBindValue(bookId);
    query.addBindValue(bookId);
    if (!query.exec()) {
        if (error) *error = query.lastError().text();
        return false;
    }
    return true;
}

} // namespace

MySqlLoanRepository::MySqlLoanRepository(MySqlConnection &connection) : MySqlRepositoryBase(connection) {}
MySqlReservationRepository::MySqlReservationRepository(MySqlConnection &connection) : MySqlRepositoryBase(connection) {}

OperationResult MySqlLoanRepository::list(int readerId, const PageRequest &page, PageResult<Loan> &result) const
{
    if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    if (const auto ready = checkReady(); !ready.ok) return ready;
    result = {};
    result.request = page;
    QSqlQuery count(*db());
    count.prepare(QStringLiteral("SELECT COUNT(*) FROM loans %1").arg(readerId > 0 ? "WHERE reader_id=?" : ""));
    if (readerId > 0) count.addBindValue(readerId);
    if (!count.exec() || !count.next()) return failure(count.lastError().text());
    result.totalItems = count.value(0).toInt();
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT reader_id,book_id,borrow_date,due_date,return_date,returned,renew_count FROM loans %1 ORDER BY id LIMIT ? OFFSET ?")
                      .arg(readerId > 0 ? "WHERE reader_id=?" : ""));
    if (readerId > 0) query.addBindValue(readerId);
    query.addBindValue(page.pageSize);
    query.addBindValue(page.offset());
    if (!query.exec()) return failure(query.lastError().text());
    while (query.next()) {
        result.items.append({query.value(0).toInt(), query.value(1).toInt(), query.value(2).toDate(),
                             query.value(3).toDate(), query.value(4).toDate(), query.value(5).toBool(),
                             query.value(6).toInt()});
    }
    return OperationResult::success();
}

OperationResult MySqlLoanRepository::borrow(
    int readerId, int bookId, const QDate &borrowDate, int loanDays, Loan &createdLoan)
{
    if (!connection.isOpen() || !db()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法办理借阅。"), ErrorCode::Unavailable);
    }
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) {
        setError(db()->lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!lockCoreRevision(errorMessage)) {
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }

    QSqlQuery reader(*db());
    // 用内连接锁定账号行，避免 users 行缺失时把黑名单状态误判为 NULL（可借阅）；
    // 同时避免 MySQL 8 对 LEFT JOIN ... FOR UPDATE 的 nullable 侧加锁限制。
    reader.prepare("SELECT u.enabled,u.blacklisted FROM readers r "
                   "JOIN users u ON u.id=r.id WHERE r.id=? FOR UPDATE");
    reader.addBindValue(readerId);
    if (!reader.exec()) {
        setError(reader.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!reader.next()) {
        return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    }
    if (!reader.value(0).isNull() && !reader.value(0).toBool()) {
        return OperationResult::failure(QStringLiteral("该读者账号已停用，不能办理借阅。"), ErrorCode::Forbidden);
    }
    if (reader.value(1).toBool()) {
        return OperationResult::failure(QStringLiteral("该读者已被列入黑名单，不能办理借阅。"), ErrorCode::Forbidden);
    }
    reader.finish();

    QSqlQuery book(*db());
    book.prepare("SELECT available,archived FROM books WHERE id=? FOR UPDATE");
    book.addBindValue(bookId);
    if (!book.exec()) {
        setError(book.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!book.next()) {
        return OperationResult::failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
    }
    const int available = book.value(0).toInt();
    const bool archived = book.value(1).toBool();
    book.finish();
    if (archived) {
        return OperationResult::failure(QStringLiteral("该图书已下架，不能借阅。"), ErrorCode::Validation);
    }
    if (available <= 0) {
        return OperationResult::failure(QStringLiteral("该书暂无可借库存，可以先预约。"), ErrorCode::Conflict);
    }

    QSqlQuery readyReservation(*db());
    readyReservation.prepare("SELECT reader_id FROM reservations WHERE book_id=? AND state=1 "
                             "ORDER BY created_date,id LIMIT 1 FOR UPDATE");
    readyReservation.addBindValue(bookId);
    if (!readyReservation.exec()) {
        setError(readyReservation.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (readyReservation.next() && readyReservation.value(0).toInt() != readerId) {
        return OperationResult::failure(QStringLiteral("该图书已为预约读者保留，请按预约顺序办理。"), ErrorCode::Conflict);
    }
    readyReservation.finish();

    QSqlQuery activeLoan(*db());
    activeLoan.prepare("SELECT id FROM loans WHERE reader_id=? AND book_id=? "
                       "AND returned=0 LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (activeLoan.next()) {
        return OperationResult::failure(QStringLiteral("该读者已借阅此书，尚未归还。"), ErrorCode::Conflict);
    }
    activeLoan.finish();

    QSqlQuery updateBook(*db());
    updateBook.prepare("UPDATE books SET available=available-1 "
                       "WHERE id=? AND available>0 AND archived=0");
    updateBook.addBindValue(bookId);
    if (!updateBook.exec()) {
        setError(updateBook.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (updateBook.numRowsAffected() != 1) {
        return OperationResult::failure(QStringLiteral("图书库存刚刚发生变化，请刷新后重试。"), ErrorCode::Conflict);
    }

    const QDate dueDate = borrowDate.addDays(qBound(1, loanDays, 365));
    QSqlQuery insertLoan(*db());
    insertLoan.prepare("INSERT INTO loans(reader_id,book_id,borrow_date,due_date,"
                       "return_date,returned,renew_count) VALUES(?,?,?,?,NULL,0,0)");
    insertLoan.addBindValue(readerId);
    insertLoan.addBindValue(bookId);
    insertLoan.addBindValue(borrowDate);
    insertLoan.addBindValue(dueDate);
    if (!insertLoan.exec()) {
        setError(insertLoan.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    // 借阅记录落库后按「总量 - 未归还数」重算可借数，杜绝增量扣减累积误差。
    if (QString error; !syncBookAvailability(db(), bookId, &error)) {
        return OperationResult::failure(error, ErrorCode::Persistence);
    }

    QSqlQuery fulfillReservation(*db());
    fulfillReservation.prepare("UPDATE reservations SET state=2,ready_date=NULL "
                               "WHERE reader_id=? AND book_id=? AND state=1");
    fulfillReservation.addBindValue(readerId);
    fulfillReservation.addBindValue(bookId);
    if (!fulfillReservation.exec()) {
        setError(fulfillReservation.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }

    if (!incrementRevision(QStringLiteral("core"), errorMessage) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(db()->lastError().text());
        }
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    createdLoan = {readerId, bookId, borrowDate, dueDate, {}, false, 0};
    return OperationResult::success(
        QStringLiteral("借书成功，应还日期 %1。").arg(dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
}

OperationResult MySqlLoanRepository::returnBook(
    int readerId, int bookId, const QDate &returnDate, Loan &returnedLoan,
    int &promotedReservations)
{
    promotedReservations = 0;
    if (!connection.isOpen() || !db()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法办理归还。"), ErrorCode::Unavailable);
    }
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) {
        setError(db()->lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!lockCoreRevision(errorMessage)) {
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }

    QSqlQuery book(*db());
    book.prepare("SELECT total FROM books WHERE id=? FOR UPDATE");
    book.addBindValue(bookId);
    if (!book.exec()) {
        setError(book.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!book.next()) {
        return OperationResult::failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
    }
    book.finish();

    QSqlQuery activeLoan(*db());
    activeLoan.prepare("SELECT id,borrow_date,due_date,renew_count FROM loans "
                       "WHERE reader_id=? AND book_id=? AND returned=0 "
                       "ORDER BY id LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!activeLoan.next()) {
        return OperationResult::failure(QStringLiteral("没有找到该读者这本书的待归还记录。"), ErrorCode::NotFound);
    }
    const int loanId = activeLoan.value(0).toInt();
    returnedLoan = {readerId, bookId, activeLoan.value(1).toDate(),
                    activeLoan.value(2).toDate(), returnDate, true,
                    activeLoan.value(3).toInt()};
    activeLoan.finish();

    QSqlQuery updateLoan(*db());
    updateLoan.prepare("UPDATE loans SET returned=1,return_date=? "
                       "WHERE id=? AND returned=0");
    updateLoan.addBindValue(returnDate);
    updateLoan.addBindValue(loanId);
    if (!updateLoan.exec()) {
        setError(updateLoan.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (updateLoan.numRowsAffected() != 1) {
        return OperationResult::failure(QStringLiteral("借阅记录已被其他客户端处理，请刷新后重试。"), ErrorCode::Conflict);
    }

    // 归还后不再用 available+1 增量回调（旧库漂移时会被 LEAST(total,...) 截断而永远修不回来），
    // 改为按未归还借阅记录重算：一次归还即可把历史误差一并纠正。
    if (QString error; !syncBookAvailability(db(), bookId, &error)) {
        return OperationResult::failure(error, ErrorCode::Persistence);
    }

    QSqlQuery readyCountQuery(*db());
    readyCountQuery.prepare("SELECT COUNT(*) FROM reservations "
                            "WHERE book_id=? AND state=1");
    readyCountQuery.addBindValue(bookId);
    if (!readyCountQuery.exec() || !readyCountQuery.next()) {
        setError(readyCountQuery.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    const int readyCount = readyCountQuery.value(0).toInt();
    readyCountQuery.finish();

    QSqlQuery newAvailability(*db());
    newAvailability.prepare("SELECT available FROM books WHERE id=?");
    newAvailability.addBindValue(bookId);
    if (!newAvailability.exec() || !newAvailability.next()) {
        setError(newAvailability.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    int readySlots = qMax(0, newAvailability.value(0).toInt() - readyCount);
    newAvailability.finish();

    QSqlQuery waiting(*db());
    waiting.prepare("SELECT id FROM reservations WHERE book_id=? AND state=0 "
                    "ORDER BY created_date,id LIMIT ?");
    waiting.addBindValue(bookId);
    waiting.addBindValue(readySlots);
    if (!waiting.exec()) {
        setError(waiting.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    QList<int> promotedIds;
    while (waiting.next()) {
        promotedIds.append(waiting.value(0).toInt());
    }
    waiting.finish();
    QSqlQuery promote(*db());
    promote.prepare("UPDATE reservations SET state=1,ready_date=? "
                    "WHERE id=? AND state=0");
    for (const int reservationId : promotedIds) {
        promote.addBindValue(returnDate);
        promote.addBindValue(reservationId);
        if (!promote.exec()) {
            setError(promote.lastError().text());
            return OperationResult::failure(errorMessage, ErrorCode::Persistence);
        }
        if (promote.numRowsAffected() == 1) {
            ++promotedReservations;
        }
        promote.finish();
    }

    if (!incrementRevision(QStringLiteral("core"), errorMessage) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(db()->lastError().text());
        }
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    return OperationResult::success();
}

OperationResult MySqlLoanRepository::renew(
    int readerId, int bookId, const QDate &today, int loanDays, int maxRenewals,
    Loan &renewedLoan)
{
    if (!connection.isOpen() || !db()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法办理续借。"), ErrorCode::Unavailable);
    }
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) {
        setError(db()->lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!lockCoreRevision(errorMessage)) {
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }

    QSqlQuery activeLoan(*db());
    activeLoan.prepare("SELECT id,borrow_date,due_date,renew_count FROM loans "
                       "WHERE reader_id=? AND book_id=? AND returned=0 "
                       "ORDER BY id LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!activeLoan.next()) {
        return OperationResult::failure(QStringLiteral("没有找到该读者这本书的借阅记录。"), ErrorCode::NotFound);
    }
    const int loanId = activeLoan.value(0).toInt();
    renewedLoan = {readerId, bookId, activeLoan.value(1).toDate(),
                   activeLoan.value(2).toDate(), {}, false,
                   activeLoan.value(3).toInt()};
    activeLoan.finish();
    if (renewedLoan.dueDate < today) {
        return OperationResult::failure(QStringLiteral("该书已逾期，请先归还后再借。"), ErrorCode::Validation);
    }
    if (renewedLoan.renewCount >= qMax(0, maxRenewals)) {
        return OperationResult::failure(QStringLiteral("最多续借 %1 次，已达上限，请先归还。").arg(maxRenewals), ErrorCode::Conflict);
    }

    QSqlQuery reservation(*db());
    reservation.prepare("SELECT 1 FROM reservations WHERE book_id=? AND reader_id<>? "
                        "AND state IN (0,1) LIMIT 1 FOR UPDATE");
    reservation.addBindValue(bookId);
    reservation.addBindValue(readerId);
    if (!reservation.exec()) {
        setError(reservation.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (reservation.next()) {
        return OperationResult::failure(QStringLiteral("该书有其他读者预约，不能续借。"), ErrorCode::Conflict);
    }
    reservation.finish();

    renewedLoan.dueDate = renewedLoan.dueDate.addDays(qBound(1, loanDays, 365));
    ++renewedLoan.renewCount;
    QSqlQuery update(*db());
    update.prepare("UPDATE loans SET due_date=?,renew_count=? WHERE id=? AND returned=0");
    update.addBindValue(renewedLoan.dueDate);
    update.addBindValue(renewedLoan.renewCount);
    update.addBindValue(loanId);
    if (!update.exec()) {
        setError(update.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (update.numRowsAffected() != 1) {
        return OperationResult::failure(QStringLiteral("借阅记录已发生变化，请刷新后重试。"), ErrorCode::Conflict);
    }
    if (!incrementRevision(QStringLiteral("core"), errorMessage) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(db()->lastError().text());
        }
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    return OperationResult::success(
        QStringLiteral("续借成功，新的应还日期 %1（已续借 %2 次）。")
            .arg(renewedLoan.dueDate.toString(QStringLiteral("yyyy-MM-dd")))
            .arg(renewedLoan.renewCount));
}

OperationResult MySqlReservationRepository::list(int readerId, const PageRequest &page, PageResult<Reservation> &result) const
{
    if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    if (const auto ready = checkReady(); !ready.ok) return ready;
    result = {};
    result.request = page;
    QSqlQuery count(*db());
    count.prepare(QStringLiteral("SELECT COUNT(*) FROM reservations %1").arg(readerId > 0 ? "WHERE reader_id=?" : ""));
    if (readerId > 0) count.addBindValue(readerId);
    if (!count.exec() || !count.next()) return failure(count.lastError().text());
    result.totalItems = count.value(0).toInt();
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT id,reader_id,book_id,created_date,state,ready_date FROM reservations %1 ORDER BY id LIMIT ? OFFSET ?")
                      .arg(readerId > 0 ? "WHERE reader_id=?" : ""));
    if (readerId > 0) query.addBindValue(readerId);
    query.addBindValue(page.pageSize);
    query.addBindValue(page.offset());
    if (!query.exec()) return failure(query.lastError().text());
    while (query.next()) {
        Reservation r;
        r.id = query.value(0).toInt();
        r.readerId = query.value(1).toInt();
        r.bookId = query.value(2).toInt();
        r.createdDate = query.value(3).toDate();
        switch (query.value(4).toInt()) {
        case 1: r.state = ReservationState::Ready; break;
        case 2: r.state = ReservationState::Fulfilled; break;
        case 3: r.state = ReservationState::Cancelled; break;
        default: r.state = ReservationState::Waiting; break;
        }
        r.readyDate = query.value(5).toDate();
        result.items.append(r);
    }
    return OperationResult::success();
}

OperationResult MySqlReservationRepository::findById(int id, Reservation &reservation, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT id,reader_id,book_id,created_date,state,ready_date FROM reservations WHERE id=?"));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.next()) {
        reservation.id = query.value(0).toInt();
        reservation.readerId = query.value(1).toInt();
        reservation.bookId = query.value(2).toInt();
        reservation.createdDate = query.value(3).toDate();
        switch (query.value(4).toInt()) {
        case 1: reservation.state = ReservationState::Ready; break;
        case 2: reservation.state = ReservationState::Fulfilled; break;
        case 3: reservation.state = ReservationState::Cancelled; break;
        default: reservation.state = ReservationState::Waiting; break;
        }
        reservation.readyDate = query.value(5).toDate();
        found = true;
    }
    return OperationResult::success();
}

OperationResult MySqlReservationRepository::reserve(
    int readerId, int bookId, const QDate &createdDate, Reservation &createdReservation)
{
    if (!connection.isOpen() || !db()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法办理预约。"), ErrorCode::Unavailable);
    }
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) {
        setError(db()->lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!lockCoreRevision(errorMessage)) {
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }

    QSqlQuery reader(*db());
    // 用内连接锁定账号行，避免 users 行缺失时把黑名单状态误判为 NULL（可借阅）；
    // 同时避免 MySQL 8 对 LEFT JOIN ... FOR UPDATE 的 nullable 侧加锁限制。
    reader.prepare("SELECT u.enabled,u.blacklisted FROM readers r "
                   "JOIN users u ON u.id=r.id WHERE r.id=? FOR UPDATE");
    reader.addBindValue(readerId);
    if (!reader.exec()) {
        setError(reader.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!reader.next()) {
        return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    }
    if ((!reader.value(0).isNull() && !reader.value(0).toBool())
        || reader.value(1).toBool()) {
        return OperationResult::failure(QStringLiteral("该读者账号已停用或被列入黑名单，不能预约。"), ErrorCode::Forbidden);
    }
    reader.finish();

    QSqlQuery book(*db());
    book.prepare("SELECT available,archived FROM books WHERE id=? FOR UPDATE");
    book.addBindValue(bookId);
    if (!book.exec()) {
        setError(book.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!book.next()) {
        return OperationResult::failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
    }
    const int available = book.value(0).toInt();
    const bool archived = book.value(1).toBool();
    book.finish();
    if (archived) {
        return OperationResult::failure(QStringLiteral("该图书已下架，不能预约。"), ErrorCode::Validation);
    }
    if (available > 0) {
        return OperationResult::failure(QStringLiteral("该书当前有可借库存，直接借阅即可，无需预约。"), ErrorCode::Validation);
    }

    QSqlQuery activeLoan(*db());
    activeLoan.prepare("SELECT 1 FROM loans WHERE reader_id=? AND book_id=? "
                       "AND returned=0 LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (activeLoan.next()) {
        return OperationResult::failure(QStringLiteral("该读者正在借阅此书，不能预约。"), ErrorCode::Conflict);
    }
    activeLoan.finish();

    QSqlQuery existing(*db());
    existing.prepare("SELECT 1 FROM reservations WHERE reader_id=? AND book_id=? "
                     "AND state IN (0,1) LIMIT 1 FOR UPDATE");
    existing.addBindValue(readerId);
    existing.addBindValue(bookId);
    if (!existing.exec()) {
        setError(existing.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (existing.next()) {
        return OperationResult::failure(QStringLiteral("该读者已经预约过这本书了。"), ErrorCode::Conflict);
    }
    existing.finish();

    QSqlQuery nextId(*db());
    if (!nextId.exec("SELECT COALESCE(MAX(id),0)+1 FROM reservations") || !nextId.next()) {
        setError(nextId.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    const int reservationId = nextId.value(0).toInt();
    nextId.finish();
    QSqlQuery insert(*db());
    insert.prepare("INSERT INTO reservations(id,reader_id,book_id,created_date,state,ready_date) "
                   "VALUES(?,?,?,?,0,NULL)");
    insert.addBindValue(reservationId);
    insert.addBindValue(readerId);
    insert.addBindValue(bookId);
    insert.addBindValue(createdDate);
    if (!insert.exec()) {
        setError(insert.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!incrementRevision(QStringLiteral("core"), errorMessage) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(db()->lastError().text());
        }
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    createdReservation = {reservationId, readerId, bookId, createdDate,
                          ReservationState::Waiting, {}};
    return OperationResult::success();
}

OperationResult MySqlReservationRepository::cancel(
    int reservationId, const QDate &today, int &promotedReservations)
{
    promotedReservations = 0;
    if (!connection.isOpen() || !db()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法取消预约。"), ErrorCode::Unavailable);
    }
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) {
        setError(db()->lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!lockCoreRevision(errorMessage)) {
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }

    QSqlQuery target(*db());
    target.prepare("SELECT book_id,state FROM reservations WHERE id=? FOR UPDATE");
    target.addBindValue(reservationId);
    if (!target.exec()) {
        setError(target.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (!target.next()) {
        return OperationResult::failure(QStringLiteral("预约记录不存在。"), ErrorCode::NotFound);
    }
    const int bookId = target.value(0).toInt();
    const int state = target.value(1).toInt();
    target.finish();
    if (state != static_cast<int>(ReservationState::Waiting)
        && state != static_cast<int>(ReservationState::Ready)) {
        return OperationResult::failure(QStringLiteral("该预约已经结束，不能取消。"), ErrorCode::Conflict);
    }

    QSqlQuery updateReservation(*db());
    updateReservation.prepare("UPDATE reservations SET state=3,ready_date=NULL "
                              "WHERE id=? AND state IN (0,1)");
    updateReservation.addBindValue(reservationId);
    if (!updateReservation.exec()) {
        setError(updateReservation.lastError().text());
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    if (updateReservation.numRowsAffected() != 1) {
        return OperationResult::failure(QStringLiteral("预约状态已发生变化，请刷新后重试。"), ErrorCode::Conflict);
    }

    if (state == static_cast<int>(ReservationState::Ready)) {
        QSqlQuery availability(*db());
        availability.prepare("SELECT available FROM books WHERE id=? FOR UPDATE");
        availability.addBindValue(bookId);
        if (!availability.exec() || !availability.next()) {
            setError(availability.lastError().text());
            return OperationResult::failure(errorMessage, ErrorCode::Persistence);
        }
        const int availableCopies = availability.value(0).toInt();
        availability.finish();
        QSqlQuery readyCount(*db());
        readyCount.prepare("SELECT COUNT(*) FROM reservations WHERE book_id=? AND state=1");
        readyCount.addBindValue(bookId);
        if (!readyCount.exec() || !readyCount.next()) {
            setError(readyCount.lastError().text());
            return OperationResult::failure(errorMessage, ErrorCode::Persistence);
        }
        const int waitingSlots = qMax(0, availableCopies - readyCount.value(0).toInt());
        readyCount.finish();
        QSqlQuery waiting(*db());
        waiting.prepare("SELECT id FROM reservations WHERE book_id=? AND state=0 "
                        "ORDER BY created_date,id LIMIT ?");
        waiting.addBindValue(bookId);
        waiting.addBindValue(waitingSlots);
        if (!waiting.exec()) {
            setError(waiting.lastError().text());
            return OperationResult::failure(errorMessage, ErrorCode::Persistence);
        }
        QList<int> waitingIds;
        while (waiting.next()) {
            waitingIds.append(waiting.value(0).toInt());
        }
        waiting.finish();
        QSqlQuery promote(*db());
        promote.prepare("UPDATE reservations SET state=1,ready_date=? "
                        "WHERE id=? AND state=0");
        for (const int id : waitingIds) {
            promote.addBindValue(today);
            promote.addBindValue(id);
            if (!promote.exec()) {
                setError(promote.lastError().text());
                return OperationResult::failure(errorMessage, ErrorCode::Persistence);
            }
            if (promote.numRowsAffected() == 1) {
                ++promotedReservations;
            }
            promote.finish();
        }
    }

    if (!incrementRevision(QStringLiteral("core"), errorMessage) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(db()->lastError().text());
        }
        return OperationResult::failure(errorMessage, ErrorCode::Persistence);
    }
    return OperationResult::success(
        promotedReservations > 0
            ? QStringLiteral("已取消预约，并按顺序通知了下一位预约读者。")
            : QStringLiteral("已取消预约。"));
}

} // namespace Library::Infrastructure
