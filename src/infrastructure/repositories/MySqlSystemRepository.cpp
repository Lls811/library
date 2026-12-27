#include "infrastructure/repositories/MySqlSystemRepository.h"

#include "infrastructure/repositories/MySqlBookRepository.h"

#include "infrastructure/mysql/DatabaseTransaction.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace Library::Infrastructure {
namespace {
OperationResult persistenceError(const QSqlQuery &query)
{
    return OperationResult::failure(query.lastError().text(), ErrorCode::Persistence);
}
} // namespace

MySqlSettingsRepository::MySqlSettingsRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection) {}

OperationResult MySqlSettingsRepository::load(SystemInformation &information, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT library_name,opening_time,closing_time,loan_days,"
                                 "max_renewals,overdue_fine_cents_per_day FROM system_settings WHERE id=1"));
    if (!query.exec()) return failure(query.lastError().text());
    if (!query.next()) return OperationResult::success();
    information.libraryName = query.value(0).toString();
    information.openingTime = query.value(1).toString();
    information.closingTime = query.value(2).toString();
    information.loanDays = query.value(3).toInt();
    information.maxRenewals = query.value(4).toInt();
    information.overdueFineCentsPerDay = query.value(5).toInt();
    found = true;
    return OperationResult::success();
}

OperationResult MySqlSettingsRepository::save(const SystemInformation &information)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    query.prepare(QStringLiteral(
        "INSERT INTO system_settings(id,library_name,opening_time,closing_time,loan_days,max_renewals,"
        "overdue_fine_cents_per_day) VALUES(1,?,?,?,?,?,?) ON DUPLICATE KEY UPDATE "
        "library_name=VALUES(library_name),opening_time=VALUES(opening_time),"
        "closing_time=VALUES(closing_time),loan_days=VALUES(loan_days),"
        "max_renewals=VALUES(max_renewals),overdue_fine_cents_per_day=VALUES(overdue_fine_cents_per_day)"));
    query.addBindValue(information.libraryName);
    query.addBindValue(information.openingTime);
    query.addBindValue(information.closingTime);
    query.addBindValue(information.loanDays);
    query.addBindValue(information.maxRenewals);
    query.addBindValue(information.overdueFineCentsPerDay);
    if (!query.exec()) return failure(query.lastError().text());
    if (!incrementRevision(QStringLiteral("settings"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

MySqlNoticeRepository::MySqlNoticeRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection) {}

OperationResult MySqlNoticeRepository::list(const PageRequest &page,
                                            PageResult<NoticeRecord> &result) const
{
    if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery count(*db());
    if (!count.exec(QStringLiteral("SELECT COUNT(*) FROM notices")) || !count.next()) {
        return persistenceError(count);
    }
    result = {};
    result.request = page;
    result.totalItems = count.value(0).toInt();
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT id,title,content,published,created_at FROM notices "
                                 "ORDER BY created_at DESC,id DESC LIMIT ? OFFSET ?"));
    query.addBindValue(page.pageSize);
    query.addBindValue(page.offset());
    if (!query.exec()) return failure(query.lastError().text());
    while (query.next()) {
        NoticeRecord notice;
        notice.id = query.value(0).toInt();
        notice.title = query.value(1).toString();
        notice.content = query.value(2).toString();
        notice.published = query.value(3).toBool();
        notice.createdAt = query.value(4).toDateTime();
        result.items.append(notice);
    }
    return OperationResult::success();
}

OperationResult MySqlNoticeRepository::insert(NoticeRecord &notice)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    query.prepare(notice.id > 0
        ? QStringLiteral("INSERT INTO notices(id,title,content,published,created_at) VALUES(?,?,?,?,?)")
        : QStringLiteral("INSERT INTO notices(title,content,published,created_at) VALUES(?,?,?,?)"));
    if (notice.id > 0) query.addBindValue(notice.id);
    query.addBindValue(notice.title);
    query.addBindValue(notice.content);
    query.addBindValue(notice.published);
    query.addBindValue(notice.createdAt);
    if (!query.exec()) return failure(query.lastError().text());
    if (notice.id <= 0) notice.id = query.lastInsertId().toInt();
    if (!incrementRevision(QStringLiteral("notices"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlNoticeRepository::update(const NoticeRecord &notice)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("UPDATE notices SET title=?,content=? WHERE id=?"));
    query.addBindValue(notice.title);
    query.addBindValue(notice.content);
    query.addBindValue(notice.id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.numRowsAffected() == 0) {
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM notices WHERE id=?"));
        exists.addBindValue(notice.id);
        if (!exists.exec() || !exists.next()) return failure(QStringLiteral("公告不存在。"), ErrorCode::NotFound);
    }
    if (!incrementRevision(QStringLiteral("notices"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlNoticeRepository::remove(int id)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("DELETE FROM notices WHERE id=?"));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.numRowsAffected() == 0) return failure(QStringLiteral("公告不存在。"), ErrorCode::NotFound);
    if (!incrementRevision(QStringLiteral("notices"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlNoticeRepository::setPublished(int id, bool published)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("UPDATE notices SET published=? WHERE id=?"));
    query.addBindValue(published);
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.numRowsAffected() == 0) {
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM notices WHERE id=?"));
        exists.addBindValue(id);
        if (!exists.exec() || !exists.next()) return failure(QStringLiteral("公告不存在。"), ErrorCode::NotFound);
    }
    if (!incrementRevision(QStringLiteral("notices"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

MySqlAuditRepository::MySqlAuditRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection) {}

OperationResult MySqlAuditRepository::list(const PageRequest &page, PageResult<AuditRecord> &result) const
{
    if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery count(*db());
    if (!count.exec(QStringLiteral("SELECT COUNT(*) FROM audit_logs")) || !count.next()) {
        return persistenceError(count);
    }
    result = {};
    result.request = page;
    result.totalItems = qMin(count.value(0).toInt(), 500);
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT operator,action,detail,created_at FROM audit_logs "
                                 "ORDER BY id DESC LIMIT ? OFFSET ?"));
    query.addBindValue(page.pageSize);
    query.addBindValue(page.offset());
    if (!query.exec()) return failure(query.lastError().text());
    while (query.next()) {
        AuditRecord record;
        record.operatorName = query.value(0).toString();
        record.action = query.value(1).toString();
        record.detail = query.value(2).toString();
        record.time = query.value(3).toDateTime();
        result.items.append(record);
    }
    return OperationResult::success();
}

OperationResult MySqlAuditRepository::append(const AuditRecord &record, qint64 &id)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("INSERT INTO audit_logs(operator,action,detail,created_at) VALUES(?,?,?,?)"));
    query.addBindValue(record.operatorName);
    query.addBindValue(record.action);
    query.addBindValue(record.detail);
    query.addBindValue(record.time);
    if (!query.exec()) return failure(query.lastError().text());
    id = query.lastInsertId().toLongLong();
    QSqlQuery trim(*db());
    if (!trim.exec(QStringLiteral(
            "DELETE FROM audit_logs WHERE id NOT IN (SELECT id FROM "
            "(SELECT id FROM audit_logs ORDER BY id DESC LIMIT 500) AS recent_audit_logs)"))) {
        return persistenceError(trim);
    }
    if (!incrementRevision(QStringLiteral("audit"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlAuditRepository::clear()
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started()) return failure(db()->lastError().text());
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("DELETE FROM audit_logs"))) return persistenceError(query);
    if (!incrementRevision(QStringLiteral("audit"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

MySqlStatisticsRepository::MySqlStatisticsRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection) {}

OperationResult MySqlStatisticsRepository::loadBooks(QList<Book> &books) const
{
    return MySqlBookRepository(connection).listMetadata(books);
}

OperationResult MySqlStatisticsRepository::loadRecommendedCovers(QList<Book> &books) const
{
    MySqlBookRepository repo(connection);
    for (auto &book : books) {
        Book detail;
        bool found;
        const auto loaded = repo.findById(book.id, detail, found);
        if (!loaded.ok) return loaded;
        if (found) {
            book.coverData = detail.coverData;
            book.coverPath = detail.coverPath;
        }
    }
    return OperationResult::success();
}

OperationResult MySqlStatisticsRepository::loadLoans(QList<Loan> &loans) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT reader_id,book_id,borrow_date,due_date,return_date,"
                                   "returned,renew_count FROM loans ORDER BY id"))) {
        return failure(query.lastError().text());
    }
    loans.clear();
    while (query.next()) {
        loans.append({query.value(0).toInt(), query.value(1).toInt(), query.value(2).toDate(),
                      query.value(3).toDate(), query.value(4).toDate(), query.value(5).toBool(),
                      query.value(6).toInt()});
    }
    return OperationResult::success();
}

OperationResult MySqlStatisticsRepository::loadReaders(QList<Reader> &readers) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT id,name,type,phone FROM readers ORDER BY id"))) {
        return failure(query.lastError().text());
    }
    readers.clear();
    while (query.next()) {
        Reader reader;
        reader.id = query.value(0).toInt();
        reader.name = query.value(1).toString();
        reader.type = query.value(2).toString();
        reader.phone = query.value(3).toString();
        readers.append(reader);
    }
    return OperationResult::success();
}

OperationResult MySqlStatisticsRepository::loadWorkers(QList<Worker> &workers) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT w.user_id,u.enabled FROM workers w JOIN users u ON u.id=w.user_id"))) {
        return failure(query.lastError().text());
    }
    workers.clear();
    while (query.next()) {
        Worker worker;
        worker.id = query.value(0).toInt();
        worker.enabled = query.value(1).toBool();
        workers.append(worker);
    }
    return OperationResult::success();
}

} // namespace Library::Infrastructure
