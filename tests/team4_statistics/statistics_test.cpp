#include <QtTest>

#include "application/AuthApplicationService.h"
#include "application/StatisticsApplicationService.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Application;

namespace {

Session statisticianSession()
{
    Session session;
    session.authenticated = true;
    session.userId = 10001;
    session.username = QStringLiteral("statistician");
    session.role = WorkerRole::Statistician;
    return session;
}

} // namespace

class StatisticsTest : public QObject
{
    Q_OBJECT
private slots:
    void summaryCountsActiveInventoryAndLoans()
    {
        InMemoryStore store;
        store.books.append({1, QStringLiteral("A"), {}, QStringLiteral("CS"), 3, 1});
        store.books.append({2, QStringLiteral("B"), {}, QStringLiteral("CS"), 2, 2});
        Book archived{3, QStringLiteral("Old"), {}, QStringLiteral("CS"), 5, 5}; archived.archived = true; store.books.append(archived);
        store.loans.append({1, 1, QDate::currentDate().addDays(-40), QDate::currentDate().addDays(-2), {}, false, 0});
        store.loans.append({1, 2, QDate::currentDate(), QDate::currentDate().addDays(20), {}, false, 0});
        store.loans.append({1, 2, QDate::currentDate(), QDate::currentDate().addDays(20), QDate::currentDate(), true, 0});
        store.readers.append({1, QStringLiteral("R")});
        store.readers.append({2, QStringLiteral("S")});
        store.workers.append({1, {}, {}, {}, WorkerRole::Librarian, true});
        Worker disabled{}; disabled.id = 2; disabled.enabled = false; store.workers.append(disabled);
        AuthApplicationService auth(store);
        StatisticsApplicationService service(store, auth);
        const auto response = service.summary(statisticianSession());
        QVERIFY(response.ok);
        const auto &result = response.items.first();
        QCOMPARE(result.totalTitles, 2);
        QCOMPARE(result.totalCopies, 5);
        QCOMPARE(result.availableCopies, 3);
        QCOMPARE(result.borrowedCopies, 2);
        QCOMPARE(result.overdueLoans, 1);
        QCOMPARE(result.registeredReaders, 2);
        QCOMPARE(result.activeWorkers, 1);
    }
    void topBooksCategoriesAndTrend()
    {
        InMemoryStore store;
        store.books.append({1, QStringLiteral("A"), {}, QStringLiteral("CS"), 1, 1});
        store.books.append({2, QStringLiteral("B"), {}, QStringLiteral("Art"), 1, 1});
        const QDate today = QDate::currentDate();
        store.loans.append({1, 1, today, today.addDays(3), {}, false, 0});
        store.loans.append({2, 1, today.addDays(-1), today.addDays(3), {}, false, 0});
        store.loans.append({3, 2, today, today.addDays(3), {}, false, 0});
        AuthApplicationService auth(store);
        StatisticsApplicationService service(store, auth);
        const Session actor = statisticianSession();
        const auto top = service.topBooks(actor, 2);
        QVERIFY(top.ok);
        QCOMPARE(top.size(), 2);
        QCOMPARE(top.items.first().first, QStringLiteral("A"));
        QCOMPARE(top.items.first().second, 2);
        const auto categories = service.topCategories(actor, 1);
        QVERIFY(categories.ok);
        QCOMPARE(categories.items.first().first, QStringLiteral("CS"));
        const auto trend = service.dailyBorrows(actor, 3);
        QVERIFY(trend.ok);
        QCOMPARE(trend.size(), 3);
        QCOMPARE(trend.items.at(2).second, 2);
        QCOMPARE(trend.items.at(1).second, 1);
        QCOMPARE(trend.items.at(0).second, 0);
    }
};

QTEST_GUILESS_MAIN(StatisticsTest)
#include "statistics_test.moc"
