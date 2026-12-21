#include <QtTest>

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTabWidget>

#include "application/AuthApplicationService.h"
#include "presentation/pages/borrowpage.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Presentation;
using namespace Library::Application;

namespace {

struct PageEnv {
    InMemoryStore store;
    AuthApplicationService auth{store};
    LoanApplicationService service{store, store, store, store, auth};

    PageEnv()
    {
        store.books.append({1001, QStringLiteral("\u8f6f\u4ef6\u5de5\u7a0b\u5bfc\u8bba"), QStringLiteral("\u5f20\u6d77\u85e9"), QStringLiteral("\u8ba1\u7b97\u673a"), 3, 2});
        store.books.append({1002, QStringLiteral("C++ Primer"), QStringLiteral("Stanley Lippman"), QStringLiteral("\u8ba1\u7b97\u673a"), 1, 0});
        store.readers.append({1, QStringLiteral("\u5f20\u4e09"), QStringLiteral("\u672c\u79d1\u751f"), {}});
        store.readers.append({2, QStringLiteral("\u674e\u56db"), QStringLiteral("\u7814\u7a76\u751f"), {}});
        store.readers.append({3, QStringLiteral("\u738b\u4e94"), QStringLiteral("\u672c\u79d1\u751f"), {}});
        service.setToday(QDate(2026, 3, 10));
        store.loans.append({1, 1001, QDate(2026, 1, 1), QDate(2026, 2, 28), {}, false, 0});
        store.loans.append({2, 1001, QDate(2026, 3, 1), QDate(2026, 4, 1), {}, false, 0});
    }
};

Library::Session makeSession(Library::WorkerRole role, int userId)
{
    Library::Session session;
    session.authenticated = true;
    session.userId = userId;
    session.role = role;
    return session;
}

} // namespace

class BorrowPageTest : public QObject
{
    Q_OBJECT

private slots:
    void showsOverdueRowsFirst()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QVERIFY(table != nullptr);
        QCOMPARE(table->rowCount(), 2);
        QCOMPARE(table->item(0, 5)->text(), QStringLiteral("已逾期 10 天"));
        QCOMPARE(table->item(1, 5)->text(), QStringLiteral("借阅中"));
        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("1 - 张三"));
    }

    void readerModeHidesReaderSelectorAndFiltersOwnLoans()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        auto *readerCombo = page.findChild<QComboBox *>(QStringLiteral("readerCombo"));
        QVERIFY(readerCombo != nullptr);
        QVERIFY(!readerCombo->isHidden());

        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        QVERIFY(readerCombo->isHidden());
        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("1 - 张三"));
    }

    void reserveTabOnlyListsOutOfStockBooks()
    {
        PageEnv env;
        BorrowPage page(env.service);

        auto *combo = page.findChild<QComboBox *>(QStringLiteral("reserveBookCombo"));
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 1);
        QCOMPARE(combo->itemData(0).toInt(), 1002);
    }

    void clearLoanFiltersRestoresRecordsAndExplainsEmptyResults()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        auto *filter = page.findChild<QComboBox *>(QStringLiteral("statusFilter"));
        auto *summary = page.findChild<QLabel *>(QStringLiteral("loanSummary"));
        auto *clear = page.findChild<QPushButton *>(QStringLiteral("clearLoanFilters"));
        QVERIFY(table);
        QVERIFY(filter);
        QVERIFY(summary);
        QVERIFY(clear);

        filter->setCurrentIndex(3);
        QCOMPARE(table->rowCount(), 0);
        QVERIFY(summary->text().contains(QStringLiteral("没有符合筛选条件")));
        clear->click();
        QCOMPARE(filter->currentData().toInt(), 0);
        QCOMPARE(table->rowCount(), 2);
    }

    void showLoansSelectsLoanTabAndRequestedStatus()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *tabs = page.findChild<QTabWidget *>(QStringLiteral("borrowTabs"));
        auto *filter = page.findChild<QComboBox *>(QStringLiteral("statusFilter"));
        QVERIFY(tabs);
        QVERIFY(filter);

        tabs->setCurrentIndex(1);
        page.showLoans(2);

        QCOMPARE(tabs->currentIndex(), 0);
        QCOMPARE(filter->currentData().toInt(), 2);
        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 5)->text(), QStringLiteral("已逾期 10 天"));
    }

    void upcomingFilterOnlyShowsLoansDueWithinSevenDays()
    {
        PageEnv env;
        env.store.loans.append({1, 1002, QDate(2026, 3, 1), QDate(2026, 3, 15), {}, false, 0});
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        page.showLoans(4);
        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QVERIFY(table);
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 1)->text(), QStringLiteral("1002 - C++ Primer"));
    }

    void readerLibraryShowsPersonalStatsAndReturnedBooks()
    {
        PageEnv env;
        env.store.loans.append({1, 1002, QDate(2026, 2, 20), QDate(2026, 3, 5),
                          QDate(2026, 3, 4), true, 0});
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *currentLoans = page.findChild<QLabel *>(
            QStringLiteral("myLibraryCurrentLoans"));
        auto *dueSoon = page.findChild<QLabel *>(QStringLiteral("myLibraryDueSoon"));
        auto *overdue = page.findChild<QLabel *>(QStringLiteral("myLibraryOverdue"));
        auto *available = page.findChild<QLabel *>(QStringLiteral("myLibraryAvailable"));
        QVERIFY(currentLoans);
        QVERIFY(dueSoon);
        QVERIFY(overdue);
        QVERIFY(available);
        QCOMPARE(currentLoans->text(), QStringLiteral("1"));
        QCOMPARE(dueSoon->text(), QStringLiteral("0"));
        QCOMPARE(overdue->text(), QStringLiteral("1"));
        QCOMPARE(available->text(), QStringLiteral("2"));

        auto *history = page.findChild<QTableWidget *>(
            QStringLiteral("readingHistoryTable"));
        QVERIFY(history);
        QCOMPARE(history->rowCount(), 1);
        QCOMPARE(history->item(0, 0)->text(), QStringLiteral("1002 - C++ Primer"));
        QCOMPARE(history->item(0, 1)->text(), QStringLiteral("Stanley Lippman"));
        QCOMPARE(history->item(0, 3)->text(), QStringLiteral("2026-03-04"));
    }

    void returningBookAddsItToReadingHistory()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *returnButton = page.findChild<QPushButton *>(
            QStringLiteral("returnButton"));
        auto *history = page.findChild<QTableWidget *>(
            QStringLiteral("readingHistoryTable"));
        auto *currentLoans = page.findChild<QLabel *>(
            QStringLiteral("myLibraryCurrentLoans"));
        QVERIFY(returnButton);
        QVERIFY(history);
        QVERIFY(currentLoans);
        QCOMPARE(history->rowCount(), 0);

        returnButton->click();

        QCOMPARE(history->rowCount(), 1);
        QCOMPARE(history->item(0, 0)->text(), QStringLiteral("1001 - 软件工程导论"));
        QCOMPARE(history->item(0, 3)->text(), QStringLiteral("2026-03-10"));
        QCOMPARE(currentLoans->text(), QStringLiteral("0"));
    }

    void borrowEmitsChangedSignalAndRefreshesTable()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        QSignalSpy spy(&page, &BorrowPage::loansChanged);
        const auto result = page.borrow(3, 1001);

        QVERIFY(result.ok);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(env.store.books.at(0).available, 1);

        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QCOMPARE(table->rowCount(), 3);
    }

    void borrowFailureDoesNotEmitSignal()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        QSignalSpy spy(&page, &BorrowPage::loansChanged);
        const auto result = page.borrow(1, 1001); // 张三已经借了 1001

        QVERIFY(!result.ok);
        QCOMPARE(spy.count(), 0);
        QCOMPARE(env.store.books.at(0).available, 2);
    }
};

QTEST_MAIN(BorrowPageTest)
#include "borrow_page_test.moc"
