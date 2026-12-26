#include <QtTest>

#include "application/AuthApplicationService.h"
#include "application/LoanApplicationService.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Application;

class FakeInformation : public IInformationService
{
public:
    SystemInformation config;
    SystemInformation information() const override { return config; }
    OperationResult updateInformation(const Session &, const SystemInformation &) override { return OperationResult::failure({}); }
};

class LoanApplicationServiceTest : public QObject
{
    Q_OBJECT

    struct Fixture {
        InMemoryStore store;
        FakeInformation information;
        AuthApplicationService auth{store};
        LoanApplicationService service{store, store, store, store, auth, &information};
        Session librarian;
        Session reader;
        Fixture()
        {
            librarian.authenticated = true;
            librarian.userId = 10001;
            librarian.username = QStringLiteral("librarian");
            librarian.role = WorkerRole::Librarian;
            reader.authenticated = true;
            reader.userId = 1;
            reader.username = QStringLiteral("reader");
            reader.role = WorkerRole::Reader;
            store.books.append({1001, QStringLiteral("软件工程导论"), QStringLiteral("张海藩"), QStringLiteral("计算机"), 3, 2});
            store.books.append({1002, QStringLiteral("C++ Primer"), QStringLiteral("Stanley Lippman"), QStringLiteral("计算机"), 1, 0});
            Book archived{1003, QStringLiteral("已下架图书"), {}, QStringLiteral("文学"), 1, 1}; archived.archived = true; store.books.append(archived);
            store.readers.append({1, QStringLiteral("张三"), QStringLiteral("本科生"), QStringLiteral("138")});
            Reader blacklisted{2, {}, {}, {}}; blacklisted.blacklisted = true; store.readers.append(blacklisted);
            Reader disabled{3, {}, {}, {}}; disabled.enabled = false; store.readers.append(disabled);
            store.readers.append({4, QStringLiteral("赵六"), {}, {}});
            store.readers.append({5, QStringLiteral("孙七"), {}, {}});
            store.loans.append({4, 1002, QDate(2026,2,20), QDate(2026,3,22), {}, false, 0});
            service.setToday(QDate(2026,3,10));
            information.config.loanDays = 30;
            information.config.maxRenewals = 1;
            information.config.overdueFineCentsPerDay = 50;
        }
    };

private slots:
    void borrowDecrementsStockAndRejectsInvalidRequests()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(f.librarian, 1, 1001).ok);
        QCOMPARE(f.store.books.first().available, 1);
        QVERIFY(!f.service.borrowBook(f.librarian, 1, 1001).ok);
        QVERIFY(!f.service.borrowBook(f.librarian, 2, 1001).ok);
        QVERIFY(!f.service.borrowBook(f.librarian, 3, 1001).ok);
        QVERIFY(!f.service.borrowBook(f.librarian, 1, 1003).ok);
    }

    void returnRestoresStockAndPromotesReservation()
    {
        Fixture f;
        QVERIFY(f.service.reserveBook(f.librarian, 1, 1002).ok);
        QCOMPARE(f.store.reservations.first().state, ReservationState::Waiting);
        const auto result = f.service.returnBook(f.librarian, 4, 1002);
        QVERIFY(result.ok);
        QVERIFY(result.message.contains(QStringLiteral("1")));
        QCOMPARE(f.store.reservations.first().state, ReservationState::Ready);
        QCOMPARE(f.store.books.at(1).available, 1);
        QVERIFY(f.service.borrowBook(f.librarian, 1, 1002).ok);
        QCOMPARE(f.store.reservations.first().state, ReservationState::Fulfilled);
    }

    void renewalAndRulesAreEnforced()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(f.librarian, 1, 1001).ok);
        const auto before = f.store.loans.last().dueDate;
        QVERIFY(f.service.renewBook(f.librarian, 1, 1001).ok);
        QCOMPARE(f.store.loans.last().dueDate, before.addDays(30));
        QVERIFY(!f.service.renewBook(f.librarian, 1, 1001).ok);
        QVERIFY(f.service.reserveBook(f.librarian, 1, 1002).ok);
        QVERIFY(!f.service.borrowBook(f.librarian, 5, 1002).ok); // reserved copy belongs to reader 1
    }

    void cancelReadyReservationPromotesNextWaiter()
    {
        Fixture f;
        QVERIFY(f.service.reserveBook(f.librarian, 1, 1002).ok);
        QVERIFY(f.service.reserveBook(f.librarian, 5, 1002).ok);
        QVERIFY(f.service.returnBook(f.librarian, 4, 1002).ok);
        const int firstId = f.store.reservations.first().id;
        QVERIFY(f.service.cancelReservation(f.librarian, firstId).ok);
        QCOMPARE(f.store.reservations.at(0).state, ReservationState::Cancelled);
        QCOMPARE(f.store.reservations.at(1).state, ReservationState::Ready);
    }

    void overdueRulesAndSearch()
    {
        Fixture f;
        const auto rows = f.service.searchLoans(f.librarian, {});
        QVERIFY(rows.ok);
        QVERIFY(!rows.items.isEmpty());
        const Loan overdue{1, 1001, QDate(2026,1,1), QDate(2026,2,28), {}, false, 0};
        QVERIFY(f.service.isOverdue(overdue));
        QCOMPARE(f.service.overdueDays(overdue), 10);
        QCOMPARE(f.service.fineCents(overdue), 500);
        BorrowQuery query; query.readerId = 4; query.status = 1;
        QCOMPARE(f.service.searchLoans(f.librarian, query).size(), 1);
    }
    void currentLoansQueryShowsOnlyUnreturnedIncludingOverdue()
    {
        Fixture f;
        f.store.loans.append({1, 1001, QDate(2026,1,1), QDate(2026,2,28), {}, false, 0});
        f.store.loans.append({1, 1002, QDate(2026,2,1), QDate(2026,3,1), QDate(2026,3,2), true, 0});

        BorrowQuery current; current.status = BorrowQuery::CurrentLoans;
        const auto rows = f.service.searchLoans(f.reader, current);
        QVERIFY(rows.ok);
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.items.first().loan.bookId, 1001);
        QVERIFY(rows.items.first().overdue);

        QCOMPARE(f.service.searchLoans(f.reader, BorrowQuery{}).size(), 2);
        BorrowQuery returned; returned.status = 3;
        QCOMPARE(f.service.searchLoans(f.reader, returned).size(), 1);
    }

    void borrowAndReturnAreImmediatelyVisibleThroughSearchLoans()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(f.reader, 1, 1001).ok);
        BorrowQuery current; current.status = BorrowQuery::CurrentLoans;
        QCOMPARE(f.service.searchLoans(f.reader, current).size(), 1);
        QCOMPARE(f.service.searchLoans(f.reader, current).items.first().loan.bookId, 1001);

        QVERIFY(f.service.returnBook(f.reader, 1, 1001).ok);
        QCOMPARE(f.service.searchLoans(f.reader, current).size(), 0);
        BorrowQuery returned; returned.status = 3;
        const auto history = f.service.searchLoans(f.reader, returned);
        QCOMPARE(history.size(), 1);
        QVERIFY(history.items.first().loan.returned);
    }

};

QTEST_GUILESS_MAIN(LoanApplicationServiceTest)
#include "borrow_service_test.moc"
