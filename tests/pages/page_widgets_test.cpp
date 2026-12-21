#include "presentation/pages/dashboardpage.h"
#include "presentation/pages/readermanagementpage.h"
#include "application/AuthApplicationService.h"
#include "application/UserApplicationService.h"
#include "tests/support/inmemorystore.h"

#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QtTest>

class PageWidgetsTest : public QObject
{
    Q_OBJECT

private slots:
    void dashboardUsesCurrentRole();
    void readerManagementFiltersRows();
};

void PageWidgetsTest::dashboardUsesCurrentRole()
{
    Library::DashboardSnapshot snapshot;
    snapshot.totalCopies = 12;
    snapshot.availableCopies = 9;
    snapshot.todayLoans = 2;
    snapshot.registeredReaders = 4;

    Library::Session administrator;
    administrator.role = Library::WorkerRole::Administrator;
    auto *administratorPage = new DashboardPage(administrator, snapshot);
    QCOMPARE(administratorPage->findChild<QLabel *>(
                 QStringLiteral("dashboardTitle"))->text(),
             QStringLiteral("今日工作台"));
    QCOMPARE(administratorPage->findChildren<QLabel *>(
                 QStringLiteral("dashboardMetricValue0")).size(),
             1);
    delete administratorPage;

    Library::Session reader;
    reader.displayName = QStringLiteral("读者甲");
    reader.role = Library::WorkerRole::Reader;
    DashboardPage readerPage(reader, snapshot);
    QCOMPARE(readerPage.findChild<QLabel *>(
                 QStringLiteral("dashboardTitle"))->text(),
             QStringLiteral("欢迎回来，读者甲"));
    QCOMPARE(readerPage.findChildren<QLabel *>(
                 QStringLiteral("dashboardMetricValue0")).size(),
             0);
}

void PageWidgetsTest::readerManagementFiltersRows()
{
    InMemoryStore store;
    Reader first; first.id = 1; first.name = QStringLiteral("张三"); first.username = "zhangsan"; store.readers.append(first);
    Reader second; second.id = 2; second.name = QStringLiteral("李四"); second.username = "lisi"; store.readers.append(second);
    Library::Application::AuthApplicationService auth(store);
    Library::Application::UserApplicationService service(store, store, auth);
    ReaderManagementPage page(service);

    auto *table = page.findChild<QTableWidget *>(QStringLiteral("readerTable"));
    auto *search = page.findChild<QLineEdit *>(QStringLiteral("readerSearch"));
    QVERIFY(table);
    QVERIFY(search);
    QCOMPARE(table->rowCount(), 2);
    search->setText(QStringLiteral("zhangsan"));
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("1"));
}

QTEST_MAIN(PageWidgetsTest)
#include "page_widgets_test.moc"
