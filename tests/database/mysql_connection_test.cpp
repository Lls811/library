#include <QtTest>

#include "include/database/librarydatabase.h"

#include <algorithm>

class MysqlConnectionTest : public QObject
{
    Q_OBJECT

private slots:
    void opensDatabaseAndLoadsImportedSampleData()
    {
        LibraryDatabase database;
        QVERIFY2(database.open(), qPrintable(database.lastError()));

        QList<Book> books;
        QList<Reader> readers;
        QList<Loan> loans;
        QList<Reservation> reservations;
        QList<Library::Kind> kinds;
        int nextBookId = 0;
        int nextReaderId = 0;
        QVERIFY2(database.load(books, readers, loans, reservations, kinds, nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        const auto findBook = [&books](int id) {
            return std::find_if(books.cbegin(), books.cend(),
                                [id](const Book &book) { return book.id == id; });
        };
        QVERIFY(findBook(1001) != books.cend());
        QVERIFY(findBook(1002) != books.cend());
        QVERIFY(findBook(1003) != books.cend());
        QVERIFY(!findBook(1001)->archived);
        QVERIFY(readers.size() >= 3);
        QVERIFY(loans.size() >= 2);
        QVERIFY(!kinds.isEmpty());

        QList<Library::Worker> workers;
        int nextWorkerId = 0;
        QVERIFY2(database.loadUserAccounts(readers, workers, nextWorkerId),
                 qPrintable(database.lastError()));
        const auto admin = std::find_if(workers.cbegin(), workers.cend(),
                                        [](const Library::Worker &worker) {
                                            return worker.username == QStringLiteral("admin");
                                        });
        const auto reader = std::find_if(readers.cbegin(), readers.cend(),
                                         [](const Reader &item) {
                                             return item.id == 2;
                                         });
        QVERIFY(admin != workers.cend());
        QVERIFY(reader != readers.cend());
        QCOMPARE(reader->username, QStringLiteral("reader"));
        QCOMPARE(admin->passwordSalt.size(), 16);
        QCOMPARE(admin->passwordHash.size(), 32);
        QCOMPARE(reader->passwordSalt.size(), 16);
        QCOMPARE(reader->passwordHash.size(), 32);
        QVERIFY2(database.save(books, readers, loans, reservations, kinds), qPrintable(database.lastError()));
    }
};

QTEST_GUILESS_MAIN(MysqlConnectionTest)
#include "mysql_connection_test.moc"
