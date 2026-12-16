#include "include/common/dashboardpage.h"
#include "include/team3_users/readermanagementpage.h"
#include "include/team3_users/userservice.h"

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
    QList<Book> books;
    QList<Loan> loans;
    QList<Reader> readers;

    Library::Session administrator;
    administrator.role = Library::WorkerRole::Administrator;
    auto *administratorPage = new DashboardPage(administrator, books, loans, readers);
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
    DashboardPage readerPage(reader, books, loans, readers);
    QCOMPARE(readerPage.findChild<QLabel *>(
                 QStringLiteral("dashboardTitle"))->text(),
             QStringLiteral("欢迎回来，读者甲"));
    QCOMPARE(readerPage.findChildren<QLabel *>(
                 QStringLiteral("dashboardMetricValue0")).size(),
             0);
}

void PageWidgetsTest::readerManagementFiltersRows()
{
    QList<Reader> readers;
    Reader first;
    first.id = 1;
    first.name = QStringLiteral("张三");
    first.username = QStringLiteral("zhangsan");
    readers.append(first);
    Reader second;
    second.id = 2;
    second.name = QStringLiteral("李四");
    second.username = QStringLiteral("lisi");
    readers.append(second);
    QList<Library::Worker> workers;
    Library::Team3::UserService service(readers, workers);
    int nextReaderId = 3;
    ReaderManagementPage page(service, readers, workers, nextReaderId);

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
