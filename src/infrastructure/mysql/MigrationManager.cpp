#include "infrastructure/mysql/MigrationManager.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

bool MigrationManager::migrate(QSqlDatabase &database, QString &errorMessage) const
{
    const auto setError = [&errorMessage](const QString &message) {
        errorMessage = message;
    };
    const auto execute = [&database, &setError](const QString &sql) {
        QSqlQuery query(database);
        if (query.exec(sql)) {
            return true;
        }
        setError(query.lastError().text());
        return false;
    };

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
        QSqlQuery check(database);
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
        QSqlQuery check(database);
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
        QSqlQuery checkRenewCount(database);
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

    QSqlQuery categories(database);
    if (!categories.exec("SELECT DISTINCT TRIM(category) FROM books "
                         "WHERE category IS NOT NULL AND TRIM(category) <> ''")) {
        setError(categories.lastError().text());
        return false;
    }
    QSqlQuery nextKindQuery(database);
    if (!nextKindQuery.exec("SELECT COALESCE(MAX(id), 0) + 1 FROM kinds")
        || !nextKindQuery.next()) {
        setError(nextKindQuery.lastError().text());
        return false;
    }
    int nextKindId = nextKindQuery.value(0).toInt();
    QSqlQuery findKind(database);
    findKind.prepare("SELECT id FROM kinds WHERE name = ?");
    QSqlQuery addKind(database);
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
