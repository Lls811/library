#include "presentation/pages/dashboardpage.h"
#include "presentation/pages/kindpage.h"
#include "presentation/pages/readermanagementpage.h"
#include "presentation/pages/workermanagementpage.h"
#include "presentation/widgets/tablekit.h"
#include "application/AuthApplicationService.h"
#include "application/BookApplicationService.h"
#include "application/UserApplicationService.h"
#include "tests/support/inmemorystore.h"

#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QtTest>

class PageWidgetsTest : public QObject
{
    Q_OBJECT

private slots:
    void dashboardUsesCurrentRole();
    void readerDashboardOmitsSearchAndQuickActions();
    void readerManagementFiltersRows();
    void readerManagementBlacklistButtonReflectsStatus();
    void workerManagementShowsBlacklistedReaders();
    void workerManagementRefreshesPersistedPersonnelChanges();
    void workerManagementLimitsAdministratorEditing();
    void noticeBarAutoHidesAndNewMessageResetsTimer();
    void kindPageCreatesKindsAndStaysInCreateMode();
    void kindPageExplainsWhenManagementIsDisabled();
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

void PageWidgetsTest::readerDashboardOmitsSearchAndQuickActions()
{
    Library::DashboardSnapshot snapshot;
    snapshot.totalCopies = 12;
    snapshot.availableCopies = 9;
    snapshot.popularCategories.append({QStringLiteral("文学"), 4});
    Book book;
    book.id = 1;
    book.title = QStringLiteral("人类简史");
    snapshot.recommendedBooks.append(book);

    Library::Session reader;
    reader.displayName = QStringLiteral("读者甲");
    reader.role = Library::WorkerRole::Reader;
    DashboardPage page(reader, snapshot);

    // 数据总览没有搜索栏，也没有查找图书 / 查看我的图书馆 / 借阅提醒快捷按钮。
    QCOMPARE(page.findChildren<QLineEdit *>().size(), 0);
    const QStringList removed = {QStringLiteral("查找图书"),
                                 QStringLiteral("查看我的图书馆"),
                                 QStringLiteral("借阅提醒")};
    for (auto *button : page.findChildren<QPushButton *>()) {
        QVERIFY(!removed.contains(button->text()));
    }

    // 移除后仍用真实数据的四张概览卡维持首屏重心。
    QCOMPARE(page.findChildren<QFrame *>(QStringLiteral("statCard")).size(), 4);
    const auto values = page.findChildren<QLabel *>(QStringLiteral("statValue"));
    QCOMPARE(values.size(), 4);
    QCOMPARE(values.at(0)->text(), QStringLiteral("12"));
    QCOMPARE(values.at(1)->text(), QStringLiteral("9"));
    QCOMPARE(values.at(2)->text(), QStringLiteral("1"));
    QCOMPARE(values.at(3)->text(), QStringLiteral("1"));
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

void PageWidgetsTest::readerManagementBlacklistButtonReflectsStatus()
{
    InMemoryStore store;
    Reader normal; normal.id = 1; normal.name = QStringLiteral("张三"); normal.username = "zhangsan";
    Reader blacklisted; blacklisted.id = 2; blacklisted.name = QStringLiteral("李四");
    blacklisted.username = "lisi"; blacklisted.blacklisted = true;
    store.readers.append(normal);
    store.readers.append(blacklisted);
    Library::Application::AuthApplicationService auth(store);
    Library::Application::UserApplicationService service(store, store, auth);
    ReaderManagementPage page(service);

    auto *table = page.findChild<QTableWidget *>(QStringLiteral("readerTable"));
    auto *button = page.findChild<QPushButton *>(QStringLiteral("readerBlacklistButton"));
    QVERIFY(table);
    QVERIFY(button);
    QCOMPARE(table->item(1, 6)->text(), QStringLiteral("是")); // 黑名单列来自真实状态
    table->selectRow(0);
    QCOMPARE(button->text(), QStringLiteral("加入黑名单"));
    table->selectRow(1);
    QCOMPARE(button->text(), QStringLiteral("移出黑名单"));
}

void PageWidgetsTest::workerManagementShowsBlacklistedReaders()
{
    InMemoryStore store;
    Reader reader; reader.id = 1; reader.name = QStringLiteral("张三");
    reader.username = "zhangsan"; reader.blacklisted = true;
    store.readers.append(reader);
    Library::Application::AuthApplicationService auth(store);
    Library::Application::UserApplicationService service(store, store, auth);
    WorkerManagementPage page(service);

    auto *summary = page.findChild<QLabel *>(QStringLiteral("workerBlacklistSummary"));
    auto *names = page.findChild<QLabel *>(QStringLiteral("workerBlacklistNames"));
    QVERIFY(summary);
    QVERIFY(names);
    QCOMPARE(summary->text(), QStringLiteral("共 1 人 · 与读者管理实时同步"));
    QVERIFY(names->text().contains(QStringLiteral("张三")));

    store.readers.first().blacklisted = false;
    page.refresh();
    QVERIFY(names->text().contains(QStringLiteral("当前没有黑名单读者")));
}

void PageWidgetsTest::workerManagementRefreshesPersistedPersonnelChanges()
{
    InMemoryStore store;
    Worker superAdmin; superAdmin.id = 10000; superAdmin.employeeNo = QStringLiteral("ADMIN-001");
    superAdmin.name = QStringLiteral("系统管理员"); superAdmin.username = QStringLiteral("admin");
    superAdmin.role = Library::WorkerRole::Administrator; superAdmin.isSuperAdmin = true;
    store.workers.append(superAdmin);
    Worker librarian; librarian.id = 10001; librarian.employeeNo = QStringLiteral("L-001");
    librarian.name = QStringLiteral("馆员"); librarian.username = QStringLiteral("librarian");
    librarian.role = Library::WorkerRole::Librarian; store.workers.append(librarian);

    Library::Application::AuthApplicationService auth(store);
    Library::Application::UserApplicationService service(store, store, auth);
    WorkerManagementPage page(service);
    Library::Session session;
    session.authenticated = true;
    session.userId = 10000;
    session.username = QStringLiteral("admin");
    session.role = Library::WorkerRole::Administrator;
    session.isSuperAdmin = true;
    page.setSession(session);

    auto *table = page.findChild<QTableWidget *>(QStringLiteral("workerTable"));
    QVERIFY(table);
    QCOMPARE(table->rowCount(), 2);
    table->selectRow(1);
    auto *editButton = page.findChild<QPushButton *>(QStringLiteral("workerEditButton"));
    QVERIFY(editButton);
    QVERIFY(editButton->isEnabled());

    auto updated = *service.findWorker(10001);
    updated.name = QStringLiteral("馆员新名称");
    updated.phone = QStringLiteral("13900000000");
    QVERIFY(service.saveWorker(session, updated).ok);
    page.refresh();

    auto *nameItem = table->item(1, 2);
    QVERIFY(nameItem);
    QCOMPARE(nameItem->text(), QStringLiteral("馆员新名称"));
    QCOMPARE(table->item(1, 3)->text(), QStringLiteral("13900000000"));
    auto *detailTitle = page.findChild<QLabel *>(QStringLiteral("workerDetailTitle"));
    QVERIFY(detailTitle);
    QCOMPARE(detailTitle->text(), QStringLiteral("馆员新名称"));
}

void PageWidgetsTest::workerManagementLimitsAdministratorEditing()
{
    InMemoryStore store;
    Worker superAdmin; superAdmin.id = 10000; superAdmin.employeeNo = QStringLiteral("ADMIN-001");
    superAdmin.name = QStringLiteral("系统管理员"); superAdmin.username = QStringLiteral("admin");
    superAdmin.role = Library::WorkerRole::Administrator; superAdmin.isSuperAdmin = true;
    store.workers.append(superAdmin);
    Worker regularAdmin; regularAdmin.id = 10002; regularAdmin.employeeNo = QStringLiteral("ADMIN-002");
    regularAdmin.name = QStringLiteral("普通管理员"); regularAdmin.username = QStringLiteral("admin2");
    regularAdmin.role = Library::WorkerRole::Administrator;
    store.workers.append(regularAdmin);
    Worker librarian; librarian.id = 10001; librarian.employeeNo = QStringLiteral("L-001");
    librarian.name = QStringLiteral("馆员"); librarian.username = QStringLiteral("librarian");
    librarian.role = Library::WorkerRole::Librarian; store.workers.append(librarian);

    Library::Application::AuthApplicationService auth(store);
    Library::Application::UserApplicationService service(store, store, auth);
    WorkerManagementPage page(service);
    Library::Session session;
    session.authenticated = true;
    session.userId = 10002;
    session.username = QStringLiteral("admin2");
    session.role = Library::WorkerRole::Administrator;
    page.setSession(session);

    auto *table = page.findChild<QTableWidget *>(QStringLiteral("workerTable"));
    auto *editButton = page.findChild<QPushButton *>(QStringLiteral("workerEditButton"));
    auto *addButton = page.findChild<QPushButton *>(QStringLiteral("workerAddButton"));
    QVERIFY(table);
    QVERIFY(editButton);
    QVERIFY(addButton);
    QVERIFY(addButton->isEnabled());

    table->selectRow(0); // 初始超级管理员
    QVERIFY(!editButton->isEnabled());
    table->selectRow(1); // 当前普通管理员自身也不能在人员页修改管理员资料
    QVERIFY(!editButton->isEnabled());
    table->selectRow(2); // 馆员可由普通管理员维护
    QVERIFY(editButton->isEnabled());
}

void PageWidgetsTest::noticeBarAutoHidesAndNewMessageResetsTimer()
{
    namespace TableKit = Library::Presentation::TableKit;
    // 时长按语气分级：成功短、错误留出阅读时间，但都在数秒内消失。
    QVERIFY(TableKit::noticeDuration(QStringLiteral("ok"))
            < TableKit::noticeDuration(QStringLiteral("err")));
    QCOMPARE(TableKit::noticeDuration(QStringLiteral("err")), 8000);

    QLabel label;
    TableKit::notice(&label, QStringLiteral("err"), QStringLiteral("下架失败"), 120);
    QVERIFY(!label.isHidden());
    QTest::qWait(220);
    QVERIFY(label.isHidden());
    QVERIFY(label.text().isEmpty());

    // 新消息重置上一条的计时器，不会被旧计时器提前隐藏。
    TableKit::notice(&label, QStringLiteral("err"), QStringLiteral("第一条"), 160);
    QTest::qWait(100);
    TableKit::notice(&label, QStringLiteral("ok"), QStringLiteral("第二条"), 160);
    QTest::qWait(100);
    QVERIFY(!label.isHidden());
    QCOMPARE(label.text(), QStringLiteral("第二条"));
    QTest::qWait(200);
    QVERIFY(label.isHidden());
}

void PageWidgetsTest::kindPageCreatesKindsAndStaysInCreateMode()
{
    using namespace Library;
    InMemoryStore store;
    store.kinds.append({1, QStringLiteral("LEGACY-1"), QStringLiteral("计算机"), {}, true});
    Application::AuthApplicationService auth(store);
    Application::BookApplicationService service(store, store, auth);
    Session librarian;
    librarian.authenticated = true;
    librarian.userId = 10001;
    librarian.role = WorkerRole::Librarian;

    Presentation::KindPage page(service);
    page.setSession(librarian);
    page.setManagementEnabled(true);
    page.refresh();

    const auto edits = page.findChildren<QLineEdit *>();
    QCOMPARE(edits.size(), 3);
    QPushButton *save = nullptr;
    for (auto *button : page.findChildren<QPushButton *>()) {
        if (button->text() == QStringLiteral("保存分类")) save = button;
    }
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    auto *table = page.findChild<QTableWidget *>();
    QVERIFY(table != nullptr);
    QCOMPARE(table->rowCount(), 1);

    edits[0]->setText(QStringLiteral("ART"));
    edits[1]->setText(QStringLiteral("艺术"));
    save->click();
    QCOMPARE(store.kinds.size(), 2);
    QCOMPARE(store.kinds.last().code, QStringLiteral("ART"));
    QCOMPARE(store.kinds.last().name, QStringLiteral("艺术"));
    QCOMPARE(table->rowCount(), 2);
    // 成功后必须仍在"新增分类"模式，否则第二次保存会变成编辑第一条。
    QVERIFY(edits[0]->text().isEmpty());
    QVERIFY(edits[1]->text().isEmpty());
    QVERIFY(page.findChild<QLabel *>() != nullptr);

    edits[0]->setText(QStringLiteral("HIS"));
    edits[1]->setText(QStringLiteral("历史"));
    save->click();
    QCOMPARE(store.kinds.size(), 3);
    QCOMPARE(store.kinds.at(1).name, QStringLiteral("艺术"));
    QCOMPARE(store.kinds.at(2).name, QStringLiteral("历史"));
    QCOMPARE(table->rowCount(), 3);

    // 表现层回归：清空表单的按钮不能再叫"新建分类"，否则会被当成提交按钮，
    // 点完输入被清空、分类表不变，用户会误判"新增分类失效"。
    QPushButton *clear = nullptr;
    bool misleadingButton = false;
    for (auto *button : page.findChildren<QPushButton *>()) {
        if (button->text() == QStringLiteral("清空表单")) clear = button;
        if (button->text() == QStringLiteral("新建分类")) misleadingButton = true;
    }
    QVERIFY(clear != nullptr);
    QVERIFY(!misleadingButton);
    edits[0]->setText(QStringLiteral("TMP"));
    edits[1]->setText(QStringLiteral("临时分类"));
    clear->click();
    QCOMPARE(store.kinds.size(), 3); // 清空表单绝不写库
    QVERIFY(edits[0]->text().isEmpty());
    QVERIFY(edits[1]->text().isEmpty());
}

void PageWidgetsTest::kindPageExplainsWhenManagementIsDisabled()
{
    using namespace Library;
    InMemoryStore store;
    Application::AuthApplicationService auth(store);
    Application::BookApplicationService service(store, store, auth);
    Presentation::KindPage page(service);
    page.setManagementEnabled(false);

    for (auto *edit : page.findChildren<QLineEdit *>()) QVERIFY(!edit->isEnabled());
    bool saveFound = false;
    for (auto *button : page.findChildren<QPushButton *>()) {
        if (button->text() == QStringLiteral("保存分类")) {
            saveFound = true;
            QVERIFY(!button->isEnabled());
        }
    }
    QVERIFY(saveFound);
    bool hintFound = false;
    for (auto *label : page.findChildren<QLabel *>()) {
        if (label->text().contains(QStringLiteral("无权管理分类"))) hintFound = true;
    }
    QVERIFY(hintFound);
}

QTEST_MAIN(PageWidgetsTest)
#include "page_widgets_test.moc"
