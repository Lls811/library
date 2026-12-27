#include "infrastructure/repositories/MySqlBookRepository.h"

#include "infrastructure/mysql/DatabaseTransaction.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace Library::Infrastructure {
namespace {

constexpr auto kBookColumns =
    "id,title,author,category,total,available,publisher,isbn,published_at,page_count,"
    "description,cover_path,location,tags,archived,cover_data";
constexpr auto kMetadataColumns =
    "id,title,author,category,total,available,publisher,isbn,published_at,page_count,"
    "description,'',location,tags,archived,NULL";
constexpr auto kBookStateColumns =
    "title,author,category,total,available,publisher,isbn,published_at,page_count,"
    "description,cover_path,location,tags,archived,cover_data";

Book bookFromQuery(const QSqlQuery &query)
{
    Book book{query.value(0).toInt(), query.value(1).toString(), query.value(2).toString(),
              query.value(3).toString(), query.value(4).toInt(), query.value(5).toInt()};
    book.publisher = query.value(6).toString();
    book.isbn = query.value(7).toString();
    book.publishedAt = query.value(8).toDate();
    book.pageCount = query.value(9).toInt();
    book.description = query.value(10).toString();
    book.coverPath = query.value(11).toString();
    book.location = query.value(12).toString();
    book.tags = query.value(13).toString().split(QChar(0x1f), Qt::SkipEmptyParts);
    book.archived = query.value(14).toBool();
    book.coverData = query.value(15).toByteArray();
    return book;
}

bool sameBook(const QSqlQuery &query, const Book &expected)
{
    return query.value(0).toString() == expected.title
           && query.value(1).toString() == expected.author
           && query.value(2).toString() == expected.category
           && query.value(3).toInt() == expected.total
           && query.value(4).toInt() == expected.available
           && query.value(5).toString() == expected.publisher
           && query.value(6).toString() == expected.isbn
           && query.value(7).toDate() == expected.publishedAt
           && query.value(8).toInt() == expected.pageCount
           && query.value(9).toString() == expected.description
           && query.value(10).toString() == expected.coverPath
           && query.value(11).toString() == expected.location
           && query.value(12).toString() == expected.tags.join(QChar(0x1f))
           && query.value(13).toBool() == expected.archived
           && query.value(14).toByteArray() == expected.coverData;
}

} // namespace

MySqlBookRepository::MySqlBookRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection)
{
}

QueryResult<Book> MySqlBookRepository::catalog(const Application::BookQuery &filter,
                                                const PageRequest &page) const
{
    if (!page.isValid()) return QueryResult<Book>::failure("分页参数无效。", ErrorCode::Validation);
    if (auto ready = checkReady(); !ready.ok) return QueryResult<Book>::failure(ready);
    QString where = " WHERE 1=1";
    QStringList args;
    if (!filter.includeArchived) where += " AND archived=0";
    if (filter.onlyAvailable) where += " AND available>0";
    if (!filter.kindName.trimmed().isEmpty()) {
        where += " AND category=?";
        args << filter.kindName.trimmed();
    }
    if (!filter.keyword.trimmed().isEmpty()) {
        where += " AND LOCATE(?, CONCAT_WS(' ',id,title,author,category,publisher,isbn))>0";
        args << filter.keyword.trimmed();
    }

    QSqlQuery count(*db());
    count.prepare("SELECT COUNT(*) FROM books" + where);
    for (const auto &arg : args) count.addBindValue(arg);
    if (!count.exec() || !count.next()) return QueryResult<Book>::failure(failure(count.lastError().text()));
    const int total = count.value(0).toInt();
    QSqlQuery rows(*db());
    // Do not load BLOBs or expose original file names in a catalogue response.
    rows.prepare(QStringLiteral("SELECT %1 FROM books").arg(kMetadataColumns)
                 + where + " ORDER BY id LIMIT ? OFFSET ?");
    for (const auto &arg : args) rows.addBindValue(arg);
    rows.addBindValue(page.pageSize);
    rows.addBindValue(page.offset());
    if (!rows.exec()) return QueryResult<Book>::failure(failure(rows.lastError().text()));
    QList<Book> books;
    while (rows.next()) books << bookFromQuery(rows);
    return QueryResult<Book>::success(books, page, total);
}

OperationResult MySqlBookRepository::listMetadata(QList<Book> &books) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT %1 FROM books ORDER BY id").arg(kMetadataColumns)))
        return failure(query.lastError().text());
    books.clear();
    while (query.next()) books.append(bookFromQuery(query));
    return OperationResult::success();
}

OperationResult MySqlBookRepository::list(QList<Book> &books) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT %1 FROM books ORDER BY id").arg(kBookColumns))) {
        return failure(query.lastError().text());
    }
    books.clear();
    while (query.next()) {
        books.append(bookFromQuery(query));
    }
    return OperationResult::success();
}

OperationResult MySqlBookRepository::findById(int id, Book &book, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT %1 FROM books WHERE id=?").arg(kBookColumns));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.next()) {
        book = bookFromQuery(query);
        found = true;
    }
    return OperationResult::success();
}

OperationResult MySqlBookRepository::save(const Book &book, bool isNew, const Book *expected)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    if (!isNew && !expected) {
        return failure(QStringLiteral("更新图书时必须提供原始记录。"), ErrorCode::Validation);
    }
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    int available = book.total;
    if (!isNew) {
        QSqlQuery current(*db());
        current.prepare(QStringLiteral("SELECT %1 FROM books WHERE id=? FOR UPDATE")
                            .arg(QLatin1String(kBookStateColumns)));
        current.addBindValue(book.id);
        if (!current.exec()) return failure(current.lastError().text());
        if (!current.next()) {
            return failure(QStringLiteral("图书已被其他客户端删除，请刷新后重试。"),
                           ErrorCode::NotFound);
        }
        if (!sameBook(current, *expected)) {
            return failure(QStringLiteral("图书记录已被其他客户端修改，请刷新后重试。"),
                           ErrorCode::Conflict);
        }
        // 已借出册数必须从借阅记录统计；用 total-available 反推会把历史库存漂移固化进新记录。
        QSqlQuery activeLoans(*db());
        activeLoans.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM loans WHERE book_id=? AND returned=0"));
        activeLoans.addBindValue(book.id);
        if (!activeLoans.exec() || !activeLoans.next()) {
            return failure(activeLoans.lastError().text());
        }
        const int borrowed = activeLoans.value(0).toInt();
        activeLoans.finish();
        if (book.total < borrowed) {
            return failure(QStringLiteral("总量不能小于数据库中已借出的 %1 册。").arg(borrowed),
                           ErrorCode::Validation);
        }
        available = book.total - borrowed;
    }
    QSqlQuery query(*db());
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO books(id,title,author,category,total,available,publisher,"
                         "isbn,published_at,page_count,description,cover_path,location,tags,"
                         "archived,cover_data) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)")
        : QStringLiteral("UPDATE books SET title=?,author=?,category=?,total=?,available=?,"
                         "publisher=?,isbn=?,published_at=?,page_count=?,description=?,"
                         "cover_path=?,location=?,tags=?,cover_data=? WHERE id=?"));
    if (isNew) query.addBindValue(book.id);
    query.addBindValue(book.title);
    query.addBindValue(book.author);
    query.addBindValue(book.category);
    query.addBindValue(book.total);
    query.addBindValue(available);
    query.addBindValue(book.publisher);
    query.addBindValue(book.isbn);
    query.addBindValue(book.publishedAt.isValid() ? QVariant(book.publishedAt) : QVariant());
    query.addBindValue(book.pageCount);
    query.addBindValue(book.description);
    query.addBindValue(book.coverPath.isEmpty() ? QVariant() : QVariant(book.coverPath));
    query.addBindValue(book.location);
    query.addBindValue(book.tags.join(QChar(0x1f)));
    if (!isNew) {
        query.addBindValue(book.coverData.isEmpty() ? QVariant() : QVariant(book.coverData));
        query.addBindValue(book.id);
    } else {
        query.addBindValue(book.archived);
        query.addBindValue(book.coverData.isEmpty() ? QVariant() : QVariant(book.coverData));
    }
    if (!query.exec()) return failure(query.lastError().text());
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlBookRepository::remove(const Book &expected)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    QSqlQuery query(*db());
    query.prepare(QStringLiteral(
        "DELETE FROM books WHERE id=? "
        "AND NOT EXISTS (SELECT 1 FROM loans WHERE loans.book_id=books.id) "
        "AND NOT EXISTS (SELECT 1 FROM reservations WHERE reservations.book_id=books.id)"));
    query.addBindValue(expected.id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.numRowsAffected() != 1) {
        QSqlQuery current(*db());
        current.prepare(QStringLiteral("SELECT %1 FROM books WHERE id=? FOR UPDATE")
                            .arg(QLatin1String(kBookStateColumns)));
        current.addBindValue(expected.id);
        if (!current.exec()) return failure(current.lastError().text());
        if (!current.next()) return failure(QStringLiteral("图书不存在，无法删除。"), ErrorCode::NotFound);
        if (!sameBook(current, expected)) {
            return failure(QStringLiteral("图书记录已被其他客户端修改，请刷新后再删除。"),
                           ErrorCode::Conflict);
        }
        return failure(QStringLiteral("该图书存在借阅或预约历史，不能物理删除；请改为下架。"),
                       ErrorCode::Conflict);
    }
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlBookRepository::setArchived(int id, bool archived)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT title FROM books WHERE id=? FOR UPDATE"));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (!query.next()) return failure(QStringLiteral("图书不存在。"), ErrorCode::NotFound);
    const auto title = query.value(0).toString();
    query.finish();
    if (archived) {
        QSqlQuery activeLoans(*db());
        activeLoans.prepare(QStringLiteral("SELECT COUNT(*) FROM loans WHERE book_id=? AND returned=0"));
        activeLoans.addBindValue(id);
        if (!activeLoans.exec() || !activeLoans.next()) return failure(activeLoans.lastError().text());
        if (activeLoans.value(0).toInt() > 0) {
            return failure(QStringLiteral("图书《%1》仍有未归还借阅，归还后才能下架。").arg(title),
                           ErrorCode::Conflict);
        }
    }
    QSqlQuery update(*db());
    update.prepare(QStringLiteral("UPDATE books SET archived=? WHERE id=?"));
    update.addBindValue(archived);
    update.addBindValue(id);
    if (!update.exec()) return failure(update.lastError().text());
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

MySqlKindRepository::MySqlKindRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection)
{
}

OperationResult MySqlKindRepository::list(QList<Kind> &kinds) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    if (!query.exec(QStringLiteral("SELECT id,code,name,description,enabled FROM kinds ORDER BY id"))) {
        return failure(query.lastError().text());
    }
    kinds.clear();
    while (query.next()) {
        kinds.append({query.value(0).toInt(), query.value(1).toString(), query.value(2).toString(),
                      query.value(3).toString(), query.value(4).toBool()});
    }
    return OperationResult::success();
}

OperationResult MySqlKindRepository::findById(int id, Kind &kind, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT id,code,name,description,enabled FROM kinds WHERE id=?"));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.next()) {
        kind = {query.value(0).toInt(), query.value(1).toString(), query.value(2).toString(),
                query.value(3).toString(), query.value(4).toBool()};
        found = true;
    }
    return OperationResult::success();
}

OperationResult MySqlKindRepository::findByName(const QString &name, Kind &kind, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT id,code,name,description,enabled FROM kinds WHERE LOWER(name)=LOWER(?)"));
    query.addBindValue(name.trimmed());
    if (!query.exec()) return failure(query.lastError().text());
    if (query.next()) {
        kind = {query.value(0).toInt(), query.value(1).toString(), query.value(2).toString(),
                query.value(3).toString(), query.value(4).toBool()};
        found = true;
    }
    return OperationResult::success();
}

OperationResult MySqlKindRepository::save(const Kind &kind, const QString &oldName, const Kind *expected)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    // 新增/编辑由调用方是否提供原始记录决定，不能靠 oldName 是否为空推断：
    // oldName 只用于改名时同步 books.category，与"是不是新增"无关。
    const bool isNew = (expected == nullptr);
    if (isNew && !oldName.isEmpty()) {
        return failure(QStringLiteral("更新分类时必须提供原始记录。"), ErrorCode::Validation);
    }
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    int insertId = kind.id;
    if (isNew) {
        // 编号由应用层的 max(id)+1 预估，两个客户端同时新增时会撞主键。
        // 核心版本行锁已经把写事务串行化，这里在事务内复核并重新分配空闲编号。
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM kinds WHERE id=?"));
        exists.addBindValue(insertId);
        if (!exists.exec()) return failure(exists.lastError().text());
        if (exists.next()) {
            QSqlQuery nextId(*db());
            if (!nextId.exec(QStringLiteral("SELECT COALESCE(MAX(id),0)+1 FROM kinds"))
                || !nextId.next()) {
                return failure(nextId.lastError().text());
            }
            insertId = nextId.value(0).toInt();
            nextId.finish();
        }
        exists.finish();
        // 唯一约束冲突给出可读的中文原因，而不是 MySQL 原始错误串。
        QSqlQuery duplicate(*db());
        duplicate.prepare(QStringLiteral(
            "SELECT code,name FROM kinds WHERE LOWER(code)=LOWER(?) OR LOWER(name)=LOWER(?)"));
        duplicate.addBindValue(kind.code);
        duplicate.addBindValue(kind.name);
        if (!duplicate.exec()) return failure(duplicate.lastError().text());
        if (duplicate.next()) {
            const QString usedCode = duplicate.value(0).toString();
            return failure(usedCode.compare(kind.code, Qt::CaseInsensitive) == 0
                    ? QStringLiteral("分类编码“%1”已被使用。").arg(kind.code)
                    : QStringLiteral("分类名称“%1”已被使用。").arg(kind.name),
                ErrorCode::Conflict);
        }
        duplicate.finish();
    }
    if (!isNew) {
        QSqlQuery current(*db());
        current.prepare(QStringLiteral("SELECT code,name,description,enabled FROM kinds WHERE id=? FOR UPDATE"));
        current.addBindValue(kind.id);
        if (!current.exec()) return failure(current.lastError().text());
        if (!current.next()) return failure(QStringLiteral("分类已被其他客户端删除，请刷新后重试。"), ErrorCode::NotFound);
        const bool unchanged = current.value(0).toString() == expected->code
            && current.value(1).toString() == expected->name
            && current.value(2).toString() == expected->description
            && current.value(3).toBool() == expected->enabled && expected->name == oldName;
        if (!unchanged) return failure(QStringLiteral("分类记录已被其他客户端修改，请刷新后重试。"), ErrorCode::Conflict);
    }
    QSqlQuery query(*db());
    query.prepare(isNew ? QStringLiteral("INSERT INTO kinds(id,code,name,description,enabled) VALUES(?,?,?,?,?)")
                        : QStringLiteral("UPDATE kinds SET code=?,name=?,description=?,enabled=? WHERE id=?"));
    if (isNew) query.addBindValue(insertId);
    query.addBindValue(kind.code);
    query.addBindValue(kind.name);
    // kinds.description 是 NOT NULL；null QString 会被 Qt 绑定成 SQL NULL，统一转成空串。
    query.addBindValue(kind.description.isNull() ? QStringLiteral("") : kind.description);
    query.addBindValue(kind.enabled);
    if (!isNew) query.addBindValue(kind.id);
    if (!query.exec()) return failure(query.lastError().text());
    if (!isNew && query.numRowsAffected() == 0) {
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM kinds WHERE id=?"));
        exists.addBindValue(kind.id);
        if (!exists.exec()) return failure(exists.lastError().text());
        if (!exists.next()) return failure(QStringLiteral("分类已被其他客户端删除，请刷新后重试。"), ErrorCode::Conflict);
    }
    if (!oldName.isEmpty() && oldName.compare(kind.name, Qt::CaseInsensitive) != 0) {
        QSqlQuery renameBooks(*db());
        renameBooks.prepare(QStringLiteral("UPDATE books SET category=? WHERE category=?"));
        renameBooks.addBindValue(kind.name);
        renameBooks.addBindValue(oldName);
        if (!renameBooks.exec()) return failure(renameBooks.lastError().text());
    }
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlKindRepository::setEnabled(int id, bool enabled)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("UPDATE kinds SET enabled=? WHERE id=?"));
    query.addBindValue(enabled);
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.numRowsAffected() == 0) {
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM kinds WHERE id=?"));
        exists.addBindValue(id);
        if (!exists.exec() || !exists.next()) return failure(QStringLiteral("分类不存在。"), ErrorCode::NotFound);
    }
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlKindRepository::remove(const Kind &expected)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("DELETE FROM kinds WHERE id=? AND NOT EXISTS "
                                 "(SELECT 1 FROM books WHERE books.category=kinds.name)"));
    query.addBindValue(expected.id);
    if (!query.exec()) return failure(query.lastError().text());
    if (query.numRowsAffected() != 1) {
        QSqlQuery current(*db());
        current.prepare(QStringLiteral("SELECT code,name,description,enabled FROM kinds WHERE id=? FOR UPDATE"));
        current.addBindValue(expected.id);
        if (!current.exec()) return failure(current.lastError().text());
        if (!current.next()) return failure(QStringLiteral("分类不存在。"), ErrorCode::NotFound);
        const bool sameRecord = current.value(0).toString() == expected.code
            && current.value(1).toString() == expected.name
            && current.value(2).toString() == expected.description
            && current.value(3).toBool() == expected.enabled;
        if (!sameRecord) return failure(QStringLiteral("分类记录已被其他客户端修改，请刷新后再删除。"), ErrorCode::Conflict);
        return failure(QStringLiteral("该分类仍被图书使用，不能删除。"), ErrorCode::Conflict);
    }
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlKindRepository::bookCount(const QString &kindName, bool includeArchived, int &count) const
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM books WHERE LOWER(category)=LOWER(?) %1")
                      .arg(includeArchived ? QString() : QStringLiteral("AND archived=0")));
    query.addBindValue(kindName.trimmed());
    if (!query.exec() || !query.next()) return failure(query.lastError().text());
    count = query.value(0).toInt();
    return OperationResult::success();
}

} // namespace Library::Infrastructure
