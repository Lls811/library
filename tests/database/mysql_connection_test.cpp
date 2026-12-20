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
        QVERIFY2(database.saveAll(books, readers, loans, reservations, kinds, workers),
                 qPrintable(database.lastError()));
    }

    void businessSaveRollsBackEarlierWritesWhenLaterWriteFails()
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
        QVERIFY2(database.load(books, readers, loans, reservations, kinds,
                               nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        QVERIFY(!books.isEmpty());
        QVERIFY(!readers.isEmpty());
        QVERIFY(!kinds.isEmpty());
        const QString originalTitle = books.first().title;

        books.first().title = QStringLiteral("transaction rollback probe");
        Loan invalidLoan;
        invalidLoan.readerId = readers.first().id;
        invalidLoan.bookId = 0;
        invalidLoan.borrowDate = QDate::currentDate().addDays(-2);
        invalidLoan.dueDate = QDate::currentDate().addDays(28);
        loans.append(invalidLoan);

        QVERIFY(!database.save(books, readers, loans, reservations, kinds));
        QVERIFY(!database.lastError().isEmpty());

        QList<Book> reloadedBooks;
        QList<Reader> reloadedReaders;
        QList<Loan> reloadedLoans;
        QList<Reservation> reloadedReservations;
        QList<Library::Kind> reloadedKinds;
        QVERIFY2(database.load(reloadedBooks, reloadedReaders, reloadedLoans,
                               reloadedReservations, reloadedKinds,
                               nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        QCOMPARE(reloadedBooks.first().title, originalTitle);
    }

    void saveAllRollsBackBusinessChangesWhenAccountSaveFails()
    {
        LibraryDatabase database;
        QVERIFY2(database.open(), qPrintable(database.lastError()));

        QList<Book> books;
        QList<Reader> readers;
        QList<Loan> loans;
        QList<Reservation> reservations;
        QList<Library::Kind> kinds;
        QList<Library::Worker> workers;
        int nextBookId = 0;
        int nextReaderId = 0;
        int nextWorkerId = 0;
        QVERIFY2(database.load(books, readers, loans, reservations, kinds,
                               nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        QVERIFY2(database.loadUserAccounts(readers, workers, nextWorkerId),
                 qPrintable(database.lastError()));
        QVERIFY(!books.isEmpty());
        QVERIFY(!workers.isEmpty());
        const QString originalTitle = books.first().title;
        const QString originalUsername = workers.first().username;
        books.first().title = QStringLiteral("atomic save rollback probe");
        workers.first().username.clear();

        QVERIFY(!database.saveAll(books, readers, loans, reservations, kinds, workers));
        QVERIFY(!database.lastError().isEmpty());

        QList<Book> reloadedBooks;
        QList<Reader> reloadedReaders;
        QList<Loan> reloadedLoans;
        QList<Reservation> reloadedReservations;
        QList<Library::Kind> reloadedKinds;
        QList<Library::Worker> reloadedWorkers;
        QVERIFY2(database.load(reloadedBooks, reloadedReaders, reloadedLoans,
                               reloadedReservations, reloadedKinds,
                               nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        QVERIFY2(database.loadUserAccounts(reloadedReaders, reloadedWorkers, nextWorkerId),
                 qPrintable(database.lastError()));
        QCOMPARE(reloadedBooks.first().title, originalTitle);
        QCOMPARE(reloadedWorkers.first().username, originalUsername);
    }

    void teamFourDataRoundTripsThroughSharedDatabase()
    {
        LibraryDatabase database;
        QVERIFY2(database.open(), qPrintable(database.lastError()));

        DataRevisions before;
        QVERIFY2(database.loadDataRevisions(before), qPrintable(database.lastError()));
        Library::SystemInformation originalSettings;
        bool settingsFound = false;
        QVERIFY2(database.loadSystemInformation(originalSettings, settingsFound),
                 qPrintable(database.lastError()));
        if (!settingsFound) {
            originalSettings = Library::SystemInformation{};
        }
        auto testSettings = originalSettings;
        testSettings.libraryName = QStringLiteral("database persistence test");
        QVERIFY2(database.saveSystemInformation(testSettings), qPrintable(database.lastError()));
        DataRevisions afterSettings;
        QVERIFY2(database.loadDataRevisions(afterSettings), qPrintable(database.lastError()));
        QVERIFY(afterSettings.settings > before.settings);

        Library::SystemInformation reloadedSettings;
        QVERIFY2(database.loadSystemInformation(reloadedSettings, settingsFound),
                 qPrintable(database.lastError()));
        QVERIFY(settingsFound);
        QCOMPARE(reloadedSettings.libraryName, testSettings.libraryName);
        QVERIFY2(database.saveSystemInformation(originalSettings), qPrintable(database.lastError()));

        Library::NoticeRecord notice;
        notice.title = QStringLiteral("Persistence integration test");
        notice.content = QStringLiteral("temporary notice");
        notice.createdAt = QDateTime::currentDateTime();
        QVERIFY2(database.insertNotice(notice), qPrintable(database.lastError()));
        DataRevisions afterNotice;
        QVERIFY2(database.loadDataRevisions(afterNotice), qPrintable(database.lastError()));
        QVERIFY(afterNotice.notices > afterSettings.notices);
        QVERIFY(notice.id > 0);
        QList<Library::NoticeRecord> notices;
        QVERIFY2(database.loadNotices(notices), qPrintable(database.lastError()));
        const auto storedNotice = std::find_if(
            notices.cbegin(), notices.cend(),
            [&notice](const Library::NoticeRecord &item) { return item.id == notice.id; });
        QVERIFY(storedNotice != notices.cend());
        QCOMPARE(storedNotice->content, notice.content);
        auto updatedNotice = notice;
        updatedNotice.title = QStringLiteral("Updated persistence integration test");
        QVERIFY2(database.updateNotice(updatedNotice), qPrintable(database.lastError()));
        QVERIFY2(database.setNoticePublished(notice.id, false), qPrintable(database.lastError()));
        QVERIFY2(database.loadNotices(notices), qPrintable(database.lastError()));
        const auto persistedUpdate = std::find_if(
            notices.cbegin(), notices.cend(),
            [&notice](const Library::NoticeRecord &item) { return item.id == notice.id; });
        QVERIFY(persistedUpdate != notices.cend());
        QCOMPARE(persistedUpdate->title, updatedNotice.title);
        QVERIFY(!persistedUpdate->published);
        QVERIFY2(database.removeNotice(notice.id), qPrintable(database.lastError()));

        Library::AuditRecord record;
        record.operatorName = QStringLiteral("persistence-test");
        record.action = QStringLiteral("integration-test");
        record.detail = QStringLiteral("temporary audit row");
        record.time = QDateTime::currentDateTime();
        qint64 auditId = 0;
        QVERIFY2(database.appendAuditRecord(record, auditId), qPrintable(database.lastError()));
        DataRevisions afterAudit;
        QVERIFY2(database.loadDataRevisions(afterAudit), qPrintable(database.lastError()));
        QVERIFY(afterAudit.audit > afterNotice.audit);
        QVERIFY(auditId > 0);
        QList<Library::AuditRecord> auditRecords;
        QVERIFY2(database.loadAuditRecords(auditRecords), qPrintable(database.lastError()));
        const auto storedAudit = std::find_if(
            auditRecords.cbegin(), auditRecords.cend(),
            [&record](const Library::AuditRecord &item) {
                return item.detail == record.detail;
            });
        QVERIFY(storedAudit != auditRecords.cend());
        QVERIFY2(database.removeAuditRecord(auditId), qPrintable(database.lastError()));
    }

    void staleClientSnapshotIsRejectedAndRevisionCanBePolled()
    {
        LibraryDatabase firstClient;
        LibraryDatabase secondClient;
        QVERIFY2(firstClient.open(), qPrintable(firstClient.lastError()));
        QVERIFY2(secondClient.open(), qPrintable(secondClient.lastError()));

        QList<Book> firstBooks;
        QList<Reader> firstReaders;
        QList<Loan> firstLoans;
        QList<Reservation> firstReservations;
        QList<Library::Kind> firstKinds;
        QList<Library::Worker> firstWorkers;
        int nextBookId = 0;
        int nextReaderId = 0;
        int nextWorkerId = 0;
        QVERIFY2(firstClient.load(firstBooks, firstReaders, firstLoans, firstReservations,
                                  firstKinds, nextBookId, nextReaderId),
                 qPrintable(firstClient.lastError()));
        QVERIFY2(firstClient.loadUserAccounts(firstReaders, firstWorkers, nextWorkerId),
                 qPrintable(firstClient.lastError()));

        QList<Book> secondBooks;
        QList<Reader> secondReaders;
        QList<Loan> secondLoans;
        QList<Reservation> secondReservations;
        QList<Library::Kind> secondKinds;
        QList<Library::Worker> secondWorkers;
        QVERIFY2(secondClient.load(secondBooks, secondReaders, secondLoans, secondReservations,
                                   secondKinds, nextBookId, nextReaderId),
                 qPrintable(secondClient.lastError()));
        QVERIFY2(secondClient.loadUserAccounts(secondReaders, secondWorkers, nextWorkerId),
                 qPrintable(secondClient.lastError()));
        QVERIFY(firstBooks.size() >= 2);
        QVERIFY(secondBooks.size() >= 2);
        const int changedBookId = firstBooks.first().id;
        const QString originalTitle = firstBooks.first().title;

        DataRevisions before;
        QVERIFY2(secondClient.loadDataRevisions(before), qPrintable(secondClient.lastError()));
        firstBooks.first().title = QStringLiteral("concurrent update probe");
        QVERIFY2(firstClient.saveAll(firstBooks, firstReaders, firstLoans, firstReservations,
                                     firstKinds, firstWorkers),
                 qPrintable(firstClient.lastError()));

        DataRevisions after;
        QVERIFY2(secondClient.loadDataRevisions(after), qPrintable(secondClient.lastError()));
        QVERIFY(after.core > before.core);
        secondBooks[1].title = QStringLiteral("stale snapshot must not overwrite");
        QVERIFY(!secondClient.saveAll(secondBooks, secondReaders, secondLoans,
                                      secondReservations, secondKinds, secondWorkers));
        QVERIFY(secondClient.lastSaveWasConflict());

        QVERIFY2(firstClient.load(firstBooks, firstReaders, firstLoans, firstReservations,
                                  firstKinds, nextBookId, nextReaderId),
                 qPrintable(firstClient.lastError()));
        QVERIFY2(firstClient.loadUserAccounts(firstReaders, firstWorkers, nextWorkerId),
                 qPrintable(firstClient.lastError()));
        const auto changedBook = std::find_if(
            firstBooks.begin(), firstBooks.end(),
            [changedBookId](const Book &book) { return book.id == changedBookId; });
        QVERIFY(changedBook != firstBooks.end());
        QCOMPARE(changedBook->title, QStringLiteral("concurrent update probe"));
        changedBook->title = originalTitle;
        QVERIFY2(firstClient.saveAll(firstBooks, firstReaders, firstLoans, firstReservations,
                                     firstKinds, firstWorkers),
                 qPrintable(firstClient.lastError()));
    }

    void circulationCommandsAreTransactionalAcrossClients()
    {
        LibraryDatabase firstClient;
        LibraryDatabase secondClient;
        QVERIFY2(firstClient.open(), qPrintable(firstClient.lastError()));
        QVERIFY2(secondClient.open(), qPrintable(secondClient.lastError()));

        QList<Book> books;
        QList<Reader> readers;
        QList<Loan> loans;
        QList<Reservation> reservations;
        QList<Library::Kind> kinds;
        int nextBookId = 0;
        int nextReaderId = 0;
        QVERIFY2(firstClient.load(books, readers, loans, reservations, kinds,
                                  nextBookId, nextReaderId),
                 qPrintable(firstClient.lastError()));
        int readerId = 0;
        int bookId = 0;
        int originalAvailable = 0;
        for (const auto &book : books) {
            if (book.archived || book.available <= 0) {
                continue;
            }
            const bool hasReadyReservation = std::any_of(
                reservations.cbegin(), reservations.cend(),
                [&book](const Reservation &reservation) {
                    return reservation.bookId == book.id
                           && reservation.state == ReservationState::Ready;
                });
            if (hasReadyReservation) {
                continue;
            }
            for (const auto &reader : readers) {
                const bool alreadyBorrowed = std::any_of(
                    loans.cbegin(), loans.cend(),
                    [&book, &reader](const Loan &loan) {
                        return loan.bookId == book.id && loan.readerId == reader.id
                               && (!loan.returned
                                   || loan.borrowDate == QDate::currentDate());
                    });
                if (!reader.enabled || reader.blacklisted || alreadyBorrowed) {
                    continue;
                }
                readerId = reader.id;
                bookId = book.id;
                originalAvailable = book.available;
                break;
            }
            if (readerId > 0) {
                break;
            }
        }
        QVERIFY(readerId > 0);
        QVERIFY(bookId > 0);

        Loan borrowedLoan;
        const auto borrow = firstClient.borrowBook(readerId, bookId, QDate::currentDate(),
                                                   30, borrowedLoan);
        QVERIFY2(borrow.ok, qPrintable(borrow.message));
        const auto duplicateBorrow = secondClient.borrowBook(
            readerId, bookId, QDate::currentDate(), 30, borrowedLoan);
        QVERIFY(!duplicateBorrow.ok);

        Loan renewedLoan;
        const auto renew = firstClient.renewBook(readerId, bookId, QDate::currentDate(),
                                                 30, 1, renewedLoan);
        QVERIFY2(renew.ok, qPrintable(renew.message));
        QCOMPARE(renewedLoan.renewCount, 1);

        Loan returnedLoan;
        int promoted = 0;
        const auto returned = firstClient.returnBook(readerId, bookId, QDate::currentDate(),
                                                     returnedLoan, promoted);
        QVERIFY2(returned.ok, qPrintable(returned.message));
        const auto duplicateReturn = secondClient.returnBook(
            readerId, bookId, QDate::currentDate(), returnedLoan, promoted);
        QVERIFY(!duplicateReturn.ok);

        QList<Book> reloadedBooks;
        QList<Reader> reloadedReaders;
        QList<Loan> reloadedLoans;
        QList<Reservation> reloadedReservations;
        QList<Library::Kind> reloadedKinds;
        QVERIFY2(firstClient.load(reloadedBooks, reloadedReaders, reloadedLoans,
                                  reloadedReservations, reloadedKinds,
                                  nextBookId, nextReaderId),
                 qPrintable(firstClient.lastError()));
        const auto storedBook = std::find_if(
            reloadedBooks.cbegin(), reloadedBooks.cend(),
            [bookId](const Book &book) { return book.id == bookId; });
        QVERIFY(storedBook != reloadedBooks.cend());
        QCOMPARE(storedBook->available, originalAvailable);
        const auto storedLoan = std::find_if(
            reloadedLoans.cbegin(), reloadedLoans.cend(),
            [readerId, bookId](const Loan &loan) {
                return loan.readerId == readerId && loan.bookId == bookId
                       && loan.borrowDate == QDate::currentDate();
            });
        QVERIFY(storedLoan != reloadedLoans.cend());
        QVERIFY(storedLoan->returned);
        QCOMPARE(storedLoan->renewCount, 1);
    }

    void catalogAndAccountWritesUpdateOnlyTheirTargetRecord()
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
        QVERIFY2(database.load(books, readers, loans, reservations, kinds,
                               nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        QList<Library::Worker> workers;
        int nextWorkerId = 0;
        QVERIFY2(database.loadUserAccounts(readers, workers, nextWorkerId),
                 qPrintable(database.lastError()));
        QVERIFY(books.size() >= 2);

        const Book originalBook = books.first();
        const QString secondBookTitle = books.at(1).title;
        LibraryDatabase staleClient;
        QVERIFY2(staleClient.open(), qPrintable(staleClient.lastError()));
        QList<Book> staleBooks;
        QList<Reader> staleReaders;
        QList<Loan> staleLoans;
        QList<Reservation> staleReservations;
        QList<Library::Kind> staleKinds;
        QVERIFY2(staleClient.load(staleBooks, staleReaders, staleLoans,
                                  staleReservations, staleKinds,
                                  nextBookId, nextReaderId),
                 qPrintable(staleClient.lastError()));
        Book updatedBook = originalBook;
        updatedBook.title = QStringLiteral("single-record transaction probe");
        auto bookSave = database.saveBookRecord(updatedBook, false, &originalBook);
        QVERIFY2(bookSave.ok, qPrintable(bookSave.message));
        Book staleUpdate = staleBooks.first();
        staleUpdate.title = QStringLiteral("stale book update must be rejected");
        const auto staleSave = database.saveBookRecord(staleUpdate, false, &staleBooks.first());
        QVERIFY(!staleSave.ok);
        QVERIFY(staleSave.message.contains(QStringLiteral("其他客户端修改")));
        const auto staleDelete = database.removeBookRecord(staleBooks.first());
        QVERIFY(!staleDelete.ok);
        QVERIFY(staleDelete.message.contains(QStringLiteral("其他客户端修改")));

        QList<Book> afterBookWrite;
        QList<Reader> loadedReaders;
        QList<Loan> loadedLoans;
        QList<Reservation> loadedReservations;
        QList<Library::Kind> loadedKinds;
        QVERIFY2(database.load(afterBookWrite, loadedReaders, loadedLoans, loadedReservations,
                               loadedKinds, nextBookId, nextReaderId),
                 qPrintable(database.lastError()));
        QCOMPARE(afterBookWrite.first().title, updatedBook.title);
        QCOMPARE(afterBookWrite.at(1).title, secondBookTitle);
        bookSave = database.saveBookRecord(originalBook, false, &updatedBook);
        QVERIFY2(bookSave.ok, qPrintable(bookSave.message));

        auto reader = std::find_if(readers.begin(), readers.end(),
                                   [](const Reader &item) { return !item.username.isEmpty(); });
        QVERIFY(reader != readers.end());
        const Reader originalReader = *reader;
        auto updatedReader = originalReader;
        updatedReader.phone = QStringLiteral("single-record-test");
        QVERIFY2(database.saveReaderAccount(updatedReader, false, &originalReader).ok,
                 "Reader account save failed");
        QVERIFY2(database.saveReaderAccount(originalReader, false, &updatedReader).ok,
                 "Reader account restore failed");

        QVERIFY(!workers.isEmpty());
        const auto originalWorker = workers.first();
        auto updatedWorker = originalWorker;
        updatedWorker.name += QStringLiteral(" test");
        auto workerResult = database.saveWorkerAccount(updatedWorker, false, &originalWorker);
        QVERIFY2(workerResult.ok, qPrintable(workerResult.message));
        workerResult = database.saveWorkerAccount(originalWorker, false, &updatedWorker);
        QVERIFY2(workerResult.ok, qPrintable(workerResult.message));
    }
};

QTEST_GUILESS_MAIN(MysqlConnectionTest)
#include "mysql_connection_test.moc"
