#include <QtTest>

#include "infrastructure/ApplicationServices.h"
#include "common/DataRevisions.h"
#include "infrastructure/mysql/DataRevisionReader.h"

#include <QCoreApplication>
#include <QDate>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <algorithm>

using namespace Library;

class MysqlConnectionTest : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        // QtTest 默认把 applicationName 设为 qttest，会让 QSettings 落到测试专属目录，
        // 读到与桌面程序不同的（可能过期的）数据库凭据。这里对齐桌面程序身份。
        QCoreApplication::setOrganizationName(QStringLiteral("BooksManagementSystem"));
        QCoreApplication::setApplicationName(QStringLiteral("Books Management System"));
    }

    void applicationServicesConnectAndReadThroughRepositories()
    {
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        if (!init.ok) QSKIP(qPrintable(init.message));
        QVERIFY(services.connection.isOpen());
        DataRevisions revisions;
        QString error;
        QVERIFY2(readDataRevisions(services.connection, revisions, error), qPrintable(error));
        QVERIFY(revisions.core >= 0);
        const auto books = services.bookService.searchAllBooks();
        QVERIFY(books.ok);
        for (const auto &book : books.items) QVERIFY(book.id > 0);
        const auto readers = services.userService.allReaders();
        QVERIFY(readers.ok);
        Session admin;
        admin.authenticated = true;
        admin.userId = 10000;
        admin.role = WorkerRole::Administrator;
        const auto summary = services.statisticsService.summary(admin);
        QVERIFY(summary.ok);
        QVERIFY(summary.items.first().totalTitles >= 0);
    }

    void coverBlobRoundTripsThroughMysql()
    {
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        if (!init.ok) QSKIP(qPrintable(init.message));
        auto *db = services.connection.database();
        QVERIFY(db != nullptr);
        QVERIFY(db->isOpen());
        // 全程放在事务里并回滚，验证真实 BLOB 读写却不在用户库中留下数据。
        QVERIFY2(db->transaction(), qPrintable(db->lastError().text()));

        QSqlQuery pick(*db);
        QVERIFY2(pick.exec(QStringLiteral("SELECT id FROM books ORDER BY id LIMIT 1")),
                 qPrintable(pick.lastError().text()));
        QVERIFY(pick.next());
        const int id = pick.value(0).toInt();

        QByteArray blob("\x89PNG\r\n\x1a\n", 8);  // PNG 魔数 + 含 \0 / 高位字节的负载
        for (int i = 0; i < 8192; ++i) blob.append(char((i * 37) % 256));

        QSqlQuery write(*db);
        QVERIFY(write.prepare(QStringLiteral("UPDATE books SET cover_data=? WHERE id=?")));
        write.addBindValue(QVariant(blob));
        write.addBindValue(id);
        QVERIFY2(write.exec(), qPrintable(write.lastError().text()));

        QSqlQuery read(*db);
        QVERIFY(read.prepare(QStringLiteral("SELECT cover_data FROM books WHERE id=?")));
        read.addBindValue(id);
        QVERIFY2(read.exec(), qPrintable(read.lastError().text()));
        QVERIFY(read.next());
        QCOMPARE(read.value(0).toByteArray(), blob);

        QList<Book> books;
        QVERIFY2(services.bookRepository.list(books).ok, "repository list failed");
        const auto it = std::find_if(books.cbegin(), books.cend(),
                                    [id](const Book &book) { return book.id == id; });
        QVERIFY(it != books.cend());
        QCOMPARE(it->coverData, blob);

        const auto searched = services.bookService.searchAllBooks();
        QVERIFY2(searched.ok, qPrintable(searched.message));
        const auto appIt = std::find_if(searched.items.cbegin(), searched.items.cend(),
                                        [id](const Book &book) { return book.id == id; });
        QVERIFY(appIt != searched.items.cend());
        QCOMPARE(appIt->coverData, blob);

        QVERIFY(db->rollback());
    }

    void startupReconciliationMakesStockMatchActiveLoans()
    {
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        QVERIFY2(init.ok, qPrintable(init.message));
        auto *db = services.connection.database();
        QVERIFY(db && db->isOpen());
        // 启动迁移会重算 available = total - 未归还借阅数；不应再有任何漂移行。
        QSqlQuery drift(*db);
        QVERIFY2(drift.exec(QStringLiteral(
                     "SELECT b.id,b.total,b.available,"
                     "(SELECT COUNT(*) FROM loans l WHERE l.book_id=b.id AND l.returned=0) "
                     "FROM books b WHERE b.available <> GREATEST(0, LEAST(b.total, b.total - "
                     "(SELECT COUNT(*) FROM loans l2 WHERE l2.book_id=b.id AND l2.returned=0)))")),
                 qPrintable(drift.lastError().text()));
        QStringList bad;
        while (drift.next()) {
            bad << QStringLiteral("%1(total=%2,available=%3,active=%4)")
                       .arg(drift.value(0).toInt()).arg(drift.value(1).toInt())
                       .arg(drift.value(2).toInt()).arg(drift.value(3).toInt());
        }
        QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QStringLiteral("; "))));
    }

    void borrowAndReturnKeepStockInSync()
    {
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        QVERIFY2(init.ok, qPrintable(init.message));
        auto *db = services.connection.database();
        QVERIFY(db && db->isOpen());

        QSqlQuery pick(*db);
        QVERIFY2(pick.exec(QStringLiteral(
                     "SELECT b.id,b.total,b.available FROM books b "
                     "WHERE b.available>0 AND b.archived=0 ORDER BY b.id LIMIT 1")),
                 qPrintable(pick.lastError().text()));
        QVERIFY(pick.next());
        const int bookId = pick.value(0).toInt();
        const int total = pick.value(1).toInt();
        const int availableBefore = pick.value(2).toInt();
        QSqlQuery readerPick(*db);
        QVERIFY2(readerPick.exec(QStringLiteral(
                     "SELECT r.id FROM readers r JOIN users u ON u.id=r.id "
                     "WHERE u.enabled=1 AND u.blacklisted=0 ORDER BY r.id LIMIT 1")),
                 qPrintable(readerPick.lastError().text()));
        QVERIFY(readerPick.next());
        const int readerId = readerPick.value(0).toInt();
        QSqlQuery lastId(*db);
        QVERIFY(lastId.exec(QStringLiteral("SELECT COALESCE(MAX(id),0) FROM loans")));
        QVERIFY(lastId.next());
        const int lastLoanId = lastId.value(0).toInt();

        // 仓储内部自带事务，无法用外层事务回滚；用守卫保证任何断言失败都恢复现场。
        struct Restore {
            QSqlDatabase *database;
            int bookId;
            int available;
            int lastLoanId;
            ~Restore() {
                QSqlQuery query(*database);
                query.prepare(QStringLiteral("DELETE FROM loans WHERE id>?"));
                query.addBindValue(lastLoanId);
                query.exec();
                query.prepare(QStringLiteral("UPDATE books SET available=? WHERE id=?"));
                query.addBindValue(available);
                query.addBindValue(bookId);
                query.exec();
            }
        } restore{db, bookId, availableBefore, lastLoanId};

        const auto stockOf = [db](int id) {
            QSqlQuery query(*db);
            query.prepare(QStringLiteral("SELECT available FROM books WHERE id=?"));
            query.addBindValue(id);
            query.exec();
            query.next();
            return query.value(0).toInt();
        };
        const auto activeOf = [db](int id) {
            QSqlQuery query(*db);
            query.prepare(QStringLiteral(
                "SELECT COUNT(*) FROM loans WHERE book_id=? AND returned=0"));
            query.addBindValue(id);
            query.exec();
            query.next();
            return query.value(0).toInt();
        };
        const int activeBefore = activeOf(bookId);
        QCOMPARE(total - availableBefore, activeBefore);

        Loan created;
        const auto borrowed = services.loanRepository.borrow(
            readerId, bookId, QDate::currentDate(), 30, created);
        QVERIFY2(borrowed.ok, qPrintable(borrowed.message));
        QCOMPARE(stockOf(bookId), availableBefore - 1);
        QCOMPARE(total - stockOf(bookId), activeOf(bookId));

        Loan returned;
        int promoted = 0;
        const auto returnedResult = services.loanRepository.returnBook(
            readerId, bookId, QDate::currentDate(), returned, promoted);
        QVERIFY2(returnedResult.ok, qPrintable(returnedResult.message));
        QCOMPARE(stockOf(bookId), availableBefore);
        QCOMPARE(activeOf(bookId), activeBefore);
        QCOMPARE(total - stockOf(bookId), activeOf(bookId));
    }

    void newKindRoundTripsThroughMysql()
    {
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        QVERIFY2(init.ok, qPrintable(init.message));
        auto *db = services.connection.database();
        QVERIFY(db && db->isOpen());
        const QString code = QStringLiteral("ITEST-KIND");
        const QString name = QStringLiteral("集成测试分类");

        // 仓储自带事务并提交，无法用外层事务回滚；用守卫确保测试结束清掉现场。
        struct Restore {
            QSqlDatabase *database;
            ~Restore() {
                QSqlQuery query(*database);
                query.exec(QStringLiteral(
                    "DELETE FROM kinds WHERE code IN ('ITEST-KIND','ITEST-OTHER','ITEST-RACE') "
                    "OR name IN ('集成测试分类','并发测试分类')"));
            }
        } restore{db};

        Session librarian;
        librarian.authenticated = true;
        librarian.userId = 10001;
        librarian.role = WorkerRole::Librarian;
        Kind candidate;
        candidate.code = code;
        candidate.name = name;

        const auto created = services.bookService.saveKind(librarian, candidate);
        QVERIFY2(created.ok, qPrintable(created.message));
        const auto kinds = services.bookService.queryKinds(false);
        QVERIFY(kinds.ok);
        const auto it = std::find_if(kinds.items.cbegin(), kinds.items.cend(),
                                     [&code](const Kind &kind) { return kind.code == code; });
        QVERIFY(it != kinds.items.cend());
        QVERIFY(it->id > 0);
        QVERIFY(it->enabled);
        QCOMPARE(services.bookService.findKindByName(name)->id, it->id);

        // 重复名称必须给出明确中文原因，而不是抛 MySQL 原生错误或静默失败。
        Kind duplicate = candidate;
        duplicate.code = QStringLiteral("ITEST-OTHER");
        const auto rejected = services.bookService.saveKind(librarian, duplicate);
        QVERIFY(!rejected.ok);
        QVERIFY2(rejected.message.contains(name), qPrintable(rejected.message));

        // 并发场景下编号撞车时，仓储在版本行锁保护的事务内重新分配编号。
        Kind colliding;
        colliding.id = it->id;
        colliding.code = QStringLiteral("ITEST-RACE");
        colliding.name = QStringLiteral("并发测试分类");
        QSqlQuery guard(*db);
        guard.prepare(QStringLiteral("DELETE FROM kinds WHERE code=?"));
        guard.addBindValue(colliding.code);
        QVERIFY(guard.exec());
        QVERIFY2(services.kindRepository.save(colliding, QString(), nullptr).ok,
                 "duplicate id should be reallocated inside the transaction");
        QSqlQuery inserted(*db);
        inserted.prepare(QStringLiteral("SELECT id,name FROM kinds WHERE code=?"));
        inserted.addBindValue(colliding.code);
        QVERIFY(inserted.exec());
        QVERIFY(inserted.next());
        QVERIFY(inserted.value(0).toInt() > it->id);
    }

    void newKindIsVisibleToEveryPresentationQuery()
    {
        // 回归：馆员新增分类后，分类管理表格、目录筛选、图书管理筛选/新增图书下拉
        // 分别调用 queryKinds(false)/queryKinds(true)/validate，必须都能看到新分类。
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        QVERIFY2(init.ok, qPrintable(init.message));
        auto *db = services.connection.database();
        QVERIFY(db && db->isOpen());

        QSqlQuery dump(*db);
        QVERIFY2(dump.exec(QStringLiteral(
                     "SELECT id,code,name,enabled FROM kinds ORDER BY id")),
                 qPrintable(dump.lastError().text()));
        qInfo() << "kinds table at diagnostic start:";
        while (dump.next()) {
            qInfo() << "  " << dump.value(0).toInt() << dump.value(1).toString()
                    << dump.value(2).toString() << dump.value(3).toBool();
        }
        dump.finish();


        const QString code = QStringLiteral("ITEST-VISIBLE");
        const QString name = QStringLiteral("可见性测试分类");
        struct Restore {
            QSqlDatabase *database;
            ~Restore() {
                QSqlQuery query(*database);
                query.exec(QStringLiteral("DELETE FROM kinds WHERE code='ITEST-VISIBLE'"));
            }
        } restore{db};

        Session librarian;
        librarian.authenticated = true;
        librarian.userId = 10001;
        librarian.role = WorkerRole::Librarian;
        Kind candidate;
        candidate.code = code;
        candidate.name = name;
        const auto created = services.bookService.saveKind(librarian, candidate);
        QVERIFY2(created.ok, qPrintable(created.message));

        const auto all = services.bookService.queryKinds(false);   // 分类管理 / 图书管理筛选
        const auto enabled = services.bookService.queryKinds(true); // 图书目录筛选
        QVERIFY(all.ok && enabled.ok);
        auto contains = [&name](const QueryResult<Kind> &result) {
            return std::any_of(result.items.cbegin(), result.items.cend(),
                               [&name](const Kind &kind) { return kind.name == name; });
        };
        QVERIFY(contains(all));
        QVERIFY(contains(enabled));
        QVERIFY(services.bookService.findKindByName(name).has_value());

        // 应用层 validate 必须允许新分类用于新增图书，否则新增图书下拉选了也保存不了。
        Book book;
        book.title = QStringLiteral("可见性测试图书");
        book.author = QStringLiteral("测试");
        book.category = name;
        book.total = 1;
        const auto checked = services.bookService.addBook(librarian, book);
        QVERIFY2(checked.ok, qPrintable(checked.message));
        struct DropBook {
            QSqlDatabase *database;
            ~DropBook() {
                QSqlQuery query(*database);
                query.exec(QStringLiteral("DELETE FROM books WHERE title='可见性测试图书'"));
            }
        } drop{db};
        Q_UNUSED(drop);
    }

    void historicalStockDriftIsHealedByReconciliation()
    {
        Infrastructure::ApplicationServices services;
        const auto init = services.initialize();
        QVERIFY2(init.ok, qPrintable(init.message));
        auto *db = services.connection.database();
        QVERIFY(db && db->isOpen());
        QVERIFY(db->transaction());

        QSqlQuery pick(*db);
        QVERIFY(pick.exec(QStringLiteral("SELECT id FROM books ORDER BY id LIMIT 1")));
        QVERIFY(pick.next());
        const int bookId = pick.value(0).toInt();
        QSqlQuery drift(*db);
        drift.prepare(QStringLiteral("UPDATE books SET available=GREATEST(0,available-1) WHERE id=?"));
        drift.addBindValue(bookId);
        QVERIFY2(drift.exec(), qPrintable(drift.lastError().text()));

        QSqlQuery fix(*db);
        QVERIFY2(fix.exec(QStringLiteral(
                     "UPDATE books b LEFT JOIN "
                     "(SELECT book_id, COUNT(*) AS active FROM loans WHERE returned=0 GROUP BY book_id) l "
                     "ON l.book_id=b.id "
                     "SET b.available = GREATEST(0, LEAST(b.total, b.total - COALESCE(l.active,0))) "
                     "WHERE b.available <> GREATEST(0, LEAST(b.total, b.total - COALESCE(l.active,0)))")),
                 qPrintable(fix.lastError().text()));
        QVERIFY(fix.numRowsAffected() >= 1);
        QSqlQuery check(*db);
        check.prepare(QStringLiteral(
            "SELECT total,available,(SELECT COUNT(*) FROM loans WHERE book_id=? AND returned=0) "
            "FROM books WHERE id=?"));
        check.addBindValue(bookId);
        check.addBindValue(bookId);
        QVERIFY(check.exec());
        QVERIFY(check.next());
        QCOMPARE(check.value(0).toInt() - check.value(1).toInt(), check.value(2).toInt());
        QVERIFY(db->rollback());
    }
};

QTEST_GUILESS_MAIN(MysqlConnectionTest)
#include "mysql_connection_test.moc"
