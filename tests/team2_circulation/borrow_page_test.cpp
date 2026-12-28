#include <QtTest>

#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTabWidget>

#include "application/AuthApplicationService.h"
#include "application/LoanApplicationService.h"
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
        // 馆员端也已取消「选择读者 / 选择图书」，两端都不再提供代办借阅。
        QVERIFY(readerCombo->isHidden());
        QVERIFY(page.findChild<QWidget *>(QStringLiteral("borrowControlsRow"))->isHidden());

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
    void readerLibraryHidesDescriptionsBorrowControlsAndSmallText()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *subtitle = page.findChild<QLabel *>(QStringLiteral("pageSubtitle"));
        auto *filters = page.findChild<QWidget *>(QStringLiteral("loanFilterRow"));
        auto *controls = page.findChild<QWidget *>(QStringLiteral("borrowControlsRow"));
        auto *summary = page.findChild<QLabel *>(QStringLiteral("loanSummary"));
        QVERIFY(subtitle); QVERIFY(subtitle->isHidden());
        QVERIFY(filters);  QVERIFY(filters->isHidden());
        QVERIFY(controls); QVERIFY(controls->isHidden());
        QVERIFY(summary);  QVERIFY(summary->isHidden());

        auto *filter = page.findChild<QComboBox *>(QStringLiteral("statusFilter"));
        QCOMPARE(filter->currentData().toInt(), int(Library::Application::BorrowQuery::CurrentLoans));
        auto *returnButton = page.findChild<QPushButton *>(QStringLiteral("returnButton"));
        QVERIFY(returnButton); QVERIFY(!returnButton->isHidden());

        const auto icons = page.findChildren<QLabel *>(QStringLiteral("statIcon"));
        const auto deltas = page.findChildren<QLabel *>(QStringLiteral("statDelta"));
        QCOMPARE(icons.size(), 4);
        QCOMPARE(deltas.size(), 4);
        for (auto *label : icons) { QVERIFY(label->text().isEmpty()); QVERIFY(label->isHidden()); }
        for (auto *label : deltas) { QVERIFY(label->text().isEmpty()); QVERIFY(label->isHidden()); }
    }

    void borrowedBookAppearsImmediatelyInMyLoansAndSummary()
    {
        PageEnv env;
        env.store.books.append({1003, QStringLiteral("新编数据库系统"), QStringLiteral("作者"), QStringLiteral("计算机"), 2, 2});
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        auto *current = page.findChild<QLabel *>(QStringLiteral("myLibraryCurrentLoans"));
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(current->text(), QStringLiteral("1"));

        const auto result = page.borrow(1, 1003);
        QVERIFY2(result.ok, qPrintable(result.message));
        QCOMPARE(table->rowCount(), 2);
        bool found = false;
        for (int row = 0; row < table->rowCount(); ++row) {
            if (table->item(row, 1)->text().contains(QStringLiteral("1003"))) found = true;
        }
        QVERIFY(found);
        QCOMPARE(current->text(), QStringLiteral("2"));
    }

    void returnedBookLeavesMyLoansAndAppearsInHistory()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *returnButton = page.findChild<QPushButton *>(QStringLiteral("returnButton"));
        auto *loans = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        auto *history = page.findChild<QTableWidget *>(QStringLiteral("readingHistoryTable"));
        auto *current = page.findChild<QLabel *>(QStringLiteral("myLibraryCurrentLoans"));
        QCOMPARE(loans->rowCount(), 1);
        QCOMPARE(history->rowCount(), 0);

        returnButton->click();

        QCOMPARE(loans->rowCount(), 0);
        QCOMPARE(history->rowCount(), 1);
        QVERIFY(history->item(0, 0)->text().contains(QStringLiteral("1001")));
        QCOMPARE(history->item(0, 3)->text(), QStringLiteral("2026-03-10"));
        QCOMPARE(current->text(), QStringLiteral("0"));
    }

    void stuckStatusFilterIsResetAfterSuccessfulBorrow()
    {
        PageEnv env;
        env.store.books.append({1003, QStringLiteral("新编数据库系统"), QStringLiteral("作者"), QStringLiteral("计算机"), 2, 2});
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *filter = page.findChild<QComboBox *>(QStringLiteral("statusFilter"));
        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        page.showLoans(4);
        QCOMPARE(filter->currentData().toInt(), 4);
        QCOMPARE(table->rowCount(), 0);

        QVERIFY(page.borrow(1, 1003).ok);
        QCOMPARE(filter->currentData().toInt(),
                 int(Library::Application::BorrowQuery::CurrentLoans));
        QCOMPARE(table->rowCount(), 2);
    }

    void sortingKeepsSelectedLoanMappingCorrect()
    {
        PageEnv env;
        env.store.books.append({1003, QStringLiteral("B 书"), QStringLiteral("作者"), QStringLiteral("计算机"), 2, 2});
        env.store.books.append({1004, QStringLiteral("A 书"), QStringLiteral("作者"), QStringLiteral("计算机"), 2, 2});
        env.store.loans.append({1, 1003, QDate(2026,3,1), QDate(2026,4,10), {}, false, 0});
        env.store.loans.append({1, 1004, QDate(2026,3,2), QDate(2026,4,20), {}, false, 0});
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QCOMPARE(table->rowCount(), 3);
        table->sortItems(1, Qt::AscendingOrder);
        int targetRow = -1;
        for (int row = 0; row < table->rowCount(); ++row) {
            if (table->item(row, 1)->text().contains(QStringLiteral("1003"))) targetRow = row;
        }
        QVERIFY(targetRow >= 0);
        table->selectRow(targetRow);

        page.findChild<QPushButton *>(QStringLiteral("returnButton"))->click();
        auto *history = page.findChild<QTableWidget *>(QStringLiteral("readingHistoryTable"));
        QCOMPARE(history->rowCount(), 1);
        QVERIFY(history->item(0, 0)->text().contains(QStringLiteral("1003")));
    }

    void returnButtonIsProminentInReaderLibrary()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));

        auto *button = page.findChild<QPushButton *>(QStringLiteral("returnButton"));
        QVERIFY(button);
        QCOMPARE(button->property("kind").toString(), QStringLiteral("primary"));
        QVERIFY(!button->isHidden());
        QVERIFY(button->isEnabled());
        QVERIFY(button->minimumHeight() >= 36);
        QVERIFY(button->minimumWidth() >= 140);
        auto *bar = page.findChild<QFrame *>(QStringLiteral("loanActionBar"));
        QVERIFY(bar);
        QVERIFY(!bar->isHidden());
    }

    void librarianCirculationOnlyOffersDueReminder()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        auto *tabs = page.findChild<QTabWidget *>(QStringLiteral("borrowTabs"));
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), 3);
        QVERIFY(!tabs->isTabVisible(2));  // 取消借阅历史栏
        QCOMPARE(tabs->tabText(0), QStringLiteral("借阅记录"));
        QCOMPARE(page.findChild<QLabel *>(QStringLiteral("pageTitle"))->text(),
                 QStringLiteral("借阅管理"));
        QVERIFY(page.findChild<QLabel *>(QStringLiteral("pageSubtitle"))->isHidden());
        QVERIFY(page.findChild<QWidget *>(QStringLiteral("borrowControlsRow"))->isHidden());

        // 选择读者/选择图书/办理借阅/归还/续借在馆员端全部不可见。
        const QStringList hiddenNames = {
            QStringLiteral("readerCombo"), QStringLiteral("bookCombo"),
            QStringLiteral("primaryButton"), QStringLiteral("returnButton"),
            QStringLiteral("renewButton")
        };
        for (const auto &name : hiddenNames) {
            auto *widget = page.findChild<QWidget *>(name);
            QVERIFY2(widget, qPrintable(name));
            QVERIFY2(widget->isHidden(), qPrintable(name));
        }
        for (auto *hint : page.findChildren<QLabel *>(QStringLiteral("uiMuted"))) {
            if (hint->text().contains(QStringLiteral("归还或续借"))) {
                QVERIFY(hint->isHidden());
            }
        }

        auto *remind = page.findChild<QPushButton *>(QStringLiteral("remindButton"));
        QVERIFY(remind);
        QVERIFY(!remind->isHidden());
        QCOMPARE(remind->property("kind").toString(), QStringLiteral("primary"));
        QSignalSpy spy(&page, &BorrowPage::reminderRequested);
        remind->click();
        QCOMPARE(spy.count(), 1);

        // 读者端仍保留阅读历史与归还/续借，且提醒按钮不出现。
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));
        QVERIFY(tabs->isTabVisible(2));
        QVERIFY(remind->isHidden());
        QVERIFY(!page.findChild<QPushButton *>(QStringLiteral("returnButton"))->isHidden());
    }

    void overdueBadgeDoesNotPaintDuplicateText()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QVERIFY(table);
        auto *item = table->item(0, 5);
        QVERIFY(item);
        QCOMPARE(item->text(), QStringLiteral("已逾期 10 天"));
        // 底层 item 文本仍可读取（测试/无障碍），但不再绘制，避免与徽标叠字。
        QCOMPARE(item->foreground().color().alpha(), 0);
        QVERIFY(table->cellWidget(0, 5) != nullptr);
        QVERIFY(table->columnWidth(5) >= 140);
    }

    void showBookLoansFiltersLibrarianLoanTable()
    {
        PageEnv env;
        BorrowPage page(env.service);
        page.setSession(makeSession(Library::WorkerRole::Librarian, 10000));

        auto *search = page.findChild<QLineEdit *>(QStringLiteral("searchEdit"));
        auto *table = page.findChild<QTableWidget *>(QStringLiteral("loanTable"));
        QVERIFY(search && table);
        QCOMPARE(table->rowCount(), 2);

        page.showBookLoans(1001);
        QCOMPARE(search->text(), QStringLiteral("1001"));
        QCOMPARE(table->rowCount(), 2);

        page.showBookLoans(1002);
        QCOMPARE(search->text(), QStringLiteral("1002"));
        QCOMPARE(table->rowCount(), 0);

        // 读者视图不提供按图书编号查看全部借阅情况。
        page.setSession(makeSession(Library::WorkerRole::Reader, 1));
        page.showBookLoans(1001);
        QCOMPARE(search->text(), QStringLiteral("1002"));
    }

};

QTEST_MAIN(BorrowPageTest)
#include "borrow_page_test.moc"
