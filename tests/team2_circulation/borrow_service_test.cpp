#include <QtTest>

#include "include/team2_circulation/borrowservice.h"

using namespace Library;
using namespace Library::Team2;

namespace {

// 假的系统设置：只提供借阅规则，避免测试依赖 QSettings。
class FakeInformation : public IInformationService
{
public:
    SystemInformation config;

    SystemInformation information() const override { return config; }

    OperationResult updateInformation(const SystemInformation &) override
    {
        return OperationResult::failure(QStringLiteral("测试实现不支持修改"));
    }
};

// 每个用例一份干净的内存数据，日期固定为 2026-03-10，保证结果可重复。
struct Fixture {
    QList<Book> books;
    QList<Loan> loans;
    QList<Reservation> reservations;
    QList<Reader> readers;
    FakeInformation information;
    BorrowService service{books, loans, reservations, readers, &information};
    const QDate today = QDate(2026, 3, 10);

    Fixture()
    {
        books.append({1001, QStringLiteral("软件工程导论"), QStringLiteral("张海藩"),
                      QStringLiteral("计算机"), 3, 2});
        books.append({1002, QStringLiteral("C++ Primer"), QStringLiteral("Stanley Lippman"),
                      QStringLiteral("计算机"), 1, 0});
        Book archived{1003, QStringLiteral("已下架图书"), QStringLiteral("佚名"),
                      QStringLiteral("文学"), 1, 1};
        archived.archived = true;
        books.append(archived);

        readers.append({1, QStringLiteral("张三"), QStringLiteral("本科生"),
                        QStringLiteral("13800000001")});
        Reader blacklisted{2, QStringLiteral("李四"), QStringLiteral("研究生"), {}};
        blacklisted.blacklisted = true;
        readers.append(blacklisted);
        Reader disabled{3, QStringLiteral("王老师"), QStringLiteral("教师"), {}};
        disabled.enabled = false;
        readers.append(disabled);
        readers.append({4, QStringLiteral("赵六"), QStringLiteral("本科生"), {}});
        readers.append({5, QStringLiteral("孙七"), QStringLiteral("研究生"), {}});

        // 1002 只有 1 册且已借出，用于验证“无库存”“归还后晋升预约”。
        loans.append({4, 1002, QDate(2026, 2, 20), QDate(2026, 3, 22), {}, false, 0});

        service.setToday(today);
        information.config.loanDays = 30;
        information.config.maxRenewals = 1;
        information.config.overdueFineCentsPerDay = 50;
    }
};

} // namespace

class BorrowServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void borrowCreatesLoanAndDecrementsStock()
    {
        Fixture f;
        const auto result = f.service.borrowBook(1, 1001);

        QVERIFY(result.ok);
        QCOMPARE(f.books.at(0).available, 1);
        QCOMPARE(static_cast<int>(f.loans.size()), 2);
        QCOMPARE(f.loans.last().borrowDate, f.today);
        QCOMPARE(f.loans.last().dueDate, f.today.addDays(30));
        QCOMPARE(f.loans.last().renewCount, 0);
        QVERIFY(!f.loans.last().returned);
        QCOMPARE(static_cast<int>(f.service.currentLoans(1).size()), 1);
    }

    void borrowRejectsInvalidRequests_data()
    {
        QTest::addColumn<int>("readerId");
        QTest::addColumn<int>("bookId");
        QTest::addColumn<QString>("expected");

        QTest::newRow("读者不存在") << 99 << 1001 << QStringLiteral("读者不存在");
        QTest::newRow("黑名单") << 2 << 1001 << QStringLiteral("黑名单");
        QTest::newRow("已停用") << 3 << 1001 << QStringLiteral("停用");
        QTest::newRow("图书不存在") << 1 << 9999 << QStringLiteral("图书不存在");
        QTest::newRow("已下架") << 1 << 1003 << QStringLiteral("下架");
        QTest::newRow("无库存") << 1 << 1002 << QStringLiteral("库存");
    }

    void borrowRejectsInvalidRequests()
    {
        QFETCH(int, readerId);
        QFETCH(int, bookId);
        QFETCH(QString, expected);

        Fixture f;
        const auto result = f.service.borrowBook(readerId, bookId);

        QVERIFY(!result.ok);
        QVERIFY2(result.message.contains(expected),
                 qPrintable(QStringLiteral("提示缺少关键字：%1").arg(result.message)));
        QCOMPARE(f.loans.at(0).returned, false);
    }

    void borrowRejectsDuplicateActiveLoan()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(1, 1001).ok);
        const auto result = f.service.borrowBook(1, 1001);

        QVERIFY(!result.ok);
        QVERIFY(result.message.contains(QStringLiteral("尚未归还")));
        QCOMPARE(f.books.at(0).available, 1);
    }

    void returnRestoresStockAndPromotesReservation()
    {
        Fixture f;
        QVERIFY(f.service.reserveBook(1, 1002).ok);
        QCOMPARE(f.reservations.first().state, ReservationState::Waiting);

        const auto result = f.service.returnBook(4, 1002);

        QVERIFY(result.ok);
        QCOMPARE(f.books.at(1).available, 1);
        QVERIFY(f.loans.at(0).returned);
        QCOMPARE(f.loans.at(0).returnDate, f.today);
        QCOMPARE(f.reservations.first().state, ReservationState::Ready);
        QCOMPARE(f.reservations.first().readyDate, f.today);
        QVERIFY(result.message.contains(QStringLiteral("通知")));
    }

    void returnOfUnknownLoanFails()
    {
        Fixture f;
        const auto result = f.service.returnBook(1, 1001);
        QVERIFY(!result.ok);
        QCOMPARE(f.books.at(0).available, 2);
    }

    void renewExtendsDueDateAndRespectsMaxRenewals()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(1, 1001).ok);

        const auto first = f.service.renewBook(1, 1001);
        QVERIFY(first.ok);
        QCOMPARE(f.loans.last().renewCount, 1);
        QCOMPARE(f.loans.last().dueDate, f.today.addDays(60));

        const auto second = f.service.renewBook(1, 1001);
        QVERIFY(!second.ok);
        QVERIFY(second.message.contains(QStringLiteral("上限")));
        QCOMPARE(f.loans.last().renewCount, 1);
    }

    void renewRejectsOverdueLoan()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(1, 1001).ok);
        f.service.setToday(f.today.addDays(40)); // 应还日期是今天 +30

        const auto result = f.service.renewBook(1, 1001);

        QVERIFY(!result.ok);
        QVERIFY(result.message.contains(QStringLiteral("逾期")));
    }

    void renewRejectsLoanWithAnotherReservation()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(1, 1001).ok);
        f.books[0].available = 0; // 1001 被借空，读者 4 才能预约
        QVERIFY(f.service.reserveBook(4, 1001).ok);

        const auto result = f.service.renewBook(1, 1001);

        QVERIFY(!result.ok);
        QVERIFY(result.message.contains(QStringLiteral("预约")));
    }

    void overdueDetectionAndFineCalculation()
    {
        Fixture f;
        QVERIFY(f.service.borrowBook(1, 1001).ok);
        const Loan &loan = f.loans.last();
        QVERIFY(!f.service.isOverdue(loan));

        f.service.setToday(QDate(2026, 4, 20)); // 应还日期 2026-04-09，逾期 11 天
        QVERIFY(f.service.isOverdue(loan));
        QCOMPARE(f.service.overdueDays(loan), 11);
        QCOMPARE(f.service.fineCents(loan), 11 * 50);

        const auto view = f.service.view(loan);
        QCOMPARE(view.statusText(), QStringLiteral("已逾期 11 天"));
        QCOMPARE(view.fineText(), QStringLiteral("5.50 元"));

        QVERIFY(f.service.returnBook(1, 1001).ok);
        const Loan &returned = f.loans.last();
        QVERIFY(!f.service.isOverdue(returned));
        QCOMPARE(f.service.fineCents(returned), 11 * 50); // 归还后罚金封存，不再增长
        QCOMPARE(f.service.view(returned).statusText(), QStringLiteral("已归还"));
    }

    void reserveRequiresEmptyStockAndDeduplicates()
    {
        Fixture f;

        const auto withStock = f.service.reserveBook(1, 1001);
        QVERIFY(!withStock.ok);
        QVERIFY(withStock.message.contains(QStringLiteral("库存")));

        const auto archived = f.service.reserveBook(1, 1003);
        QVERIFY(!archived.ok);
        QVERIFY(archived.message.contains(QStringLiteral("下架")));

        QVERIFY(f.service.reserveBook(1, 1002).ok);
        QCOMPARE(f.service.queuePosition(1002, f.reservations.first().id), 1);

        const auto duplicate = f.service.reserveBook(1, 1002);
        QVERIFY(!duplicate.ok);
        QVERIFY(duplicate.message.contains(QStringLiteral("已经预约")));

        QVERIFY(f.service.reserveBook(5, 1002).ok);
        QCOMPARE(f.service.queuePosition(1002, f.reservations.last().id), 2);
        QCOMPARE(static_cast<int>(f.service.activeReservations().size()), 2);
    }

    void cancelReadyReservationPromotesNextWaiter()
    {
        Fixture f;
        QVERIFY(f.service.reserveBook(1, 1002).ok);
        QVERIFY(f.service.reserveBook(5, 1002).ok);
        QVERIFY(f.service.returnBook(4, 1002).ok);

        QCOMPARE(f.reservations.at(0).state, ReservationState::Ready);
        QCOMPARE(f.reservations.at(1).state, ReservationState::Waiting);

        const auto result = f.service.cancelReservation(f.reservations.at(0).id);
        QVERIFY(result.ok);
        QCOMPARE(f.reservations.at(0).state, ReservationState::Cancelled);
        QCOMPARE(f.reservations.at(1).state, ReservationState::Ready);
        QCOMPARE(static_cast<int>(f.service.activeReservations().size()), 1);

        QVERIFY(!f.service.cancelReservation(f.reservations.at(0).id).ok);
    }

    void borrowFulfillsOwnReservation()
    {
        Fixture f;
        QVERIFY(f.service.reserveBook(1, 1002).ok);
        f.books[1].available = 1; // 模拟有人归还

        QVERIFY(f.service.borrowBook(1, 1002).ok);
        QCOMPARE(f.reservations.first().state, ReservationState::Fulfilled);
        QCOMPARE(static_cast<int>(f.service.activeReservations().size()), 0);
    }

    void searchLoansFiltersByReaderStatusAndKeyword()
    {
        Fixture f;
        f.service.setToday(QDate(2026, 3, 25)); // 4/1002 应还 3-22，已逾期 3 天
        QVERIFY(f.service.borrowBook(1, 1001).ok);

        BorrowQuery overdue;
        overdue.status = 2;
        const auto overdueRows = f.service.searchLoans(overdue);
        QCOMPARE(static_cast<int>(overdueRows.size()), 1);
        QCOMPARE(overdueRows.first().loan.readerId, 4);
        QCOMPARE(overdueRows.first().overdueDays, 3);

        BorrowQuery byReader;
        byReader.readerId = 1;
        QCOMPARE(static_cast<int>(f.service.searchLoans(byReader).size()), 1);

        BorrowQuery byKeyword;
        byKeyword.keyword = QStringLiteral("张三");
        QCOMPARE(static_cast<int>(f.service.searchLoans(byKeyword).size()), 1);

        BorrowQuery active;
        active.status = 1;
        // 4/1002 已逾期，不算“借阅中”，所以只剩 1/1001。
        QCOMPARE(static_cast<int>(f.service.searchLoans(active).size()), 1);

        QVERIFY(f.service.returnBook(1, 1001).ok);
        BorrowQuery returned;
        returned.status = 3;
        QCOMPARE(static_cast<int>(f.service.searchLoans(returned).size()), 1);

        // 未归还的排在前面。
        const auto rows = f.service.searchLoans({});
        QCOMPARE(static_cast<int>(rows.size()), 2);
        QVERIFY(!rows.first().loan.returned);
    }

    void rulesComeFromInformationService()
    {
        Fixture f;
        f.information.config.loanDays = 7;
        f.information.config.maxRenewals = 0;
        f.information.config.overdueFineCentsPerDay = 0;

        QVERIFY(f.service.borrowBook(1, 1001).ok);
        QCOMPARE(f.loans.last().dueDate, f.today.addDays(7));
        QVERIFY(!f.service.renewBook(1, 1001).ok);

        f.service.setToday(f.today.addDays(10));
        QVERIFY(f.service.isOverdue(f.loans.last()));
        QCOMPARE(f.service.fineCents(f.loans.last()), 0);
        QCOMPARE(f.service.view(f.loans.last()).fineText(), QStringLiteral("—"));
    }

    void currentAndOverdueLoanCounts()
    {
        Fixture f;
        QCOMPARE(f.service.activeLoanCount(), 1);
        QCOMPARE(f.service.activeLoanCount(4), 1);
        QCOMPARE(f.service.activeLoanCount(1), 0);
        QCOMPARE(f.service.overdueLoanCount(), 0);

        f.service.setToday(f.today.addDays(30));
        QCOMPARE(f.service.overdueLoanCount(), 1);
        QCOMPARE(f.service.overdueLoanCount(1), 0);
    }
};

QTEST_GUILESS_MAIN(BorrowServiceTest)
#include "borrow_service_test.moc"
