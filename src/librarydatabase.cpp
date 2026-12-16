#include "include/database/librarydatabase.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSet>
#include <QTime>
#include <QUuid>
#include <QVariant>
#include <algorithm>

namespace {
constexpr auto kDatabaseName = "library_mvp";

class TransactionGuard
{
public:
    explicit TransactionGuard(QSqlDatabase &database)
        : database(database), active(database.transaction())
    {
    }

    ~TransactionGuard()
    {
        if (active) {
            database.rollback();
        }
    }

    bool started() const { return active; }

    bool commit()
    {
        if (!active || !database.commit()) {
            return false;
        }
        active = false;
        return true;
    }

private:
    QSqlDatabase &database;
    bool active = false;
};

// 预约状态在数据库里存 TINYINT，越界值按“排队中”处理，避免脏数据导致界面异常。
ReservationState reservationStateFromInt(int state)
{
    switch (state) {
    case 1:
        return ReservationState::Ready;
    case 2:
        return ReservationState::Fulfilled;
    case 3:
        return ReservationState::Cancelled;
    default:
        return ReservationState::Waiting;
    }
}
}

LibraryDatabase::LibraryDatabase() = default;

LibraryDatabase::~LibraryDatabase()
{
    // 先关闭连接，再删除句柄，最后通知 Qt 移除命名连接。
    if (database) {
        database->close();
        delete database;
        QSqlDatabase::removeDatabase(connectionName);
    }
}

void LibraryDatabase::setError(const QString &message)
{
    errorMessage = message;
}

bool LibraryDatabase::open()
{
    if (database && database->isOpen()) {
        return ready;
    }
    if (!QSqlDatabase::isDriverAvailable("QMYSQL")) {
        setError("Qt QMYSQL 驱动不可用，请检查 Qt MySQL SQL 插件。");
        return false;
    }

    const auto username = qEnvironmentVariable("LIBRARY_DB_USER");
    const auto password = qEnvironmentVariable("LIBRARY_DB_PASSWORD");
    if (username.isEmpty() || password.isEmpty()) {
        setError("请设置 LIBRARY_DB_USER 和 LIBRARY_DB_PASSWORD 环境变量。");
        return false;
    }

    const auto host = qEnvironmentVariable("LIBRARY_DB_HOST", "127.0.0.1");
    bool portIsValid = false;
    const int port = qEnvironmentVariable("LIBRARY_DB_PORT", "3306").toInt(&portIsValid);
    if (!portIsValid || port < 1 || port > 65535) {
        setError("LIBRARY_DB_PORT 必须是 1 到 65535 之间的端口号。");
        return false;
    }
    const auto databaseName = qEnvironmentVariable("LIBRARY_DB_NAME", kDatabaseName);
    connectionName = QStringLiteral("library_mvp_%1")
                         .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    database = new QSqlDatabase(QSqlDatabase::addDatabase("QMYSQL", connectionName));
    database->setHostName(host);
    database->setPort(port);
    database->setDatabaseName(databaseName);
    database->setUserName(username);
    database->setPassword(password);
    if (!database->open()) {
        setError(QString("无法连接 MySQL（%1:%2/%3）：%4")
                     .arg(host).arg(port).arg(databaseName, database->lastError().text()));
        return false;
    }

    ready = createSchema();
    return ready;
}

bool LibraryDatabase::execute(const QString &sql)
{
    QSqlQuery query(*database);
    if (query.exec(sql)) return true;
    setError(query.lastError().text());
    return false;
}

bool LibraryDatabase::createSchema()
{
    // Keep application startup compatible with databases created by the SQL bootstrap script.
    const QStringList statements = {
        "CREATE TABLE IF NOT EXISTS books ("
        "id INT PRIMARY KEY, title VARCHAR(200) NOT NULL, author VARCHAR(100), "
        "category VARCHAR(100), total INT NOT NULL, available INT NOT NULL, "
        "publisher VARCHAR(200), isbn VARCHAR(40), published_at DATE NULL, "
        "page_count INT NOT NULL DEFAULT 0, description TEXT, cover_path VARCHAR(1000), "
        "location VARCHAR(200), tags TEXT, archived TINYINT NOT NULL DEFAULT 0)",
        "CREATE TABLE IF NOT EXISTS kinds ("
        "id INT PRIMARY KEY, code VARCHAR(40) NOT NULL UNIQUE, "
        "name VARCHAR(100) NOT NULL UNIQUE, description VARCHAR(500) NOT NULL DEFAULT '', "
        "enabled TINYINT NOT NULL DEFAULT 1)",
        "CREATE TABLE IF NOT EXISTS readers ("
        "id INT PRIMARY KEY, name VARCHAR(100) NOT NULL, type VARCHAR(50), phone VARCHAR(40))",
        "CREATE TABLE IF NOT EXISTS loans ("
        "id INT AUTO_INCREMENT PRIMARY KEY, reader_id INT NOT NULL, book_id INT NOT NULL, "
        "borrow_date DATE NOT NULL, due_date DATE NOT NULL, return_date DATE NULL, "
        "returned TINYINT NOT NULL DEFAULT 0, renew_count INT NOT NULL DEFAULT 0, "
        "INDEX idx_loans_reader(reader_id), INDEX idx_loans_book(book_id), "
        "CONSTRAINT fk_loans_reader FOREIGN KEY(reader_id) REFERENCES readers(id), "
        "CONSTRAINT fk_loans_book FOREIGN KEY(book_id) REFERENCES books(id))",
        "CREATE TABLE IF NOT EXISTS reservations ("
        "id INT PRIMARY KEY, reader_id INT NOT NULL, book_id INT NOT NULL, "
        "created_date DATE NOT NULL, state TINYINT NOT NULL DEFAULT 0, ready_date DATE NULL, "
        "INDEX idx_reservations_book(book_id), INDEX idx_reservations_reader(reader_id), "
        "CONSTRAINT fk_reservations_reader FOREIGN KEY(reader_id) REFERENCES readers(id), "
        "CONSTRAINT fk_reservations_book FOREIGN KEY(book_id) REFERENCES books(id))",
        "CREATE TABLE IF NOT EXISTS users ("
        "id INT PRIMARY KEY, username VARCHAR(100) NOT NULL UNIQUE, "
        "password_salt VARBINARY(32) NOT NULL, password_hash VARBINARY(32) NOT NULL, "
        "enabled TINYINT NOT NULL DEFAULT 1, blacklisted TINYINT NOT NULL DEFAULT 0, "
        "last_login DATETIME NULL)",
        "CREATE TABLE IF NOT EXISTS users_profile ("
        "id INT PRIMARY KEY, name VARCHAR(100) NOT NULL, phone VARCHAR(40), "
        "FOREIGN KEY(id) REFERENCES users(id))",
        "CREATE TABLE IF NOT EXISTS workers ("
        "user_id INT PRIMARY KEY, employee_no VARCHAR(40) NOT NULL UNIQUE, "
        "FOREIGN KEY(user_id) REFERENCES users(id))",
        "CREATE TABLE IF NOT EXISTS roles ("
        "role_code VARCHAR(40) PRIMARY KEY, role_name VARCHAR(80) NOT NULL)",
        "CREATE TABLE IF NOT EXISTS permissions ("
        "permission_code VARCHAR(60) PRIMARY KEY, permission_name VARCHAR(100) NOT NULL)",
        "CREATE TABLE IF NOT EXISTS user_roles ("
        "user_id INT NOT NULL, role_code VARCHAR(40) NOT NULL, "
        "PRIMARY KEY(user_id, role_code), "
        "FOREIGN KEY(user_id) REFERENCES users(id), "
        "FOREIGN KEY(role_code) REFERENCES roles(role_code))",
        "CREATE TABLE IF NOT EXISTS role_permissions ("
        "role_code VARCHAR(40) NOT NULL, permission_code VARCHAR(60) NOT NULL, "
        "PRIMARY KEY(role_code, permission_code), "
        "FOREIGN KEY(role_code) REFERENCES roles(role_code), "
        "FOREIGN KEY(permission_code) REFERENCES permissions(permission_code))",
        "CREATE TABLE IF NOT EXISTS system_settings ("
        "id INT PRIMARY KEY, library_name VARCHAR(200) NOT NULL, "
        "opening_time VARCHAR(5) NOT NULL, closing_time VARCHAR(5) NOT NULL, "
        "loan_days INT NOT NULL DEFAULT 30, max_renewals INT NOT NULL DEFAULT 1, "
        "overdue_fine_cents_per_day INT NOT NULL DEFAULT 0, "
        "updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP)",
        "CREATE TABLE IF NOT EXISTS notices ("
        "id INT AUTO_INCREMENT PRIMARY KEY, title VARCHAR(200) NOT NULL, content TEXT, "
        "published TINYINT NOT NULL DEFAULT 1, "
        "created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP)",
        "CREATE TABLE IF NOT EXISTS audit_logs ("
        "id BIGINT AUTO_INCREMENT PRIMARY KEY, operator VARCHAR(100), "
        "action VARCHAR(100) NOT NULL, detail VARCHAR(500), "
        "created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP, "
        "INDEX idx_audit_created(created_at))",
        "CREATE TABLE IF NOT EXISTS data_revisions ("
        "domain VARCHAR(32) PRIMARY KEY, revision BIGINT NOT NULL DEFAULT 0)"
    };

    for (const auto &statement : statements) {
        if (!execute(statement)) return false;
    }
    if (!execute("INSERT IGNORE INTO data_revisions(domain,revision) VALUES "
                 "('core',0),('settings',0),('notices',0),('audit',0)")) {
        return false;
    }

    const QList<QPair<QString, QStringList>> foreignKeys = {
        {QStringLiteral("loans"),
         {QStringLiteral("fk_loans_reader"), QStringLiteral("reader_id"),
          QStringLiteral("readers")}},
        {QStringLiteral("loans"),
         {QStringLiteral("fk_loans_book"), QStringLiteral("book_id"),
          QStringLiteral("books")}},
        {QStringLiteral("reservations"),
         {QStringLiteral("fk_reservations_reader"), QStringLiteral("reader_id"),
          QStringLiteral("readers")}},
        {QStringLiteral("reservations"),
         {QStringLiteral("fk_reservations_book"), QStringLiteral("book_id"),
          QStringLiteral("books")}}
    };
    for (const auto &foreignKey : foreignKeys) {
        const auto &table = foreignKey.first;
        const auto &details = foreignKey.second;
        QSqlQuery check(*database);
        check.prepare("SELECT COUNT(*) FROM information_schema.REFERENTIAL_CONSTRAINTS "
                      "WHERE CONSTRAINT_SCHEMA = DATABASE() AND TABLE_NAME = ? "
                      "AND CONSTRAINT_NAME = ?");
        check.addBindValue(table);
        check.addBindValue(details.at(0));
        if (!check.exec() || !check.next()) {
            setError(check.lastError().text());
            return false;
        }
        if (check.value(0).toInt() != 0) {
            continue;
        }

        const auto constraint = details.at(0);
        const auto column = details.at(1);
        const auto referencedTable = details.at(2);
        if (!execute(QStringLiteral("ALTER TABLE `%1` ADD CONSTRAINT `%2` "
                                    "FOREIGN KEY (`%3`) REFERENCES `%4` (`id`)")
                         .arg(table, constraint, column, referencedTable))) {
            return false;
        }
    }

    const QList<QPair<QString, QString>> bookColumns = {
        {"publisher", "VARCHAR(200) NULL"},
        {"isbn", "VARCHAR(40) NULL"},
        {"published_at", "DATE NULL"},
        {"page_count", "INT NOT NULL DEFAULT 0"},
        {"description", "TEXT NULL"},
        {"cover_path", "VARCHAR(1000) NULL"},
        {"location", "VARCHAR(200) NULL"},
        {"tags", "TEXT NULL"},
        {"archived", "TINYINT NOT NULL DEFAULT 0"}
    };
    for (const auto &column : bookColumns) {
        QSqlQuery check(*database);
        check.prepare("SHOW COLUMNS FROM books LIKE ?");
        check.addBindValue(column.first);
        if (!check.exec()) {
            setError(check.lastError().text());
            return false;
        }
        if (!check.next()
            && !execute(QString("ALTER TABLE books ADD COLUMN %1 %2")
                            .arg(column.first, column.second))) {
            return false;
        }
    }

    // 旧库的 loans 表没有续借次数字段，启动时补齐；新库由建表语句直接带上。
    {
        QSqlQuery checkRenewCount(*database);
        checkRenewCount.prepare("SHOW COLUMNS FROM loans LIKE ?");
        checkRenewCount.addBindValue(QStringLiteral("renew_count"));
        if (!checkRenewCount.exec()) {
            setError(checkRenewCount.lastError().text());
            return false;
        }
        if (!checkRenewCount.next()
            && !execute(QStringLiteral("ALTER TABLE loans ADD COLUMN renew_count "
                                       "INT NOT NULL DEFAULT 0"))) {
            return false;
        }
    }

    QSqlQuery categories(*database);
    if (!categories.exec("SELECT DISTINCT TRIM(category) FROM books "
                         "WHERE category IS NOT NULL AND TRIM(category) <> ''")) {
        setError(categories.lastError().text());
        return false;
    }
    QSqlQuery nextKindQuery(*database);
    if (!nextKindQuery.exec("SELECT COALESCE(MAX(id), 0) + 1 FROM kinds")
        || !nextKindQuery.next()) {
        setError(nextKindQuery.lastError().text());
        return false;
    }
    int nextKindId = nextKindQuery.value(0).toInt();
    QSqlQuery findKind(*database);
    findKind.prepare("SELECT id FROM kinds WHERE name = ?");
    QSqlQuery addKind(*database);
    addKind.prepare("INSERT INTO kinds(id, code, name, description, enabled) "
                    "VALUES(?, ?, ?, '', 1)");
    while (categories.next()) {
        const QString name = categories.value(0).toString();
        findKind.addBindValue(name);
        if (!findKind.exec()) {
            setError(findKind.lastError().text());
            return false;
        }
        const bool exists = findKind.next();
        findKind.finish();
        if (exists) {
            continue;
        }
        addKind.addBindValue(nextKindId);
        addKind.addBindValue(QStringLiteral("LEGACY-%1").arg(nextKindId));
        addKind.addBindValue(name);
        if (!addKind.exec()) {
            setError(addKind.lastError().text());
            return false;
        }
        addKind.finish();
        ++nextKindId;
    }

    const QStringList roleStatements = {
        "INSERT IGNORE INTO roles(role_code,role_name) VALUES"
        "('reader','读者'),('librarian','馆员'),('administrator','管理员'),('statistician','统计员')",
        "INSERT IGNORE INTO permissions(permission_code,permission_name) VALUES"
        "('borrow','借阅图书'),('manage_books','管理图书'),('manage_readers','管理读者'),"
        "('manage_workers','管理馆员'),('view_statistics','查看统计')",
        "INSERT IGNORE INTO role_permissions(role_code,permission_code) VALUES"
        "('reader','borrow'),('librarian','borrow'),('librarian','manage_books'),"
        "('librarian','manage_readers'),('administrator','borrow'),"
        "('administrator','manage_books'),('administrator','manage_readers'),"
        "('administrator','manage_workers'),('administrator','view_statistics'),"
        "('statistician','view_statistics')"
    };
    for (const auto &statement : roleStatements) {
        if (!execute(statement)) return false;
    }
    return true;
}

bool LibraryDatabase::load(QList<Book> &books, QList<Reader> &readers,
                           QList<Loan> &loans, QList<Reservation> &reservations,
                           QList<Library::Kind> &kinds,
                           int &nextBookId, int &nextReaderId)
{
    if (!ready || !database) return false;

    TransactionGuard snapshot(*database);
    if (!snapshot.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery revisionQuery(*database);
    revisionQuery.prepare("SELECT revision FROM data_revisions WHERE domain='core'");
    if (!revisionQuery.exec() || !revisionQuery.next()) {
        setError(revisionQuery.lastError().text().isEmpty()
                     ? QStringLiteral("核心数据版本记录不存在。")
                     : revisionQuery.lastError().text());
        return false;
    }
    const qint64 loadedRevision = revisionQuery.value(0).toLongLong();

    QSqlQuery query(*database);
    if (!query.exec("SELECT id,title,author,category,total,available,publisher,isbn,"
                    "published_at,page_count,description,cover_path,location,tags,archived "
                    "FROM books ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }
    QSqlQuery kindQuery(*database);
    if (!kindQuery.exec("SELECT id,code,name,description,enabled FROM kinds ORDER BY id")) {
        setError(kindQuery.lastError().text());
        return false;
    }

    // Only clear in-memory data after the first query succeeds.
    books.clear();
    kinds.clear();
    readers.clear();
    loans.clear();
    reservations.clear();
    nextBookId = 1000;
    nextReaderId = 1;

    // 读取图书的同时计算下一个可用编号，避免新增数据与已有主键冲突。
    while (query.next()) {
        Book book{query.value(0).toInt(), query.value(1).toString(),
                  query.value(2).toString(), query.value(3).toString(),
                  query.value(4).toInt(), query.value(5).toInt()};
        book.publisher = query.value(6).toString();
        book.isbn = query.value(7).toString();
        book.publishedAt = query.value(8).toDate();
        book.pageCount = query.value(9).toInt();
        book.description = query.value(10).toString();
        book.coverPath = query.value(11).toString();
        book.location = query.value(12).toString();
        book.tags = query.value(13).toString().split(QChar(0x1f), Qt::SkipEmptyParts);
        book.archived = query.value(14).toBool();
        books.append(book);
        nextBookId = qMax(nextBookId, query.value(0).toInt() + 1);
    }

    while (kindQuery.next()) {
        kinds.append({kindQuery.value(0).toInt(), kindQuery.value(1).toString(),
                      kindQuery.value(2).toString(), kindQuery.value(3).toString(),
                      kindQuery.value(4).toBool()});
    }

    if (!query.exec("SELECT id,name,type,phone FROM readers ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }
    while (query.next()) {
        readers.append({query.value(0).toInt(), query.value(1).toString(),
                        query.value(2).toString(), query.value(3).toString()});
        nextReaderId = qMax(nextReaderId, query.value(0).toInt() + 1);
    }

    if (!query.exec("SELECT reader_id,book_id,borrow_date,due_date,return_date,returned,"
                    "renew_count FROM loans ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }
    // 归还日期允许为空，QVariant 转换为空日期后由 returned 字段决定状态。
    while (query.next()) {
        loans.append({query.value(0).toInt(), query.value(1).toInt(),
                      query.value(2).toDate(), query.value(3).toDate(),
                      query.value(4).toDate(), query.value(5).toBool(),
                      query.value(6).toInt()});
    }

    if (!query.exec("SELECT id,reader_id,book_id,created_date,state,ready_date "
                    "FROM reservations ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }
    while (query.next()) {
        Reservation reservation;
        reservation.id = query.value(0).toInt();
        reservation.readerId = query.value(1).toInt();
        reservation.bookId = query.value(2).toInt();
        reservation.createdDate = query.value(3).toDate();
        reservation.state = reservationStateFromInt(query.value(4).toInt());
        reservation.readyDate = query.value(5).toDate();
        reservations.append(reservation);
    }
    query.finish();
    kindQuery.finish();
    revisionQuery.finish();
    if (!snapshot.commit()) {
        setError(database->lastError().text());
        return false;
    }
    coreRevisionValue = loadedRevision;
    return true;
}

bool LibraryDatabase::loadDataRevisions(DataRevisions &revisions)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法读取数据版本。"));
        return false;
    }
    QSqlQuery query(*database);
    if (!query.exec("SELECT domain,revision FROM data_revisions")) {
        setError(query.lastError().text());
        return false;
    }
    DataRevisions loaded;
    QSet<QString> found;
    while (query.next()) {
        const auto domain = query.value(0).toString();
        const auto revision = query.value(1).toLongLong();
        found.insert(domain);
        if (domain == QStringLiteral("core")) loaded.core = revision;
        else if (domain == QStringLiteral("settings")) loaded.settings = revision;
        else if (domain == QStringLiteral("notices")) loaded.notices = revision;
        else if (domain == QStringLiteral("audit")) loaded.audit = revision;
    }
    if (!found.contains(QStringLiteral("core"))
        || !found.contains(QStringLiteral("settings"))
        || !found.contains(QStringLiteral("notices"))
        || !found.contains(QStringLiteral("audit"))) {
        setError(QStringLiteral("数据版本表缺少必要的业务域记录。"));
        return false;
    }
    revisions = loaded;
    return true;
}

bool LibraryDatabase::checkCoreRevision()
{
    QSqlQuery query(*database);
    if (!query.exec("SELECT revision FROM data_revisions "
                    "WHERE domain='core' FOR UPDATE")
        || !query.next()) {
        setError(query.lastError().text().isEmpty()
                     ? QStringLiteral("无法锁定核心数据版本记录。")
                     : query.lastError().text());
        return false;
    }
    const qint64 storedRevision = query.value(0).toLongLong();
    if (storedRevision != coreRevisionValue) {
        revisionConflict = true;
        setError(QStringLiteral("数据已被其他客户端修改，请刷新后重试。"));
        return false;
    }
    return true;
}

bool LibraryDatabase::incrementRevision(const QString &domain)
{
    QSqlQuery query(*database);
    query.prepare("UPDATE data_revisions SET revision=revision+1 WHERE domain=?");
    query.addBindValue(domain);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() != 1) {
        setError(QStringLiteral("数据版本记录不存在：%1").arg(domain));
        return false;
    }
    return true;
}

bool LibraryDatabase::save(const QList<Book> &books, const QList<Reader> &readers,
                           const QList<Loan> &loans,
                           const QList<Reservation> &reservations,
                           const QList<Library::Kind> &kinds)
{
    revisionConflict = false;
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法保存业务数据。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    if (!checkCoreRevision()
        || !saveBusinessData(books, readers, loans, reservations, kinds)
        || !incrementRevision(QStringLiteral("core"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    ++coreRevisionValue;
    return true;
}

bool LibraryDatabase::saveAll(const QList<Book> &books, const QList<Reader> &readers,
                              const QList<Loan> &loans,
                              const QList<Reservation> &reservations,
                              const QList<Library::Kind> &kinds,
                              const QList<Library::Worker> &workers)
{
    revisionConflict = false;
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法保存业务数据和用户账号。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    if (!checkCoreRevision()
        || !saveBusinessData(books, readers, loans, reservations, kinds)
        || !saveUserAccountsData(readers, workers)) {
        return false;
    }
    if (!incrementRevision(QStringLiteral("core"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    ++coreRevisionValue;
    return true;
}

bool LibraryDatabase::saveBusinessData(const QList<Book> &books,
                                       const QList<Reader> &readers,
                                       const QList<Loan> &loans,
                                       const QList<Reservation> &reservations,
                                       const QList<Library::Kind> &kinds)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法保存业务数据。"));
        return false;
    }

    // 保存采用幂等写入：重复保存不会重复创建图书和读者记录。
    QSqlQuery query(*database);
    // 图书和读者使用主键 upsert：存在则更新，不存在则插入。
    query.prepare("INSERT INTO books(id,title,author,category,total,available,publisher,isbn,"
                  "published_at,page_count,description,cover_path,location,tags,archived) "
                  "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?) ON DUPLICATE KEY UPDATE "
                  "title=VALUES(title),author=VALUES(author),category=VALUES(category),"
                  "total=VALUES(total),available=VALUES(available),publisher=VALUES(publisher),"
                  "isbn=VALUES(isbn),published_at=VALUES(published_at),page_count=VALUES(page_count),"
                  "description=VALUES(description),cover_path=VALUES(cover_path),"
                  "location=VALUES(location),tags=VALUES(tags),archived=VALUES(archived)");
    QSet<int> retainedBookIds;
    for (const auto &book : books) {
        retainedBookIds.insert(book.id);
        query.addBindValue(book.id); query.addBindValue(book.title);
        query.addBindValue(book.author); query.addBindValue(book.category);
        query.addBindValue(book.total); query.addBindValue(book.available);
        query.addBindValue(book.publisher);
        query.addBindValue(book.isbn);
        query.addBindValue(book.publishedAt.isValid() ? QVariant(book.publishedAt) : QVariant());
        query.addBindValue(book.pageCount);
        query.addBindValue(book.description);
        query.addBindValue(book.coverPath);
        query.addBindValue(book.location);
        query.addBindValue(book.tags.join(QChar(0x1f)));
        query.addBindValue(book.archived);
        if (!query.exec()) {
            setError(query.lastError().text());
            return false;
        }
        query.finish();

    }

    QSqlQuery storedBooks(*database);
    if (!storedBooks.exec("SELECT id FROM books")) {
        setError(storedBooks.lastError().text());
        return false;
    }
    QSqlQuery deleteBook(*database);
    deleteBook.prepare("DELETE FROM books WHERE id = ? "
                       "AND NOT EXISTS (SELECT 1 FROM loans WHERE loans.book_id = books.id)");
    while (storedBooks.next()) {
        const int id = storedBooks.value(0).toInt();
        if (retainedBookIds.contains(id)) {
            continue;
        }
        deleteBook.addBindValue(id);
        if (!deleteBook.exec()) {
            setError(deleteBook.lastError().text());
            return false;
        }
        if (deleteBook.numRowsAffected() == 0) {
            setError(QStringLiteral("图书 %1 存在借阅历史，不能物理删除；请改为下架。").arg(id));
            return false;
        }
        deleteBook.finish();
    }

    QSqlQuery saveKind(*database);
    saveKind.prepare("INSERT INTO kinds(id,code,name,description,enabled) VALUES(?,?,?,?,?) "
                     "ON DUPLICATE KEY UPDATE code=VALUES(code),name=VALUES(name),"
                     "description=VALUES(description),enabled=VALUES(enabled)");
    QSet<int> retainedKindIds;
    for (const auto &kind : kinds) {
        retainedKindIds.insert(kind.id);
        saveKind.addBindValue(kind.id);
        saveKind.addBindValue(kind.code);
        saveKind.addBindValue(kind.name);
        saveKind.addBindValue(kind.description);
        saveKind.addBindValue(kind.enabled);
        if (!saveKind.exec()) {
            setError(saveKind.lastError().text());
            return false;
        }
        saveKind.finish();
    }

    QSqlQuery storedKinds(*database);
    if (!storedKinds.exec("SELECT id FROM kinds")) {
        setError(storedKinds.lastError().text());
        return false;
    }
    QSqlQuery deleteKind(*database);
    deleteKind.prepare("DELETE FROM kinds WHERE id = ?");
    while (storedKinds.next()) {
        const int id = storedKinds.value(0).toInt();
        if (retainedKindIds.contains(id)) {
            continue;
        }
        deleteKind.addBindValue(id);
        if (!deleteKind.exec()) {
            setError(deleteKind.lastError().text());
            return false;
        }
        deleteKind.finish();
    }

    query.prepare("INSERT INTO readers(id,name,type,phone) VALUES(?,?,?,?) "
                  "ON DUPLICATE KEY UPDATE name=VALUES(name),type=VALUES(type),phone=VALUES(phone)");
    for (const auto &reader : readers) {
        query.addBindValue(reader.id); query.addBindValue(reader.name);
        query.addBindValue(reader.type); query.addBindValue(reader.phone);
        if (!query.exec()) {
            setError(query.lastError().text());
            return false;
        }
        query.finish();
    }

    // 借阅记录没有依赖自增 id 的领域模型，因此用读者、图书和借书日期定位记录。
    for (const auto &loan : loans) {
        QSqlQuery find(*database);
        find.prepare("SELECT id FROM loans WHERE reader_id=? AND book_id=? AND borrow_date=?");
        find.addBindValue(loan.readerId); find.addBindValue(loan.bookId); find.addBindValue(loan.borrowDate);
        if (!find.exec()) {
            setError(find.lastError().text());
            return false;
        }

        if (find.next()) {
            QSqlQuery update(*database);
            update.prepare("UPDATE loans SET due_date=?,return_date=?,returned=?,renew_count=? "
                           "WHERE id=?");
            update.addBindValue(loan.dueDate);
            update.addBindValue(loan.returned ? QVariant(loan.returnDate) : QVariant());
            update.addBindValue(loan.returned);
            update.addBindValue(loan.renewCount);
            update.addBindValue(find.value(0));
            if (!update.exec()) { setError(update.lastError().text()); return false; }
        } else {
            QSqlQuery insert(*database);
            insert.prepare("INSERT INTO loans(reader_id,book_id,borrow_date,due_date,"
                           "return_date,returned,renew_count) VALUES(?,?,?,?,?,?,?)");
            insert.addBindValue(loan.readerId); insert.addBindValue(loan.bookId);
            insert.addBindValue(loan.borrowDate); insert.addBindValue(loan.dueDate);
            insert.addBindValue(loan.returned ? QVariant(loan.returnDate) : QVariant());
            insert.addBindValue(loan.returned);
            insert.addBindValue(loan.renewCount);
            if (!insert.exec()) { setError(insert.lastError().text()); return false; }
        }
    }

    // 预约记录有稳定主键，直接按 id upsert；状态变化（排队中/待取书/已取消）靠这里落库。
    QSqlQuery saveReservation(*database);
    saveReservation.prepare(
        "INSERT INTO reservations(id,reader_id,book_id,created_date,state,ready_date) "
        "VALUES(?,?,?,?,?,?) ON DUPLICATE KEY UPDATE reader_id=VALUES(reader_id),"
        "book_id=VALUES(book_id),created_date=VALUES(created_date),"
        "state=VALUES(state),ready_date=VALUES(ready_date)");
    QSet<int> retainedReservationIds;
    for (const auto &reservation : reservations) {
        retainedReservationIds.insert(reservation.id);
        saveReservation.addBindValue(reservation.id);
        saveReservation.addBindValue(reservation.readerId);
        saveReservation.addBindValue(reservation.bookId);
        saveReservation.addBindValue(reservation.createdDate);
        saveReservation.addBindValue(static_cast<int>(reservation.state));
        saveReservation.addBindValue(reservation.readyDate.isValid()
                                         ? QVariant(reservation.readyDate)
                                         : QVariant());
        if (!saveReservation.exec()) {
            setError(saveReservation.lastError().text());
            return false;
        }
        saveReservation.finish();
    }

    // 内存里已经移除的预约才物理删除；取消的预约保留，方便查历史。
    QSqlQuery storedReservations(*database);
    if (!storedReservations.exec("SELECT id FROM reservations")) {
        setError(storedReservations.lastError().text());
        return false;
    }
    QSqlQuery deleteReservation(*database);
    deleteReservation.prepare("DELETE FROM reservations WHERE id = ?");
    while (storedReservations.next()) {
        const int id = storedReservations.value(0).toInt();
        if (retainedReservationIds.contains(id)) {
            continue;
        }
        deleteReservation.addBindValue(id);
        if (!deleteReservation.exec()) {
            setError(deleteReservation.lastError().text());
            return false;
        }
        deleteReservation.finish();
    }
    return true;
}

bool LibraryDatabase::loadUserAccounts(QList<Reader> &readers,
                                       QList<Library::Worker> &workers,
                                       int &nextWorkerId)
{
    if (!ready) return false;

    QSqlQuery query(*database);
    if (!query.exec("SELECT id,username,password_salt,password_hash,enabled,blacklisted,last_login "
                    "FROM users ORDER BY id")) {
        setError(query.lastError().text());
        return false;
    }
    while (query.next()) {
        const int id = query.value(0).toInt();
        auto reader = std::find_if(readers.begin(), readers.end(),
                                   [id](const Reader &item) { return item.id == id; });
        if (reader == readers.end()) continue;
        reader->username = query.value(1).toString();
        reader->passwordSalt = query.value(2).toByteArray();
        reader->passwordHash = query.value(3).toByteArray();
        reader->enabled = query.value(4).toBool();
        reader->blacklisted = query.value(5).toBool();
        reader->lastLogin = query.value(6).toDateTime();
    }

    if (!query.exec(
            "SELECT u.id,w.employee_no,u.username,u.password_salt,u.password_hash,"
            "u.enabled,u.last_login,ur.role_code,p.name,p.phone "
            "FROM workers w JOIN users u ON u.id=w.user_id "
            "JOIN users_profile p ON p.id=u.id "
            "LEFT JOIN user_roles ur ON ur.user_id=u.id ORDER BY u.id")) {
        setError(query.lastError().text());
        return false;
    }

    workers.clear();
    nextWorkerId = 10000;
    while (query.next()) {
        Library::Worker worker;
        worker.id = query.value(0).toInt();
        worker.employeeNo = query.value(1).toString();
        worker.username = query.value(2).toString();
        worker.passwordSalt = query.value(3).toByteArray();
        worker.passwordHash = query.value(4).toByteArray();
        worker.enabled = query.value(5).toBool();
        worker.lastLoginDate = query.value(6).toDateTime().date();
        worker.name = query.value(8).toString();
        worker.phone = query.value(9).toString();
        worker.role = Library::WorkerRole::Librarian;
        const auto role = query.value(7).toString();
        if (role == "administrator") worker.role = Library::WorkerRole::Administrator;
        else if (role == "statistician") worker.role = Library::WorkerRole::Statistician;
        workers.append(worker);
        nextWorkerId = qMax(nextWorkerId, worker.id + 1);
    }
    return true;
}

bool LibraryDatabase::saveUserAccounts(const QList<Reader> &readers,
                                      const QList<Library::Worker> &workers)
{
    revisionConflict = false;
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法保存用户账号。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    if (!checkCoreRevision() || !saveUserAccountsData(readers, workers)
        || !incrementRevision(QStringLiteral("core"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    ++coreRevisionValue;
    return true;
}

bool LibraryDatabase::saveUserAccountsData(const QList<Reader> &readers,
                                           const QList<Library::Worker> &workers)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法保存用户账号。"));
        return false;
    }
    for (const auto &worker : workers) {
        if (worker.username.trimmed().isEmpty() || worker.employeeNo.trimmed().isEmpty()) {
            setError(QStringLiteral("馆员登录账号和工号不能为空。"));
            return false;
        }
    }

    QSqlQuery user(*database);
    user.prepare("INSERT INTO users(id,username,password_salt,password_hash,enabled,blacklisted,last_login) "
                 "VALUES(?,?,?,?,?,?,?) ON DUPLICATE KEY UPDATE username=VALUES(username),"
                 "password_salt=VALUES(password_salt),password_hash=VALUES(password_hash),"
                 "enabled=VALUES(enabled),blacklisted=VALUES(blacklisted),last_login=VALUES(last_login)");
    QSqlQuery profile(*database);
    profile.prepare("INSERT INTO users_profile(id,name,phone) VALUES(?,?,?) "
                    "ON DUPLICATE KEY UPDATE name=VALUES(name),phone=VALUES(phone)");
    QSqlQuery role(*database);
    role.prepare("DELETE FROM user_roles WHERE user_id=?");
    QSqlQuery assignRole(*database);
    assignRole.prepare("INSERT INTO user_roles(user_id,role_code) VALUES(?,?)");
    QSqlQuery workerRow(*database);
    workerRow.prepare("INSERT INTO workers(user_id,employee_no) VALUES(?,?) "
                      "ON DUPLICATE KEY UPDATE employee_no=VALUES(employee_no)");

    auto saveUser = [&](int id, const QString &username, const QByteArray &salt,
                        const QByteArray &hash, bool enabled, bool blacklisted,
                        const QDateTime &lastLogin, const QString &name,
                        const QString &phone, const QString &roleCode) {
        user.addBindValue(id);
        user.addBindValue(username);
        user.addBindValue(salt);
        user.addBindValue(hash);
        user.addBindValue(enabled);
        user.addBindValue(blacklisted);
        user.addBindValue(lastLogin.isValid() ? QVariant(lastLogin) : QVariant());
        if (!user.exec()) {
            setError(user.lastError().text());
            return false;
        }
        user.finish();

        profile.addBindValue(id);
        profile.addBindValue(name);
        profile.addBindValue(phone);
        if (!profile.exec()) {
            setError(profile.lastError().text());
            return false;
        }
        profile.finish();

        role.addBindValue(id);
        if (!role.exec()) {
            setError(role.lastError().text());
            return false;
        }
        role.finish();
        assignRole.addBindValue(id);
        assignRole.addBindValue(roleCode);
        if (!assignRole.exec()) {
            setError(assignRole.lastError().text());
            return false;
        }
        assignRole.finish();
        return true;
    };

    for (const auto &reader : readers) {
        if (reader.username.isEmpty()) continue;
        if (!saveUser(reader.id, reader.username, reader.passwordSalt, reader.passwordHash,
                      reader.enabled, reader.blacklisted, reader.lastLogin,
                      reader.name, reader.phone, "reader")) {
            return false;
        }
    }

    for (const auto &worker : workers) {
        const QString roleCode = worker.role == Library::WorkerRole::Administrator
                                     ? "administrator"
                                     : worker.role == Library::WorkerRole::Statistician
                                           ? "statistician"
                                           : "librarian";
        const QDateTime lastLogin = worker.lastLoginDate.isValid()
                                        ? QDateTime(worker.lastLoginDate, QTime(0, 0))
                                        : QDateTime();
        if (!saveUser(worker.id, worker.username, worker.passwordSalt, worker.passwordHash,
                      worker.enabled, false, lastLogin, worker.name, worker.phone, roleCode)) {
            return false;
        }
        workerRow.addBindValue(worker.id);
        workerRow.addBindValue(worker.employeeNo);
        if (!workerRow.exec()) {
            setError(workerRow.lastError().text());
            return false;
        }
        workerRow.finish();
    }
    return true;
}

bool LibraryDatabase::loadSystemInformation(Library::SystemInformation &information,
                                            bool &found)
{
    found = false;
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法读取系统设置。"));
        return false;
    }

    QSqlQuery query(*database);
    query.prepare("SELECT library_name,opening_time,closing_time,loan_days,max_renewals,"
                  "overdue_fine_cents_per_day FROM system_settings WHERE id=1");
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (!query.next()) {
        return true;
    }

    information.libraryName = query.value(0).toString();
    information.openingTime = query.value(1).toString();
    information.closingTime = query.value(2).toString();
    information.loanDays = query.value(3).toInt();
    information.maxRenewals = query.value(4).toInt();
    information.overdueFineCentsPerDay = query.value(5).toInt();
    found = true;
    return true;
}

bool LibraryDatabase::saveSystemInformation(const Library::SystemInformation &information)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法保存系统设置。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery query(*database);
    query.prepare("INSERT INTO system_settings(id,library_name,opening_time,closing_time,"
                  "loan_days,max_renewals,overdue_fine_cents_per_day) "
                  "VALUES(1,?,?,?,?,?,?) ON DUPLICATE KEY UPDATE "
                  "library_name=VALUES(library_name),opening_time=VALUES(opening_time),"
                  "closing_time=VALUES(closing_time),loan_days=VALUES(loan_days),"
                  "max_renewals=VALUES(max_renewals),"
                  "overdue_fine_cents_per_day=VALUES(overdue_fine_cents_per_day)");
    query.addBindValue(information.libraryName);
    query.addBindValue(information.openingTime);
    query.addBindValue(information.closingTime);
    query.addBindValue(information.loanDays);
    query.addBindValue(information.maxRenewals);
    query.addBindValue(information.overdueFineCentsPerDay);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (!incrementRevision(QStringLiteral("settings"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::loadNotices(QList<Library::NoticeRecord> &notices)
{
    notices.clear();
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法读取公告。"));
        return false;
    }
    QSqlQuery query(*database);
    if (!query.exec("SELECT id,title,content,published,created_at FROM notices "
                    "ORDER BY created_at DESC,id DESC")) {
        setError(query.lastError().text());
        return false;
    }
    while (query.next()) {
        Library::NoticeRecord notice;
        notice.id = query.value(0).toInt();
        notice.title = query.value(1).toString();
        notice.content = query.value(2).toString();
        notice.published = query.value(3).toBool();
        notice.createdAt = query.value(4).toDateTime();
        notices.append(notice);
    }
    return true;
}

bool LibraryDatabase::importNotices(const QList<Library::NoticeRecord> &notices)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法迁移本机公告。"));
        return false;
    }
    if (notices.isEmpty()) {
        return true;
    }

    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }

    QSqlQuery query(*database);
    query.prepare("INSERT INTO notices(title,content,published,created_at) VALUES(?,?,?,?)");
    for (const auto &notice : notices) {
        query.addBindValue(notice.title);
        query.addBindValue(notice.content);
        query.addBindValue(notice.published);
        query.addBindValue(notice.createdAt.isValid()
                               ? QVariant(notice.createdAt)
                               : QVariant(QDateTime::currentDateTime()));
        if (!query.exec()) {
            setError(query.lastError().text());
            return false;
        }
        query.finish();
    }
    if (!incrementRevision(QStringLiteral("notices"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::insertNotice(Library::NoticeRecord &notice)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法新增公告。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    const bool preserveId = notice.id > 0;
    QSqlQuery query(*database);
    query.prepare(preserveId
                      ? "INSERT INTO notices(id,title,content,published,created_at) "
                        "VALUES(?,?,?,?,?)"
                      : "INSERT INTO notices(title,content,published,created_at) VALUES(?,?,?,?)");
    if (preserveId) {
        query.addBindValue(notice.id);
    }
    query.addBindValue(notice.title);
    query.addBindValue(notice.content);
    query.addBindValue(notice.published);
    query.addBindValue(notice.createdAt);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (!preserveId) {
        notice.id = query.lastInsertId().toInt();
    }
    if (!incrementRevision(QStringLiteral("notices"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::updateNotice(const Library::NoticeRecord &notice)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法更新公告。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery query(*database);
    query.prepare("UPDATE notices SET title=?,content=? WHERE id=?");
    query.addBindValue(notice.title);
    query.addBindValue(notice.content);
    query.addBindValue(notice.id);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare("SELECT 1 FROM notices WHERE id=?");
        exists.addBindValue(notice.id);
        if (!exists.exec() || !exists.next()) {
            setError(exists.lastError().text().isEmpty()
                         ? QStringLiteral("公告不存在。")
                         : exists.lastError().text());
            return false;
        }
    }
    if (!incrementRevision(QStringLiteral("notices"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::removeNotice(int noticeId)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法删除公告。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery query(*database);
    query.prepare("DELETE FROM notices WHERE id=?");
    query.addBindValue(noticeId);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(QStringLiteral("公告不存在。"));
        return false;
    }
    if (!incrementRevision(QStringLiteral("notices"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::setNoticePublished(int noticeId, bool published)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法更新公告状态。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery query(*database);
    query.prepare("UPDATE notices SET published=? WHERE id=?");
    query.addBindValue(published);
    query.addBindValue(noticeId);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare("SELECT 1 FROM notices WHERE id=?");
        exists.addBindValue(noticeId);
        if (!exists.exec() || !exists.next()) {
            setError(exists.lastError().text().isEmpty()
                         ? QStringLiteral("公告不存在。")
                         : exists.lastError().text());
            return false;
        }
    }
    if (!incrementRevision(QStringLiteral("notices"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::loadAuditRecords(QList<Library::AuditRecord> &records)
{
    records.clear();
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法读取操作日志。"));
        return false;
    }
    QSqlQuery query(*database);
    if (!query.exec("SELECT operator,action,detail,created_at FROM audit_logs "
                    "ORDER BY id DESC LIMIT 500")) {
        setError(query.lastError().text());
        return false;
    }
    while (query.next()) {
        Library::AuditRecord record;
        record.operatorName = query.value(0).toString();
        record.action = query.value(1).toString();
        record.detail = query.value(2).toString();
        record.time = query.value(3).toDateTime();
        records.append(record);
    }
    return true;
}

bool LibraryDatabase::importAuditRecords(const QList<Library::AuditRecord> &records)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法迁移本机操作日志。"));
        return false;
    }
    if (records.isEmpty()) {
        return true;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }

    QSqlQuery query(*database);
    query.prepare("INSERT INTO audit_logs(operator,action,detail,created_at) VALUES(?,?,?,?)");
    for (auto it = records.crbegin(); it != records.crend(); ++it) {
        query.addBindValue(it->operatorName);
        query.addBindValue(it->action);
        query.addBindValue(it->detail);
        query.addBindValue(it->time.isValid() ? QVariant(it->time)
                                              : QVariant(QDateTime::currentDateTime()));
        if (!query.exec()) {
            setError(query.lastError().text());
            return false;
        }
        query.finish();
    }
    if (!incrementRevision(QStringLiteral("audit"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::appendAuditRecord(const Library::AuditRecord &record, qint64 &id)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法写入操作日志。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery query(*database);
    query.prepare("INSERT INTO audit_logs(operator,action,detail,created_at) VALUES(?,?,?,?)");
    query.addBindValue(record.operatorName);
    query.addBindValue(record.action);
    query.addBindValue(record.detail);
    query.addBindValue(record.time);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    id = query.lastInsertId().toLongLong();
    if (!execute("DELETE FROM audit_logs WHERE id NOT IN "
                 "(SELECT id FROM (SELECT id FROM audit_logs ORDER BY id DESC LIMIT 500) "
                 "AS recent_audit_logs)")) {
        return false;
    }
    if (!incrementRevision(QStringLiteral("audit"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::removeAuditRecord(qint64 id)
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法删除操作日志。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    QSqlQuery query(*database);
    query.prepare("DELETE FROM audit_logs WHERE id=?");
    query.addBindValue(id);
    if (!query.exec()) {
        setError(query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(QStringLiteral("操作日志不存在。"));
        return false;
    }
    if (!incrementRevision(QStringLiteral("audit"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}

bool LibraryDatabase::clearAuditRecords()
{
    if (!ready || !database) {
        setError(QStringLiteral("数据库未就绪，无法清空操作日志。"));
        return false;
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return false;
    }
    if (!execute("DELETE FROM audit_logs") || !incrementRevision(QStringLiteral("audit"))) {
        return false;
    }
    if (!transaction.commit()) {
        setError(database->lastError().text());
        return false;
    }
    return true;
}
