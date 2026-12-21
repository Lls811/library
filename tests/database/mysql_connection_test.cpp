#include <QtTest>

#include "infrastructure/ApplicationServices.h"
#include "common/DataRevisions.h"
#include "infrastructure/mysql/DataRevisionReader.h"

using namespace Library;

class MysqlConnectionTest : public QObject
{
    Q_OBJECT
private slots:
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
};

QTEST_GUILESS_MAIN(MysqlConnectionTest)
#include "mysql_connection_test.moc"
