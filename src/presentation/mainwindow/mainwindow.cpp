#include "presentation/mainwindow/mainwindow.h"
#include "presentation/style/styletokens.h"

#include <QAction>
#include <QGridLayout>
#include <QDate>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSizeGrip>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <algorithm>
#include "presentation/pages/auditpage.h"
#include "presentation/pages/noticespage.h"
#include "presentation/pages/settingspage.h"
#include "presentation/pages/statisticspage.h"

MainWindow::~MainWindow() = default;

void MainWindow::loadData(const Library::OperationResult &startupResult,
                          const DataRevisions &initialRevisions,
                          const QString &revisionError)
{
    if (services.remote) {
        dataLoaded = true;
        statusBar()->showMessage("网络模式 · 请登录");
        return;
    }
    if (!startupResult.ok) {
        lastDataError = startupResult.message;
        statusBar()->showMessage("数据库连接失败：" + startupResult.message, 15000);
        return;
    }
    if (!revisionError.isEmpty()) {
        lastDataError = revisionError;
        statusBar()->showMessage("数据版本读取失败：" + revisionError, 10000);
        return;
    }
    observedRevisions = initialRevisions;
    dataLoaded = true;
    const auto readers = services.userService.allReaders();
    const auto workers = services.userService.allWorkers();
    if (readers.ok && workers.ok && readers.items.isEmpty() && workers.items.isEmpty()) {
        statusBar()->showMessage(
            "数据库已连接，但没有可登录账号。请先执行 sql/library_mvp.sql 初始化数据。", 15000);
    } else {
        statusBar()->showMessage("已连接 MySQL，数据加载完成。", 5000);
    }
}

void MainWindow::refreshLoadedData()
{
    if (services.remote && mainContent) {
        loadCatalog();
        auto *current = mainContent->currentWidget();
        if (current == dashboardPage) refreshDashboard();
        else refreshNotifications();
        if (current == bookManagementPage) {
            bookManagementPage->refreshKinds();
            bookManagementPage->refresh();
        }
        if (current == kindPage) kindPage->refresh();
        if (current == borrowPage) borrowPage->refresh();
        if (current == readerManagementPage) readerManagementPage->refresh();
        if (current == workerManagementPage) workerManagementPage->refresh();
        if (current == statisticsPage) statisticsPage->refresh();
        return;
    }
    refreshBooks();
    refreshLoans();
    if (readerManagementPage && services.authService.canManageReaders(appContext.session())) {
        readerManagementPage->refresh();
    }
    if (workerManagementPage && services.authService.canManageWorkers(appContext.session())) {
        workerManagementPage->refresh();
    }
    if (statisticsPage && services.authService.canViewStatistics(appContext.session())) {
        statisticsPage->refresh();
    }
}

void MainWindow::syncRemoteChanges(qint64 core, qint64 settings,
                                   qint64 notices, qint64 audit)
{
    const DataRevisions latest{core, settings, notices, audit};

    if (latest.core != observedRevisions.core) {
        observedRevisions.core = latest.core;
        refreshLoadedData();
        statusBar()->showMessage("已同步其他客户端的业务数据。", 3000);
    }

    if (latest.settings != observedRevisions.settings) {
        const auto result = services.settingsService.reload();
        if (!result.ok) {
            statusBar()->showMessage("远端系统设置刷新失败：" + result.message, 10000);
        } else {
            observedRevisions.settings = latest.settings;
            if (borrowPage && (!services.remote || borrowPage->isVisible())) {
                borrowPage->refresh();
            }
            if (settingsPage) {
                settingsPage->refreshFromStore();
            }
        }
    }

    if (latest.notices != observedRevisions.notices) {
        refreshNotifications();
        if (noticesPage && (!services.remote || noticesPage->isVisible()) && services.authService.canManageWorkers(appContext.session())) {
            noticesPage->refresh();
        }
        observedRevisions.notices = latest.notices;
    }

    if (latest.audit != observedRevisions.audit) {
        if (auditPage && (!services.remote || auditPage->isVisible())) {
            auditPage->refresh();
        }
        observedRevisions.audit = latest.audit;
    }
}

void MainWindow::buildLoginPage() {
    namespace Tokens = Library::Presentation::Tokens;
    pages = new QStackedWidget(this);
    setCentralWidget(pages);

    // 登录壳：与主界面同款 30px 自定义标题栏 + 右下角缩放手柄。
    // loginpage.cpp 保持冻结，缩放能力完全由外壳提供。
    loginShell = new QWidget;
    loginShell->setObjectName(QStringLiteral("loginShell"));
    loginShell->setAttribute(Qt::WA_StyledBackground, true);
    auto *root = new QVBoxLayout(loginShell);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    loginTitleBar = new QFrame(loginShell);
    loginTitleBar->setObjectName(QStringLiteral("titleBar"));
    loginTitleBar->setAttribute(Qt::WA_StyledBackground, true);
    loginTitleBar->setFixedHeight(Tokens::TitleBarHeight);
    auto *bar = new QHBoxLayout(loginTitleBar);
    bar->setContentsMargins(14, 0, 6, 0);
    bar->setSpacing(8);
    auto *mark = new QLabel(QStringLiteral("图"), loginTitleBar);
    mark->setObjectName(QStringLiteral("titleBarMark"));
    mark->setAlignment(Qt::AlignCenter);
    bar->addWidget(mark);
    auto *text = new QLabel(QStringLiteral("智慧图书馆管理系统 · 登录"), loginTitleBar);
    text->setObjectName(QStringLiteral("titleBarText"));
    bar->addWidget(text);
    bar->addStretch();
    const QStringList glyphs = {QStringLiteral("─"), QStringLiteral("□"), QStringLiteral("✕")};
    for (int i = 0; i < glyphs.size(); ++i) {
        auto *button = new QToolButton(loginTitleBar);
        button->setObjectName(QStringLiteral("titleBarCtrl"));
        button->setText(glyphs.at(i));
        button->setToolTip(i == 0 ? QStringLiteral("最小化")
                                 : i == 1 ? QStringLiteral("最大化 / 还原")
                                          : QStringLiteral("关闭"));
        if (i == 2) button->setProperty("closeButton", QStringLiteral("true"));
        bar->addWidget(button);
        if (i == 0) connect(button, &QToolButton::clicked, this, &QMainWindow::showMinimized);
        if (i == 1) connect(button, &QToolButton::clicked, this, [this] {
            isMaximized() ? showNormal() : showMaximized();
        });
        if (i == 2) connect(button, &QToolButton::clicked, this, &QMainWindow::close);
    }
    loginTitleBar->installEventFilter(this);
    root->addWidget(loginTitleBar);

    loginPage = new LoginPage;
    root->addWidget(loginPage, 1);
    loginGrip = new QSizeGrip(loginShell);
    loginGrip->setFixedSize(14, 14);
    loginGrip->setToolTip(QStringLiteral("拖动可调整登录窗口大小"));
    loginGrip->raise();

    // 无边框窗口没有系统缩放边框：开启鼠标跟踪以便边缘显示缩放光标。
    loginShell->setMouseTracking(true);
    for (auto *child : loginShell->findChildren<QWidget *>()) {
        child->setMouseTracking(true);
    }

    pages->addWidget(loginShell);
    connect(loginPage, &LoginPage::loginRequested, this, &MainWindow::login);
}

// MainWindow::buildMainPage() 与视觉稿框架实现见 mainwindow_shell.cpp

void MainWindow::showPage(int index)
{
    if (index == 1 || index == 5) {
        mainContent->setCurrentWidget(mainPages.at(1));
        return;
    }
    if (index >= 0 && index < mainPages.size()) {
        mainContent->setCurrentWidget(mainPages.at(index));
    }
}

DashboardPage *MainWindow::createDashboardPage()
{
    Library::DashboardSnapshot snapshot;
    const bool dashboardVisible = appContext.session().role != Library::WorkerRole::Administrator;
    if (dashboardVisible) {
        const auto loaded = services.dashboardService.load(appContext.session(), snapshot);
        if (!loaded.ok) {
            statusBar()->showMessage("首页数据加载失败：" + loaded.message, 10000);
        }
    }
    auto *page = new DashboardPage(appContext.session(), snapshot);
    // 趋势图与最新借阅记录使用应用层借阅读模型，页面不写 SQL、不编造数据。
    if (dashboardVisible) {
        Library::Application::BorrowQuery loanQuery;
        loanQuery.today = QDate::currentDate();
        const auto loanViews = services.loanService.searchLoans(appContext.session(), loanQuery);
        if (loanViews.ok) page->setLoanViews(loanViews.items);
    }
    connect(page, &DashboardPage::bookDrawerRequested, this, &MainWindow::showBookDrawer);
    connect(page, &DashboardPage::catalogRequested, this, [this](const QString &query) {
        catalogPage->setSearchQuery(query);
        navigation->setCurrentRow(2);
    });
    connect(page, &DashboardPage::categoryRequested, this,
            [this](const QString &category) {
        catalogPage->setCategoryFilter(category);
        navigation->setCurrentRow(2);
    });
    connect(page, &DashboardPage::myLibraryRequested, this,
            [this] { navigation->setCurrentRow(1); });
    connect(page, &DashboardPage::statisticsRequested, this,
            [this] { navigation->setCurrentRow(8); });
    connect(page, &DashboardPage::bookManagementRequested, this,
            [this] { navigation->setCurrentRow(3); });
    connect(page, &DashboardPage::circulationManagementRequested, this,
            [this] { navigation->setCurrentRow(5); });
    connect(page, &DashboardPage::readerManagementRequested, this,
            [this] { navigation->setCurrentRow(6); });
    connect(page, &DashboardPage::staffManagementRequested, this,
            [this] { navigation->setCurrentRow(7); });
    connect(page, &DashboardPage::settingsRequested, this,
            [this] { navigation->setCurrentRow(9); });
    connect(page, &DashboardPage::auditRequested, this,
            [this] { navigation->setCurrentRow(11); });
    connect(page, &DashboardPage::bookSelected, this,
            [this](int bookId, const QString &category) {
        detailPage->setReturnCategory(category);
        if (services.remote) {
            const auto book = services.bookService.findBook(bookId);
            if (!book) return error("未能获取图书详情。");
            detailPage->setBooks({*book});
        }
        if (detailPage->showBook(bookId)) {
            mainContent->setCurrentWidget(detailPage);
        }
    });
    dashboardPage = page;
    return page;
}

void MainWindow::refreshDashboard()
{
    // 管理员无数据总览页面，不加载首页读模型；通知徽标仍照常刷新。
    if (dashboardPage && appContext.session().role != Library::WorkerRole::Administrator) {
        Library::DashboardSnapshot snapshot;
        const auto loaded = services.dashboardService.load(appContext.session(), snapshot);
        if (loaded.ok) {
            dashboardPage->setData(snapshot);
            Library::Application::BorrowQuery loanQuery;
            loanQuery.today = QDate::currentDate();
            const auto loanViews = services.loanService.searchLoans(appContext.session(),
                                                                    loanQuery);
            if (loanViews.ok) dashboardPage->setLoanViews(loanViews.items);
        } else {
            statusBar()->showMessage("首页数据加载失败：" + loaded.message, 10000);
        }
    }
    refreshNotifications();
}

void MainWindow::refreshNotifications()
{
    if (!notificationBadge) {
        return;
    }
    Library::NotificationSnapshot snapshot;
    const auto loaded = services.notificationService.load(appContext.session(), snapshot);
    if (!loaded.ok) {
        notificationBadge->hide();
        statusBar()->showMessage("通知刷新失败：" + loaded.message, 10000);
        return;
    }

    const int notificationCount = snapshot.totalCount();
    notificationBadge->setText(notificationCount > 99
                                    ? QStringLiteral("99+")
                                    : QString::number(notificationCount));
    notificationBadge->setVisible(notificationCount > 0);
    notificationBadge->setAccessibleName(
        QStringLiteral("%1 条提醒").arg(notificationCount));
}

void MainWindow::handleSyncError(const QString &message)
{
    statusBar()->showMessage("多客户端同步检查失败：" + message, 10000);
}

void MainWindow::handleSyncRecovered()
{
    statusBar()->showMessage("多客户端数据同步已恢复。", 5000);
}

void MainWindow::showBorrowPage()
{
    const auto session = appContext.session();
    if (!borrowPage || mainPages.size() < 2
        || (session.role != Library::WorkerRole::Reader
            && session.role != Library::WorkerRole::Librarian)) {
        return;
    }
    const int row = session.role == Library::WorkerRole::Reader ? 1 : 5;
    if (navigation->currentRow() != row) {
        navigation->setCurrentRow(row);
    }
    mainContent->setCurrentWidget(mainPages.at(1));
}

void MainWindow::audit(const QString &action, const QString &detail)
{
    if (services.remote) return; // 远程操作由服务端记录。
    const auto result = services.auditService.record(appContext.session(), action, detail);
    if (!result.ok) {
        statusBar()->showMessage("操作日志保存失败：" + result.message, 10000);
    }
}

void MainWindow::error(const QString &message)
{
    QMessageBox::warning(this, "操作提示", message);
}
