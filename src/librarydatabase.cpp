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

bool LibraryDatabase::lockCoreRevision()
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
    query.finish();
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

Library::OperationResult LibraryDatabase::borrowBook(
    int readerId, int bookId, const QDate &borrowDate, int loanDays, Loan &createdLoan)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法办理借阅。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery reader(*database);
    reader.prepare("SELECT u.enabled,u.blacklisted FROM readers r "
                   "LEFT JOIN users u ON u.id=r.id WHERE r.id=? FOR UPDATE");
    reader.addBindValue(readerId);
    if (!reader.exec()) {
        setError(reader.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!reader.next()) {
        return Library::OperationResult::failure(QStringLiteral("读者不存在。"));
    }
    if (!reader.value(0).isNull() && !reader.value(0).toBool()) {
        return Library::OperationResult::failure(QStringLiteral("该读者账号已停用，不能办理借阅。"));
    }
    if (reader.value(1).toBool()) {
        return Library::OperationResult::failure(QStringLiteral("该读者已被列入黑名单，不能办理借阅。"));
    }
    reader.finish();

    QSqlQuery book(*database);
    book.prepare("SELECT available,archived FROM books WHERE id=? FOR UPDATE");
    book.addBindValue(bookId);
    if (!book.exec()) {
        setError(book.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!book.next()) {
        return Library::OperationResult::failure(QStringLiteral("图书不存在。"));
    }
    const int available = book.value(0).toInt();
    const bool archived = book.value(1).toBool();
    book.finish();
    if (archived) {
        return Library::OperationResult::failure(QStringLiteral("该图书已下架，不能借阅。"));
    }
    if (available <= 0) {
        return Library::OperationResult::failure(QStringLiteral("该书暂无可借库存，可以先预约。"));
    }

    QSqlQuery readyReservation(*database);
    readyReservation.prepare("SELECT reader_id FROM reservations WHERE book_id=? AND state=1 "
                             "ORDER BY created_date,id LIMIT 1 FOR UPDATE");
    readyReservation.addBindValue(bookId);
    if (!readyReservation.exec()) {
        setError(readyReservation.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (readyReservation.next() && readyReservation.value(0).toInt() != readerId) {
        return Library::OperationResult::failure(
            QStringLiteral("该图书已为预约读者保留，请按预约顺序办理。"));
    }
    readyReservation.finish();

    QSqlQuery activeLoan(*database);
    activeLoan.prepare("SELECT id FROM loans WHERE reader_id=? AND book_id=? "
                       "AND returned=0 LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (activeLoan.next()) {
        return Library::OperationResult::failure(
            QStringLiteral("该读者已借阅此书，尚未归还。"));
    }
    activeLoan.finish();

    QSqlQuery updateBook(*database);
    updateBook.prepare("UPDATE books SET available=available-1 "
                       "WHERE id=? AND available>0 AND archived=0");
    updateBook.addBindValue(bookId);
    if (!updateBook.exec()) {
        setError(updateBook.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (updateBook.numRowsAffected() != 1) {
        return Library::OperationResult::failure(
            QStringLiteral("图书库存刚刚发生变化，请刷新后重试。"));
    }

    const QDate dueDate = borrowDate.addDays(qBound(1, loanDays, 365));
    QSqlQuery insertLoan(*database);
    insertLoan.prepare("INSERT INTO loans(reader_id,book_id,borrow_date,due_date,"
                       "return_date,returned,renew_count) VALUES(?,?,?,?,NULL,0,0)");
    insertLoan.addBindValue(readerId);
    insertLoan.addBindValue(bookId);
    insertLoan.addBindValue(borrowDate);
    insertLoan.addBindValue(dueDate);
    if (!insertLoan.exec()) {
        setError(insertLoan.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery fulfillReservation(*database);
    fulfillReservation.prepare("UPDATE reservations SET state=2,ready_date=NULL "
                               "WHERE reader_id=? AND book_id=? AND state=1");
    fulfillReservation.addBindValue(readerId);
    fulfillReservation.addBindValue(bookId);
    if (!fulfillReservation.exec()) {
        setError(fulfillReservation.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }

    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    createdLoan = {readerId, bookId, borrowDate, dueDate, {}, false, 0};
    return Library::OperationResult::success(
        QStringLiteral("借书成功，应还日期 %1。").arg(dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
}

Library::OperationResult LibraryDatabase::returnBook(
    int readerId, int bookId, const QDate &returnDate, Loan &returnedLoan,
    int &promotedReservations)
{
    promotedReservations = 0;
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法办理归还。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery book(*database);
    book.prepare("SELECT total,available FROM books WHERE id=? FOR UPDATE");
    book.addBindValue(bookId);
    if (!book.exec()) {
        setError(book.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!book.next()) {
        return Library::OperationResult::failure(QStringLiteral("图书不存在。"));
    }
    const int available = book.value(1).toInt();
    book.finish();

    QSqlQuery activeLoan(*database);
    activeLoan.prepare("SELECT id,borrow_date,due_date,renew_count FROM loans "
                       "WHERE reader_id=? AND book_id=? AND returned=0 "
                       "ORDER BY id LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!activeLoan.next()) {
        return Library::OperationResult::failure(
            QStringLiteral("没有找到该读者这本书的待归还记录。"));
    }
    const int loanId = activeLoan.value(0).toInt();
    returnedLoan = {readerId, bookId, activeLoan.value(1).toDate(),
                    activeLoan.value(2).toDate(), returnDate, true,
                    activeLoan.value(3).toInt()};
    activeLoan.finish();

    QSqlQuery updateLoan(*database);
    updateLoan.prepare("UPDATE loans SET returned=1,return_date=? "
                       "WHERE id=? AND returned=0");
    updateLoan.addBindValue(returnDate);
    updateLoan.addBindValue(loanId);
    if (!updateLoan.exec()) {
        setError(updateLoan.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (updateLoan.numRowsAffected() != 1) {
        return Library::OperationResult::failure(
            QStringLiteral("借阅记录已被其他客户端处理，请刷新后重试。"));
    }

    QSqlQuery updateBook(*database);
    updateBook.prepare("UPDATE books SET available=LEAST(total,available+1) WHERE id=?");
    updateBook.addBindValue(bookId);
    if (!updateBook.exec()) {
        setError(updateBook.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery readyCountQuery(*database);
    readyCountQuery.prepare("SELECT COUNT(*) FROM reservations "
                            "WHERE book_id=? AND state=1");
    readyCountQuery.addBindValue(bookId);
    if (!readyCountQuery.exec() || !readyCountQuery.next()) {
        setError(readyCountQuery.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    const int readyCount = readyCountQuery.value(0).toInt();
    readyCountQuery.finish();

    QSqlQuery newAvailability(*database);
    newAvailability.prepare("SELECT available FROM books WHERE id=?");
    newAvailability.addBindValue(bookId);
    if (!newAvailability.exec() || !newAvailability.next()) {
        setError(newAvailability.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    int readySlots = qMax(0, newAvailability.value(0).toInt() - readyCount);
    newAvailability.finish();

    QSqlQuery waiting(*database);
    waiting.prepare("SELECT id FROM reservations WHERE book_id=? AND state=0 "
                    "ORDER BY created_date,id LIMIT ?");
    waiting.addBindValue(bookId);
    waiting.addBindValue(readySlots);
    if (!waiting.exec()) {
        setError(waiting.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    QList<int> promotedIds;
    while (waiting.next()) {
        promotedIds.append(waiting.value(0).toInt());
    }
    waiting.finish();
    QSqlQuery promote(*database);
    promote.prepare("UPDATE reservations SET state=1,ready_date=? "
                    "WHERE id=? AND state=0");
    for (const int reservationId : promotedIds) {
        promote.addBindValue(returnDate);
        promote.addBindValue(reservationId);
        if (!promote.exec()) {
            setError(promote.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (promote.numRowsAffected() == 1) {
            ++promotedReservations;
        }
        promote.finish();
    }

    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::renewBook(
    int readerId, int bookId, const QDate &today, int loanDays, int maxRenewals,
    Loan &renewedLoan)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法办理续借。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery activeLoan(*database);
    activeLoan.prepare("SELECT id,borrow_date,due_date,renew_count FROM loans "
                       "WHERE reader_id=? AND book_id=? AND returned=0 "
                       "ORDER BY id LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!activeLoan.next()) {
        return Library::OperationResult::failure(
            QStringLiteral("没有找到该读者这本书的借阅记录。"));
    }
    const int loanId = activeLoan.value(0).toInt();
    renewedLoan = {readerId, bookId, activeLoan.value(1).toDate(),
                   activeLoan.value(2).toDate(), {}, false,
                   activeLoan.value(3).toInt()};
    activeLoan.finish();
    if (renewedLoan.dueDate < today) {
        return Library::OperationResult::failure(
            QStringLiteral("该书已逾期，请先归还后再借。"));
    }
    if (renewedLoan.renewCount >= qMax(0, maxRenewals)) {
        return Library::OperationResult::failure(
            QStringLiteral("最多续借 %1 次，已达上限，请先归还。").arg(maxRenewals));
    }

    QSqlQuery reservation(*database);
    reservation.prepare("SELECT 1 FROM reservations WHERE book_id=? AND reader_id<>? "
                        "AND state IN (0,1) LIMIT 1 FOR UPDATE");
    reservation.addBindValue(bookId);
    reservation.addBindValue(readerId);
    if (!reservation.exec()) {
        setError(reservation.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (reservation.next()) {
        return Library::OperationResult::failure(
            QStringLiteral("该书有其他读者预约，不能续借。"));
    }
    reservation.finish();

    renewedLoan.dueDate = renewedLoan.dueDate.addDays(qBound(1, loanDays, 365));
    ++renewedLoan.renewCount;
    QSqlQuery update(*database);
    update.prepare("UPDATE loans SET due_date=?,renew_count=? WHERE id=? AND returned=0");
    update.addBindValue(renewedLoan.dueDate);
    update.addBindValue(renewedLoan.renewCount);
    update.addBindValue(loanId);
    if (!update.exec()) {
        setError(update.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (update.numRowsAffected() != 1) {
        return Library::OperationResult::failure(
            QStringLiteral("借阅记录已发生变化，请刷新后重试。"));
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success(
        QStringLiteral("续借成功，新的应还日期 %1（已续借 %2 次）。")
            .arg(renewedLoan.dueDate.toString(QStringLiteral("yyyy-MM-dd")))
            .arg(renewedLoan.renewCount));
}

Library::OperationResult LibraryDatabase::reserveBook(
    int readerId, int bookId, const QDate &createdDate, Reservation &createdReservation)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法办理预约。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery reader(*database);
    reader.prepare("SELECT u.enabled,u.blacklisted FROM readers r "
                   "LEFT JOIN users u ON u.id=r.id WHERE r.id=? FOR UPDATE");
    reader.addBindValue(readerId);
    if (!reader.exec()) {
        setError(reader.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!reader.next()) {
        return Library::OperationResult::failure(QStringLiteral("读者不存在。"));
    }
    if ((!reader.value(0).isNull() && !reader.value(0).toBool())
        || reader.value(1).toBool()) {
        return Library::OperationResult::failure(
            QStringLiteral("该读者账号已停用或被列入黑名单，不能预约。"));
    }
    reader.finish();

    QSqlQuery book(*database);
    book.prepare("SELECT available,archived FROM books WHERE id=? FOR UPDATE");
    book.addBindValue(bookId);
    if (!book.exec()) {
        setError(book.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!book.next()) {
        return Library::OperationResult::failure(QStringLiteral("图书不存在。"));
    }
    const int available = book.value(0).toInt();
    const bool archived = book.value(1).toBool();
    book.finish();
    if (archived) {
        return Library::OperationResult::failure(QStringLiteral("该图书已下架，不能预约。"));
    }
    if (available > 0) {
        return Library::OperationResult::failure(
            QStringLiteral("该书当前有可借库存，直接借阅即可，无需预约。"));
    }

    QSqlQuery activeLoan(*database);
    activeLoan.prepare("SELECT 1 FROM loans WHERE reader_id=? AND book_id=? "
                       "AND returned=0 LIMIT 1 FOR UPDATE");
    activeLoan.addBindValue(readerId);
    activeLoan.addBindValue(bookId);
    if (!activeLoan.exec()) {
        setError(activeLoan.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (activeLoan.next()) {
        return Library::OperationResult::failure(
            QStringLiteral("该读者正在借阅此书，不能预约。"));
    }
    activeLoan.finish();

    QSqlQuery existing(*database);
    existing.prepare("SELECT 1 FROM reservations WHERE reader_id=? AND book_id=? "
                     "AND state IN (0,1) LIMIT 1 FOR UPDATE");
    existing.addBindValue(readerId);
    existing.addBindValue(bookId);
    if (!existing.exec()) {
        setError(existing.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (existing.next()) {
        return Library::OperationResult::failure(
            QStringLiteral("该读者已经预约过这本书了。"));
    }
    existing.finish();

    QSqlQuery nextId(*database);
    if (!nextId.exec("SELECT COALESCE(MAX(id),0)+1 FROM reservations") || !nextId.next()) {
        setError(nextId.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    const int reservationId = nextId.value(0).toInt();
    nextId.finish();
    QSqlQuery insert(*database);
    insert.prepare("INSERT INTO reservations(id,reader_id,book_id,created_date,state,ready_date) "
                   "VALUES(?,?,?,?,0,NULL)");
    insert.addBindValue(reservationId);
    insert.addBindValue(readerId);
    insert.addBindValue(bookId);
    insert.addBindValue(createdDate);
    if (!insert.exec()) {
        setError(insert.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    createdReservation = {reservationId, readerId, bookId, createdDate,
                          ReservationState::Waiting, {}};
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::cancelReservation(
    int reservationId, const QDate &today, int &promotedReservations)
{
    promotedReservations = 0;
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法取消预约。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }

    QSqlQuery target(*database);
    target.prepare("SELECT book_id,state FROM reservations WHERE id=? FOR UPDATE");
    target.addBindValue(reservationId);
    if (!target.exec()) {
        setError(target.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!target.next()) {
        return Library::OperationResult::failure(QStringLiteral("预约记录不存在。"));
    }
    const int bookId = target.value(0).toInt();
    const int state = target.value(1).toInt();
    target.finish();
    if (state != static_cast<int>(ReservationState::Waiting)
        && state != static_cast<int>(ReservationState::Ready)) {
        return Library::OperationResult::failure(
            QStringLiteral("该预约已经结束，不能取消。"));
    }

    QSqlQuery updateReservation(*database);
    updateReservation.prepare("UPDATE reservations SET state=3,ready_date=NULL "
                              "WHERE id=? AND state IN (0,1)");
    updateReservation.addBindValue(reservationId);
    if (!updateReservation.exec()) {
        setError(updateReservation.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (updateReservation.numRowsAffected() != 1) {
        return Library::OperationResult::failure(
            QStringLiteral("预约状态已发生变化，请刷新后重试。"));
    }

    if (state == static_cast<int>(ReservationState::Ready)) {
        QSqlQuery availability(*database);
        availability.prepare("SELECT available FROM books WHERE id=? FOR UPDATE");
        availability.addBindValue(bookId);
        if (!availability.exec() || !availability.next()) {
            setError(availability.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        const int availableCopies = availability.value(0).toInt();
        availability.finish();
        QSqlQuery readyCount(*database);
        readyCount.prepare("SELECT COUNT(*) FROM reservations WHERE book_id=? AND state=1");
        readyCount.addBindValue(bookId);
        if (!readyCount.exec() || !readyCount.next()) {
            setError(readyCount.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        const int waitingSlots = qMax(0, availableCopies - readyCount.value(0).toInt());
        readyCount.finish();
        QSqlQuery waiting(*database);
        waiting.prepare("SELECT id FROM reservations WHERE book_id=? AND state=0 "
                        "ORDER BY created_date,id LIMIT ?");
        waiting.addBindValue(bookId);
        waiting.addBindValue(waitingSlots);
        if (!waiting.exec()) {
            setError(waiting.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        QList<int> waitingIds;
        while (waiting.next()) {
            waitingIds.append(waiting.value(0).toInt());
        }
        waiting.finish();
        QSqlQuery promote(*database);
        promote.prepare("UPDATE reservations SET state=1,ready_date=? "
                        "WHERE id=? AND state=0");
        for (const int id : waitingIds) {
            promote.addBindValue(today);
            promote.addBindValue(id);
            if (!promote.exec()) {
                setError(promote.lastError().text());
                return Library::OperationResult::failure(errorMessage);
            }
            if (promote.numRowsAffected() == 1) {
                ++promotedReservations;
            }
            promote.finish();
        }
    }

    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success(
        promotedReservations > 0
            ? QStringLiteral("已取消预约，并按顺序通知了下一位预约读者。")
            : QStringLiteral("已取消预约。"));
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

Library::OperationResult LibraryDatabase::saveReaderAccount(
    const Reader &reader, bool isNew, const Reader *expected)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(
            QStringLiteral("数据库未就绪，无法保存读者账号。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    if (!isNew) {
        if (!expected) {
            return Library::OperationResult::failure(
                QStringLiteral("更新读者账号时必须提供原始记录用于冲突校验。"));
        }
        QSqlQuery current(*database);
        current.prepare("SELECT r.name,r.type,r.phone,u.username,u.password_salt,"
                        "u.password_hash,u.enabled,u.blacklisted,u.last_login "
                        "FROM readers r JOIN users u ON u.id=r.id "
                        "WHERE r.id=? FOR UPDATE");
        current.addBindValue(reader.id);
        if (!current.exec()) {
            setError(current.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!current.next()) {
            return Library::OperationResult::failure(
                QStringLiteral("读者记录已被删除或账号未初始化，请刷新后重试。"));
        }
        const auto storedLogin = current.value(8).toDateTime();
        const bool sameLogin = storedLogin.isValid() == expected->lastLogin.isValid()
                               && (!storedLogin.isValid()
                                   || storedLogin.toSecsSinceEpoch()
                                          == expected->lastLogin.toSecsSinceEpoch());
        const bool unchanged =
            current.value(0).toString() == expected->name
            && current.value(1).toString() == expected->type
            && current.value(2).toString() == expected->phone
            && current.value(3).toString() == expected->username
            && current.value(4).toByteArray() == expected->passwordSalt
            && current.value(5).toByteArray() == expected->passwordHash
            && current.value(6).toBool() == expected->enabled
            && current.value(7).toBool() == expected->blacklisted && sameLogin;
        if (!unchanged) {
            return Library::OperationResult::failure(
                QStringLiteral("读者记录已被其他客户端修改，请刷新后重试。"));
        }
    }
    QSqlQuery identity(*database);
    identity.prepare(isNew
        ? "SELECT 1 FROM readers WHERE id=? UNION ALL SELECT 1 FROM workers WHERE user_id=? "
          "UNION ALL SELECT 1 FROM users WHERE id=?"
        : "SELECT 1 FROM readers WHERE id=?");
    identity.addBindValue(reader.id);
    if (isNew) {
        identity.addBindValue(reader.id);
        identity.addBindValue(reader.id);
    }
    if (!identity.exec()) {
        setError(identity.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (isNew && identity.next()) {
        return Library::OperationResult::failure(QStringLiteral("用户编号已被占用。"));
    }
    if (!isNew && !identity.next()) {
        return Library::OperationResult::failure(QStringLiteral("读者不存在，请刷新后重试。"));
    }
    identity.finish();
    QSqlQuery profile(*database);
    profile.prepare(isNew
        ? "INSERT INTO readers(id,name,type,phone) VALUES(?,?,?,?)"
        : "UPDATE readers SET name=?,type=?,phone=? WHERE id=?");
    if (isNew) {
        profile.addBindValue(reader.id);
    }
    profile.addBindValue(reader.name);
    profile.addBindValue(reader.type);
    profile.addBindValue(reader.phone);
    if (!isNew) {
        profile.addBindValue(reader.id);
    }
    if (!profile.exec()) {
        setError(profile.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!saveUserAccountsData({reader}, {})) {
        return Library::OperationResult::failure(errorMessage);
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::saveWorkerAccount(
    const Library::Worker &worker, bool isNew, const Library::Worker *expected)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(
            QStringLiteral("数据库未就绪，无法保存馆员账号。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    if (!isNew) {
        if (!expected) {
            return Library::OperationResult::failure(
                QStringLiteral("更新馆员账号时必须提供原始记录用于冲突校验。"));
        }
        QSqlQuery current(*database);
        current.prepare("SELECT w.employee_no,u.username,u.password_salt,u.password_hash,"
                        "u.enabled,u.last_login,ur.role_code,p.name,p.phone "
                        "FROM workers w JOIN users u ON u.id=w.user_id "
                        "JOIN users_profile p ON p.id=u.id "
                        "LEFT JOIN user_roles ur ON ur.user_id=u.id "
                        "WHERE w.user_id=? FOR UPDATE");
        current.addBindValue(worker.id);
        if (!current.exec()) {
            setError(current.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!current.next()) {
            return Library::OperationResult::failure(
                QStringLiteral("馆员记录已被删除，请刷新后重试。"));
        }
        const auto storedRole = current.value(6).toString();
        const auto expectedRole =
            expected->role == Library::WorkerRole::Administrator
                ? QStringLiteral("administrator")
                : expected->role == Library::WorkerRole::Statistician
                      ? QStringLiteral("statistician")
                      : QStringLiteral("librarian");
        const auto storedLogin = current.value(5).toDateTime().date();
        const bool unchanged =
            current.value(0).toString() == expected->employeeNo
            && current.value(1).toString() == expected->username
            && current.value(2).toByteArray() == expected->passwordSalt
            && current.value(3).toByteArray() == expected->passwordHash
            && current.value(4).toBool() == expected->enabled
            && storedLogin == expected->lastLoginDate
            && storedRole == expectedRole
            && current.value(7).toString() == expected->name
            && current.value(8).toString() == expected->phone;
        if (!unchanged) {
            return Library::OperationResult::failure(
                QStringLiteral("馆员记录已被其他客户端修改，请刷新后重试。"));
        }
    }
    QSqlQuery identity(*database);
    identity.prepare(isNew
        ? "SELECT 1 FROM readers WHERE id=? UNION ALL SELECT 1 FROM workers WHERE user_id=? "
          "UNION ALL SELECT 1 FROM users WHERE id=?"
        : "SELECT 1 FROM workers WHERE user_id=?");
    identity.addBindValue(worker.id);
    if (isNew) {
        identity.addBindValue(worker.id);
        identity.addBindValue(worker.id);
    }
    if (!identity.exec()) {
        setError(identity.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (isNew && identity.next()) {
        return Library::OperationResult::failure(QStringLiteral("用户编号已被占用。"));
    }
    if (!isNew && !identity.next()) {
        return Library::OperationResult::failure(QStringLiteral("馆员不存在，请刷新后重试。"));
    }
    identity.finish();
    if (!saveUserAccountsData({}, {worker})) {
        return Library::OperationResult::failure(errorMessage);
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::recordReaderLogin(
    int readerId, const QDateTime &dateTime)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(
            QStringLiteral("数据库未就绪，无法记录读者登录时间。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    QSqlQuery update(*database);
    update.prepare("UPDATE users SET last_login=? WHERE id=? AND EXISTS "
                   "(SELECT 1 FROM readers WHERE readers.id=users.id)");
    update.addBindValue(dateTime);
    update.addBindValue(readerId);
    if (!update.exec()) {
        setError(update.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (update.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare("SELECT 1 FROM users WHERE id=? AND EXISTS "
                       "(SELECT 1 FROM readers WHERE readers.id=users.id)");
        exists.addBindValue(readerId);
        if (!exists.exec() || !exists.next()) {
            return Library::OperationResult::failure(
                exists.lastError().text().isEmpty()
                    ? QStringLiteral("读者账号不存在，无法记录登录时间。")
                    : exists.lastError().text());
        }
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::recordWorkerLogin(int workerId, const QDate &date)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(
            QStringLiteral("数据库未就绪，无法记录馆员登录时间。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    QSqlQuery update(*database);
    update.prepare("UPDATE users SET last_login=? WHERE id=? AND EXISTS "
                   "(SELECT 1 FROM workers WHERE workers.user_id=users.id)");
    update.addBindValue(QDateTime(date, QTime(12, 0)));
    update.addBindValue(workerId);
    if (!update.exec()) {
        setError(update.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (update.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare("SELECT 1 FROM users WHERE id=? AND EXISTS "
                       "(SELECT 1 FROM workers WHERE workers.user_id=users.id)");
        exists.addBindValue(workerId);
        if (!exists.exec() || !exists.next()) {
            return Library::OperationResult::failure(
                exists.lastError().text().isEmpty()
                    ? QStringLiteral("馆员账号不存在，无法记录登录时间。")
                    : exists.lastError().text());
        }
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::saveBookRecord(
    const Book &book, bool isNew, const Book *expected)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法保存图书。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }

    int available = book.total;
    if (!isNew) {
        if (!expected) {
            return Library::OperationResult::failure(
                QStringLiteral("更新图书时必须提供原始记录用于冲突校验。"));
        }
        QSqlQuery current(*database);
        current.prepare("SELECT title,author,category,total,available,publisher,isbn,"
                        "published_at,page_count,description,cover_path,location,tags,archived "
                        "FROM books WHERE id=? FOR UPDATE");
        current.addBindValue(book.id);
        if (!current.exec()) {
            setError(current.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!current.next()) {
            return Library::OperationResult::failure(
                QStringLiteral("图书已被其他客户端删除，请刷新后重试。"));
        }
        const bool unchanged =
            current.value(0).toString() == expected->title
            && current.value(1).toString() == expected->author
            && current.value(2).toString() == expected->category
            && current.value(3).toInt() == expected->total
            && current.value(4).toInt() == expected->available
            && current.value(5).toString() == expected->publisher
            && current.value(6).toString() == expected->isbn
            && current.value(7).toDate() == expected->publishedAt
            && current.value(8).toInt() == expected->pageCount
            && current.value(9).toString() == expected->description
            && current.value(10).toString() == expected->coverPath
            && current.value(11).toString() == expected->location
            && current.value(12).toString() == expected->tags.join(QChar(0x1f))
            && current.value(13).toBool() == expected->archived;
        if (!unchanged) {
            return Library::OperationResult::failure(
                QStringLiteral("图书记录已被其他客户端修改，请刷新后重试。"));
        }
        const int borrowed = current.value(3).toInt() - current.value(4).toInt();
        if (book.total < borrowed) {
            return Library::OperationResult::failure(
                QStringLiteral("总量不能小于数据库中已借出的 %1 册。").arg(borrowed));
        }
        available = book.total - borrowed;
    }

    QSqlQuery query(*database);
    query.prepare(isNew
        ? "INSERT INTO books(id,title,author,category,total,available,publisher,isbn,"
          "published_at,page_count,description,cover_path,location,tags,archived) "
          "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"
        : "UPDATE books SET title=?,author=?,category=?,total=?,available=?,publisher=?,"
          "isbn=?,published_at=?,page_count=?,description=?,cover_path=?,location=?,"
          "tags=? WHERE id=?");
    if (isNew) {
        query.addBindValue(book.id);
    }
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
    query.addBindValue(book.coverPath);
    query.addBindValue(book.location);
    query.addBindValue(book.tags.join(QChar(0x1f)));
    if (!isNew) {
        query.addBindValue(book.id);
    } else {
        query.addBindValue(book.archived);
    }
    if (!query.exec()) {
        setError(query.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::removeBookRecord(const Book &expected)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法删除图书。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    QSqlQuery query(*database);
    query.prepare("DELETE FROM books WHERE id=? "
                  "AND NOT EXISTS (SELECT 1 FROM loans WHERE loans.book_id=books.id) "
                  "AND NOT EXISTS (SELECT 1 FROM reservations "
                  "WHERE reservations.book_id=books.id)");
    query.addBindValue(expected.id);
    if (!query.exec()) {
        setError(query.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (query.numRowsAffected() != 1) {
        QSqlQuery current(*database);
        current.prepare("SELECT title,author,category,total,available,publisher,isbn,"
                        "published_at,page_count,description,cover_path,location,tags,archived "
                        "FROM books WHERE id=? FOR UPDATE");
        current.addBindValue(expected.id);
        if (!current.exec()) {
            setError(current.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!current.next()) {
            return Library::OperationResult::failure(QStringLiteral("图书不存在，无法删除。"));
        }
        const bool sameRecord =
            current.value(0).toString() == expected.title
            && current.value(1).toString() == expected.author
            && current.value(2).toString() == expected.category
            && current.value(3).toInt() == expected.total
            && current.value(4).toInt() == expected.available
            && current.value(5).toString() == expected.publisher
            && current.value(6).toString() == expected.isbn
            && current.value(7).toDate() == expected.publishedAt
            && current.value(8).toInt() == expected.pageCount
            && current.value(9).toString() == expected.description
            && current.value(10).toString() == expected.coverPath
            && current.value(11).toString() == expected.location
            && current.value(12).toString() == expected.tags.join(QChar(0x1f))
            && current.value(13).toBool() == expected.archived;
        if (!sameRecord) {
            return Library::OperationResult::failure(
                QStringLiteral("图书记录已被其他客户端修改，请刷新后再删除。"));
        }
        return Library::OperationResult::failure(
            QStringLiteral("该图书存在借阅或预约历史，不能物理删除；请改为下架。"));
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::setBookArchived(int bookId, bool archived)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法更新图书状态。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    QSqlQuery query(*database);
    query.prepare("SELECT title FROM books WHERE id=? FOR UPDATE");
    query.addBindValue(bookId);
    if (!query.exec()) {
        setError(query.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!query.next()) {
        return Library::OperationResult::failure(QStringLiteral("图书不存在。"));
    }
    const QString title = query.value(0).toString();
    query.finish();
    if (archived) {
        QSqlQuery activeLoans(*database);
        activeLoans.prepare("SELECT COUNT(*) FROM loans WHERE book_id=? AND returned=0");
        activeLoans.addBindValue(bookId);
        if (!activeLoans.exec() || !activeLoans.next()) {
            setError(activeLoans.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (activeLoans.value(0).toInt() > 0) {
            return Library::OperationResult::failure(
                QStringLiteral("图书《%1》仍有未归还借阅，归还后才能下架。").arg(title));
        }
    }
    QSqlQuery update(*database);
    update.prepare("UPDATE books SET archived=? WHERE id=?");
    update.addBindValue(archived);
    update.addBindValue(bookId);
    if (!update.exec()) {
        setError(update.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::saveKindRecord(
    const Library::Kind &kind, const QString &oldName,
    const Library::Kind *expected)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法保存分类。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    const bool isNew = oldName.isEmpty();
    if (!isNew) {
        if (!expected) {
            return Library::OperationResult::failure(
                QStringLiteral("更新分类时必须提供原始记录用于冲突校验。"));
        }
        QSqlQuery current(*database);
        current.prepare("SELECT code,name,description,enabled FROM kinds "
                        "WHERE id=? FOR UPDATE");
        current.addBindValue(kind.id);
        if (!current.exec()) {
            setError(current.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!current.next()) {
            return Library::OperationResult::failure(
                QStringLiteral("分类已被其他客户端删除，请刷新后重试。"));
        }
        const bool unchanged =
            current.value(0).toString() == expected->code
            && current.value(1).toString() == expected->name
            && current.value(2).toString() == expected->description
            && current.value(3).toBool() == expected->enabled
            && expected->name == oldName;
        if (!unchanged) {
            return Library::OperationResult::failure(
                QStringLiteral("分类记录已被其他客户端修改，请刷新后重试。"));
        }
    }
    QSqlQuery query(*database);
    query.prepare(isNew
        ? "INSERT INTO kinds(id,code,name,description,enabled) VALUES(?,?,?,?,?)"
        : "UPDATE kinds SET code=?,name=?,description=?,enabled=? WHERE id=?");
    if (isNew) {
        query.addBindValue(kind.id);
    }
    query.addBindValue(kind.code);
    query.addBindValue(kind.name);
    query.addBindValue(kind.description);
    query.addBindValue(kind.enabled);
    if (!isNew) {
        query.addBindValue(kind.id);
    }
    if (!query.exec()) {
        setError(query.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!isNew && query.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare("SELECT 1 FROM kinds WHERE id=?");
        exists.addBindValue(kind.id);
        if (!exists.exec()) {
            setError(exists.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!exists.next()) {
            return Library::OperationResult::failure(
                QStringLiteral("分类已被其他客户端删除，请刷新后重试。"));
        }
    }
    if (!oldName.isEmpty() && oldName.compare(kind.name, Qt::CaseInsensitive) != 0) {
        QSqlQuery renameBooks(*database);
        renameBooks.prepare("UPDATE books SET category=? WHERE category=?");
        renameBooks.addBindValue(kind.name);
        renameBooks.addBindValue(oldName);
        if (!renameBooks.exec()) {
            setError(renameBooks.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::setKindEnabled(int kindId, bool enabled)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法更新分类。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    QSqlQuery query(*database);
    query.prepare("UPDATE kinds SET enabled=? WHERE id=?");
    query.addBindValue(enabled);
    query.addBindValue(kindId);
    if (!query.exec()) {
        setError(query.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (query.numRowsAffected() == 0) {
        QSqlQuery exists(*database);
        exists.prepare("SELECT 1 FROM kinds WHERE id=?");
        exists.addBindValue(kindId);
        if (!exists.exec() || !exists.next()) {
            return Library::OperationResult::failure(QStringLiteral("分类不存在。"));
        }
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
}

Library::OperationResult LibraryDatabase::removeKindRecord(const Library::Kind &expected)
{
    if (!ready || !database) {
        return Library::OperationResult::failure(QStringLiteral("数据库未就绪，无法删除分类。"));
    }
    TransactionGuard transaction(*database);
    if (!transaction.started()) {
        setError(database->lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (!lockCoreRevision()) {
        return Library::OperationResult::failure(errorMessage);
    }
    QSqlQuery query(*database);
    query.prepare("DELETE FROM kinds WHERE id=? AND NOT EXISTS "
                  "(SELECT 1 FROM books WHERE books.category=kinds.name)");
    query.addBindValue(expected.id);
    if (!query.exec()) {
        setError(query.lastError().text());
        return Library::OperationResult::failure(errorMessage);
    }
    if (query.numRowsAffected() != 1) {
        QSqlQuery current(*database);
        current.prepare("SELECT code,name,description,enabled FROM kinds "
                        "WHERE id=? FOR UPDATE");
        current.addBindValue(expected.id);
        if (!current.exec()) {
            setError(current.lastError().text());
            return Library::OperationResult::failure(errorMessage);
        }
        if (!current.next()) {
            return Library::OperationResult::failure(QStringLiteral("分类不存在。"));
        }
        const bool sameRecord = current.value(0).toString() == expected.code
                                && current.value(1).toString() == expected.name
                                && current.value(2).toString() == expected.description
                                && current.value(3).toBool() == expected.enabled;
        if (!sameRecord) {
            return Library::OperationResult::failure(
                QStringLiteral("分类记录已被其他客户端修改，请刷新后再删除。"));
        }
        return Library::OperationResult::failure(
            QStringLiteral("该分类仍被图书使用，不能删除。"));
    }
    if (!incrementRevision(QStringLiteral("core")) || !transaction.commit()) {
        if (errorMessage.isEmpty()) {
            setError(database->lastError().text());
        }
        return Library::OperationResult::failure(errorMessage);
    }
    ++coreRevisionValue;
    return Library::OperationResult::success();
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
                                        ? QDateTime(worker.lastLoginDate, QTime(12, 0))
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
