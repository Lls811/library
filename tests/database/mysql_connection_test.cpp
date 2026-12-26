#include <QtTest>

#include "infrastructure/ApplicationServices.h"
#include "common/DataRevisions.h"
#include "infrastructure/mysql/DataRevisionReader.h"

#include <QCoreApplication>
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
};

QTEST_GUILESS_MAIN(MysqlConnectionTest)
#include "mysql_connection_test.moc"
