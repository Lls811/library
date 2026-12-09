#include <QtTest>

#include "include/team4_statistics/statisticsservice.h"

using namespace Library;
using namespace Library::Team4;

namespace {

QList<Book> sampleBooks()
{
    return {
        {1, QStringLiteral("软件工程导论"), QStringLiteral("张海藩"), QStringLiteral("计算机"), 10, 7},
        {2, QStringLiteral("百年孤独"), QStringLiteral("马尔克斯"), QStringLiteral("文学"), 5, 5},
        {3, QStringLiteral("C++ Primer"), QStringLiteral("Lippman"), QStringLiteral("计算机"), 3, 2},
    };
}

QList<Reader> sampleReaders()
{
    Reader first;
    first.id = 1;
    first.name = QStringLiteral("张三");
    Reader second;
    second.id = 2;
    second.name = QStringLiteral("李四");
    return {first, second};
}

QList<Worker> sampleWorkers()
{
    Worker librarian;
    librarian.id = 1;
    librarian.enabled = true;
    Worker disabled;
    disabled.id = 2;
    disabled.enabled = false;
    return {librarian, disabled};
}

QList<Loan> sampleLoans()
{
    const auto today = QDate::currentDate();

    Loan active;                       // 未还，未逾期
    active.readerId = 1;
    active.bookId = 1;
    active.borrowDate = today.addDays(-5);
    active.dueDate = today.addDays(25);
    active.returned = false;

    Loan overdue;                      // 未还，已逾期
    overdue.readerId = 2;
    overdue.bookId = 1;
    overdue.borrowDate = today.addDays(-40);
    overdue.dueDate = today.addDays(-10);
    overdue.returned = false;

    Loan returned;                     // 已还，不应计入逾期
    returned.readerId = 1;
    returned.bookId = 2;
    returned.borrowDate = today.addDays(-60);
    returned.dueDate = today.addDays(-30);
    returned.returnDate = today.addDays(-35);
    returned.returned = true;

    Loan yesterday;                    // 昨天借的，用于趋势测试
    yesterday.readerId = 2;
    yesterday.bookId = 3;
    yesterday.borrowDate = today.addDays(-1);
    yesterday.dueDate = today.addDays(29);
    yesterday.returned = false;

    return {active, overdue, returned, yesterday};
}

} // namespace

class StatisticsTest : public QObject
{
    Q_OBJECT

private slots:
    void summaryCounts()
    {
        const auto books = sampleBooks();
        const auto loans = sampleLoans();
        const auto readers = sampleReaders();
        const auto workers = sampleWorkers();

        StatisticsService service(books, loans, readers, workers);
        const auto summary = service.summary();

        QCOMPARE(summary.totalTitles, 3);
        QCOMPARE(summary.totalCopies, 18);
        QCOMPARE(summary.availableCopies, 14);
        QCOMPARE(summary.borrowedCopies, 3);   // 三条未归还
        QCOMPARE(summary.overdueLoans, 1);     // 只有 overdue 那条
        QCOMPARE(summary.registeredReaders, 2);
        QCOMPARE(summary.activeWorkers, 1);    // disabled 那条不算
    }

    void summaryExcludesArchivedBooks()
    {
        auto books = sampleBooks();
        Book archived{4, QStringLiteral("已下架"), {}, QStringLiteral("历史"), 20, 20};
        archived.archived = true;
        books.append(archived);

        const auto loans = sampleLoans();
        const auto readers = sampleReaders();
        const auto workers = sampleWorkers();
        StatisticsService service(books, loans, readers, workers);

        const auto summary = service.summary();
        QCOMPARE(summary.totalTitles, 3);
        QCOMPARE(summary.totalCopies, 18);
        QCOMPARE(summary.availableCopies, 14);
    }

    void topBooksOrdering()
    {
        const auto books = sampleBooks();
        const auto loans = sampleLoans();
        const auto readers = sampleReaders();
        const auto workers = sampleWorkers();

        StatisticsService service(books, loans, readers, workers);
        const auto top = service.topBooks(10);

        QCOMPARE(int(top.size()), 3);
        QCOMPARE(top.first().first, QStringLiteral("软件工程导论"));
        QCOMPARE(top.first().second, 2);
        // 书名相同次数时按书名排序：C++ Primer < 百年孤独（按字节序）
        QCOMPARE(top.at(1).second, 1);
        QCOMPARE(top.at(2).second, 1);
    }

    void topCategories()
    {
        const auto books = sampleBooks();
        const auto loans = sampleLoans();
        const auto readers = sampleReaders();
        const auto workers = sampleWorkers();

        StatisticsService service(books, loans, readers, workers);
        const auto top = service.topCategories(10);

        QCOMPARE(int(top.size()), 2);
        QCOMPARE(top.first().first, QStringLiteral("计算机"));
        QCOMPARE(top.first().second, 3);
        QCOMPARE(top.at(1).first, QStringLiteral("文学"));
        QCOMPARE(top.at(1).second, 1);
    }

    void dailyBorrowsFillsMissingDays()
    {
        const auto books = sampleBooks();
        const auto loans = sampleLoans();
        const auto readers = sampleReaders();
        const auto workers = sampleWorkers();

        StatisticsService service(books, loans, readers, workers);
        const auto daily = service.dailyBorrows(3);

        QCOMPARE(int(daily.size()), 3);
        QCOMPARE(daily.at(0).second, 0);   // 前天
        QCOMPARE(daily.at(1).second, 1);   // 昨天
        QCOMPARE(daily.at(2).second, 0);   // 今天
    }
};

QTEST_GUILESS_MAIN(StatisticsTest)
#include "statistics_test.moc"
