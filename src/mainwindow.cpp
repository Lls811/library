#include "mainwindow.h"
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
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QThread>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <algorithm>
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/settingspage.h"
#include "include/team4_statistics/statisticspage.h"
#include "include/database/databaserevisionwatcher.h"

namespace {

QIcon notificationBellIcon()
{
    QPixmap pixmap(24, 24);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#176F82")));

    QPainterPath bell;
    bell.moveTo(5, 17);
    bell.cubicTo(6.7, 15.5, 7.2, 14.2, 7.2, 12.1);
    bell.lineTo(7.2, 10.1);
    bell.cubicTo(7.2, 6.9, 9.2, 4.5, 12, 4.1);
    bell.cubicTo(14.8, 4.5, 16.8, 6.9, 16.8, 10.1);
    bell.lineTo(16.8, 12.1);
    bell.cubicTo(16.8, 14.2, 17.3, 15.5, 19, 17);
    bell.closeSubpath();
    painter.drawPath(bell);
    painter.drawRoundedRect(QRectF(9, 17, 6, 2), 1, 1);
    painter.drawEllipse(QRectF(10.5, 19.5, 3, 3));
    return QIcon(pixmap);
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), bookService(books, kinds), kindService(kinds, books),
      userService(readers, workers), workerService(workers, readers),
      statisticsService(books, loans, readers, workers),
      borrowService(books, loans, reservations, readers, &informationService)
{
    // 构造阶段只完成数据准备和登录页创建，主页面在登录成功后按需创建。
    resize(1100, 700);
    setWindowTitle("Books Management System");
    setStyleSheet(QStringLiteral(
        "QMainWindow,#mainShell{background:#F5F8F9;color:#263B42;}"
        "QToolTip{background:#263B42;color:white;border:0;padding:5px 8px;}"
        "QListWidget#sideNav,QStackedWidget#pageContent{background:#FFFFFF;"
        "border:1px solid #DDE6E9;border-radius:12px;}"
        "QListWidget#sideNav{padding:6px;}"
        "QListWidget#sideNav::item{padding:10px;border-radius:8px;min-height:24px;}"
        "QListWidget#sideNav::item:hover{background:#EAF6F8;}"
        "QListWidget#sideNav::item:selected{background:#DDF3F7;color:#167F98;}"
        "QLineEdit,QComboBox,QDateEdit,QSpinBox,QDoubleSpinBox,QTextEdit,QPlainTextEdit{"
        "min-height:34px;padding:2px 8px;border:1px solid #D9D5CC;"
        "border-radius:8px;background:white;}"
        "QLineEdit:focus,QComboBox:focus,QDateEdit:focus,QSpinBox:focus,"
        "QDoubleSpinBox:focus,QTextEdit:focus,QPlainTextEdit:focus{border:1px solid #37AFC6;}"
        "QPushButton{min-height:34px;padding:2px 12px;border:1px solid #D9D5CC;"
        "border-radius:8px;background:white;color:#176F82;}"
        "QPushButton:hover{background:#EAF6F8;}"
        "QPushButton:disabled{color:#9A9A94;background:#F2F1EC;}"
        "QPushButton#primaryButton{background:#198CA5;color:white;border:0;}"
        "QPushButton#primaryButton:hover{background:#14788D;}"
        "QToolButton#profileButton{min-height:36px;padding:2px 12px;border:1px solid #D9D5CC;"
        "border-radius:8px;background:white;color:#176F82;font-weight:600;}"
        "QToolButton#profileButton:hover{background:#EAF6F8;}"
        "QToolButton#notificationsButton{min-width:38px;max-width:38px;"
        "min-height:38px;max-height:38px;border:1px solid #D9D5CC;"
        "border-radius:19px;background:white;padding:0;}"
        "QToolButton#notificationsButton:hover{background:#EAF6F8;}"
        "QLabel#notificationBadge{background:#E35454;color:white;border:2px solid white;"
        "border-radius:10px;font-size:10px;font-weight:700;min-width:16px;"
        "min-height:16px;max-height:16px;padding:0 2px;}"
        "QToolButton#navToggle{min-width:38px;min-height:36px;border:0;"
        "border-radius:8px;background:transparent;color:#198CA5;}"
        "QToolButton#navToggle:hover{background:#EAF6F8;}"
        "QLineEdit#discoverySearchEdit{font-size:16px;min-height:42px;}"
        "QPushButton#advancedSearchButton{border:0;color:#16849B;text-decoration:underline;}"
        "QListWidget#popularCategories{border:0;background:transparent;}"
        "QListWidget#popularCategories::item{background:#EAF6F8;color:#176F82;"
        "border:1px solid #D4EDF1;border-radius:16px;padding:8px 12px;}"
        "QListWidget#popularCategories::item:hover{background:#DDF3F7;}"
        "QListWidget#recommendationGrid{border:0;background:transparent;}"
        "QListWidget#recommendationGrid::item{background:white;border:1px solid #DDE6E9;"
        "border-radius:10px;padding:8px;color:#263B42;}"
        "QListWidget#recommendationGrid::item:hover{border:1px solid #37AFC6;"
        "background:#F7FCFD;}"
        "QFrame#loginPanel{background:white;border:1px solid #E5E1D8;border-radius:14px;}"
        "QMenu{background:white;border:1px solid #E5E1D8;padding:6px;}"
        "QMenu::item{padding:8px 24px;border-radius:4px;}"
        "QMenu::item:selected{background:#EAF6F8;color:#176F82;}"
        "QMenu::item:disabled{color:#59656A;}"
        "QMenu::separator{height:1px;margin:5px 8px;background:#E5E1D8;}"
        "QTableWidget{background:white;border:1px solid #E5E1D8;gridline-color:#EEEAE3;}"
        "QTableWidget::item{padding:6px;}"
        "QTableWidget::item:selected{background:#DDF3F7;color:#176F82;}"
        "QHeaderView::section{background:#F2F1EC;color:#34484D;padding:8px;"
        "border:0;border-bottom:1px solid #E5E1D8;font-weight:600;}"
        "QLabel#pageTitle,QLabel#bookTitle{font-size:24px;font-weight:700;color:#176F82;}"
        "QGroupBox{font-weight:600;border:1px solid #E5E1D8;border-radius:10px;"
        "margin-top:12px;padding-top:10px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 4px;color:#1F3A44;}"
    ));
    loadData();
    if (dataLoaded) {
        syncThread = new QThread(this);
        revisionWatcher = new DatabaseRevisionWatcher;
        revisionWatcher->moveToThread(syncThread);
        connect(syncThread, &QThread::started, revisionWatcher,
                &DatabaseRevisionWatcher::start);
        connect(revisionWatcher, &DatabaseRevisionWatcher::revisionsChanged,
                this, &MainWindow::syncRemoteChanges);
        connect(revisionWatcher, &DatabaseRevisionWatcher::errorOccurred,
                this, [this](const QString &message) {
            statusBar()->showMessage("多客户端同步检查失败：" + message, 10000);
        });
        connect(revisionWatcher, &DatabaseRevisionWatcher::recovered,
                this, [this] {
            statusBar()->showMessage("多客户端数据同步已恢复。", 5000);
        });
        connect(syncThread, &QThread::finished, revisionWatcher, &QObject::deleteLater);
        syncThread->start();
    }
    buildLoginPage();
}

MainWindow::~MainWindow()
{
    if (syncThread && syncThread->isRunning()) {
        syncThread->quit();
        syncThread->wait();
    }
}

void MainWindow::loadData()
{
    if (!database.open()) {
        statusBar()->showMessage("数据库连接失败：" + database.lastError(), 30000);
        return;
    }
    const auto settingsResult = informationService.attachDatabase(&database);
    if (!settingsResult.ok) {
        statusBar()->showMessage("系统设置加载/迁移失败：" + settingsResult.message, 30000);
        return;
    }
    const auto noticesResult = noticeService.attachDatabase(&database);
    if (!noticesResult.ok) {
        statusBar()->showMessage("公告加载/迁移失败：" + noticesResult.message, 30000);
        return;
    }
    const auto auditResult = auditLogService.attachDatabase(&database);
    if (!auditResult.ok) {
        statusBar()->showMessage("操作日志加载/迁移失败：" + auditResult.message, 30000);
        return;
    }
    if (!database.load(books, readers, loans, reservations, kinds, nextBookId, nextReaderId)) {
        statusBar()->showMessage("业务数据加载失败：" + database.lastError(), 10000);
        return;
    }
    if (!database.loadUserAccounts(readers, workers, nextWorkerId)) {
        statusBar()->showMessage("用户和馆员账号加载失败：" + database.lastError(), 10000);
        return;
    }
    if (!database.loadDataRevisions(observedRevisions)) {
        statusBar()->showMessage("数据版本读取失败：" + database.lastError(), 10000);
        return;
    }
    observedRevisions.core = database.coreRevision();
    dataLoaded = true;
    if (readers.isEmpty() && workers.isEmpty()) {
        statusBar()->showMessage(
            "数据库已连接，但没有可登录账号。请先执行 sql/library_mvp.sql 初始化数据。", 30000);
    } else {
        statusBar()->showMessage("已连接 MySQL，数据加载完成。", 5000);
    }
}

void MainWindow::saveData()
{
    if (!database.isReady()) {
        statusBar()->showMessage("数据库不可用，修改仅保存在当前运行中。", 8000);
        return;
    }
    if (!database.saveAll(books, readers, loans, reservations, kinds, workers)) {
        if (database.lastSaveWasConflict()) {
            if (reloadCoreData()) {
                refreshLoadedData();
                QTimer::singleShot(0, this, [this] {
                    statusBar()->showMessage(
                        "其他客户端已修改数据，本次修改未保存；已载入最新数据，请重新操作。",
                        10000);
                });
            } else {
                const auto message = "并发冲突后重新加载失败：" + database.lastError();
                QTimer::singleShot(0, this, [this, message] {
                    statusBar()->showMessage(message, 10000);
                });
            }
            return;
        }
        const auto message = "数据保存失败：" + database.lastError();
        QTimer::singleShot(0, this, [this, message] {
            statusBar()->showMessage(message, 10000);
        });
        return;
    }
    observedRevisions.core = database.coreRevision();
}

bool MainWindow::reloadCoreData()
{
    QList<Book> latestBooks;
    QList<Reader> latestReaders;
    QList<Loan> latestLoans;
    QList<Reservation> latestReservations;
    QList<Library::Kind> latestKinds;
    QList<Library::Worker> latestWorkers;
    int latestNextBookId = 1000;
    int latestNextReaderId = 1;
    int latestNextWorkerId = 10000;

    if (!database.load(latestBooks, latestReaders, latestLoans, latestReservations,
                       latestKinds, latestNextBookId, latestNextReaderId)
        || !database.loadUserAccounts(latestReaders, latestWorkers, latestNextWorkerId)) {
        return false;
    }

    books = std::move(latestBooks);
    readers = std::move(latestReaders);
    loans = std::move(latestLoans);
    reservations = std::move(latestReservations);
    kinds = std::move(latestKinds);
    workers = std::move(latestWorkers);
    nextBookId = latestNextBookId;
    nextReaderId = latestNextReaderId;
    nextWorkerId = latestNextWorkerId;
    observedRevisions.core = database.coreRevision();
    return true;
}

void MainWindow::refreshLoadedData()
{
    refreshBooks();
    refreshLoans();
    if (readerManagementPage) {
        readerManagementPage->refresh();
    }
    if (workerManagementPage) {
        workerManagementPage->refresh();
    }
    if (mainContent) {
        QWidget *current = mainContent->currentWidget();
        if (auto *page = qobject_cast<Library::Team4::StatisticsPage *>(current)) {
            page->refresh();
        }
    }
}

void MainWindow::syncRemoteChanges(qint64 core, qint64 settings,
                                   qint64 notices, qint64 audit)
{
    const DataRevisions latest{core, settings, notices, audit};

    if (latest.core != observedRevisions.core) {
        if (!reloadCoreData()) {
            statusBar()->showMessage("远端业务数据刷新失败：" + database.lastError(), 10000);
            return;
        }
        refreshLoadedData();
        statusBar()->showMessage("已同步其他客户端的业务数据。", 3000);
    }

    if (latest.settings != observedRevisions.settings) {
        const auto result = informationService.reload();
        if (!result.ok) {
            statusBar()->showMessage("远端系统设置刷新失败：" + result.message, 10000);
        } else {
            observedRevisions.settings = latest.settings;
            if (borrowPage) {
                borrowPage->refresh();
            }
            if (mainContent) {
                if (auto *page = qobject_cast<Library::Team4::SettingsPage *>(
                        mainContent->currentWidget())) {
                    page->refreshFromStore();
                }
            }
        }
    }

    if (latest.notices != observedRevisions.notices) {
        refreshNotifications();
        if (noticesPage) {
            noticesPage->refresh();
        }
        observedRevisions.notices = latest.notices;
    }

    if (latest.audit != observedRevisions.audit) {
        if (mainContent) {
            if (auto *page = qobject_cast<Library::Team4::AuditPage *>(
                    mainContent->currentWidget())) {
                page->refresh();
            }
        }
        observedRevisions.audit = latest.audit;
    }
}

void MainWindow::buildLoginPage() {
    pages = new QStackedWidget(this);
    setCentralWidget(pages);
    loginPage = new LoginPage;
    pages->addWidget(loginPage);
    connect(loginPage, &LoginPage::loginRequested, this, &MainWindow::login);
}

void MainWindow::buildMainPage() {
    // 主界面只创建一次，重复登录时复用已有页面和数据表。
    if (pages->count() > 1) {
        QWidget *previousDashboard = mainPages.at(0);
        auto *dashboard = createDashboardPage();
        mainContent->insertWidget(0, dashboard);
        mainPages[0] = dashboard;
        mainContent->removeWidget(previousDashboard);
        previousDashboard->deleteLater();
        return;
    }

    auto *p = new QWidget;
    p->setObjectName(QStringLiteral("mainShell"));
    auto *v = new QVBoxLayout(p);
    v->setContentsMargins(18, 14, 18, 18);
    v->setSpacing(14);
    auto *top = new QHBoxLayout;
    auto *navToggle = new QToolButton;
    navToggle->setObjectName(QStringLiteral("navToggle"));
    navToggle->setIcon(style()->standardIcon(QStyle::SP_TitleBarMenuButton));
    navToggle->setToolTip(QStringLiteral("展开导航"));
    auto *notificationButton = new QToolButton;
    notificationButton->setObjectName(QStringLiteral("notificationsButton"));
    notificationButton->setAccessibleName(QStringLiteral("通知中心"));
    notificationButton->setIcon(notificationBellIcon());
    notificationButton->setIconSize(QSize(20, 20));
    notificationButton->setPopupMode(QToolButton::InstantPopup);
    auto *notificationMenu = new QMenu(notificationButton);
    notificationMenu->setMinimumWidth(360);
    notificationButton->setMenu(notificationMenu);
    auto *notificationContainer = new QWidget;
    auto *notificationLayout = new QGridLayout(notificationContainer);
    notificationLayout->setContentsMargins(0, 0, 0, 0);
    notificationLayout->setSpacing(0);
    notificationLayout->addWidget(notificationButton, 0, 0);
    notificationBadge = new QLabel(notificationContainer);
    notificationBadge->setObjectName(QStringLiteral("notificationBadge"));
    notificationBadge->setAlignment(Qt::AlignCenter);
    notificationBadge->hide();
    notificationLayout->addWidget(notificationBadge, 0, 0, Qt::AlignTop | Qt::AlignRight);
    profileButton = new QToolButton;
    profileButton->setObjectName(QStringLiteral("profileButton"));
    profileButton->setText(QStringLiteral("个人中心"));
    profileButton->setPopupMode(QToolButton::InstantPopup);
    auto *userMenu = new QMenu(profileButton);
    auto *profileHeading = userMenu->addAction(QStringLiteral("个人信息"));
    auto *profileName = userMenu->addAction(QString());
    auto *profileAccount = userMenu->addAction(QString());
    auto *profileRole = userMenu->addAction(QString());
    profileHeading->setEnabled(false);
    profileName->setEnabled(false);
    profileAccount->setEnabled(false);
    profileRole->setEnabled(false);
    userMenu->addSeparator();
    auto *changePassword = userMenu->addAction(QStringLiteral("修改本人密码"));
    auto *logout = userMenu->addAction(QStringLiteral("退出登录"));
    profileButton->setMenu(userMenu);
    connect(userMenu, &QMenu::aboutToShow, this,
            [this, profileName, profileAccount, profileRole] {
        const auto session = appContext.session();
        QString roleName;
        switch (session.role) {
        case Library::WorkerRole::Reader:
            roleName = QStringLiteral("读者");
            break;
        case Library::WorkerRole::Librarian:
            roleName = QStringLiteral("馆员");
            break;
        case Library::WorkerRole::Administrator:
            roleName = QStringLiteral("管理员");
            break;
        case Library::WorkerRole::Statistician:
            roleName = QStringLiteral("统计员");
            break;
        }
        profileName->setText(QStringLiteral("姓名：%1").arg(session.displayName));
        profileAccount->setText(QStringLiteral("账号：%1").arg(session.username));
        profileRole->setText(QStringLiteral("身份：%1").arg(roleName));
    });

    auto *brand = new QLabel(QStringLiteral("图书馆"));
    brand->setStyleSheet(QStringLiteral("font-size:20px;font-weight:700;color:#176F82;"));
    top->addWidget(navToggle);
    top->addWidget(brand);
    top->addStretch();
    top->addWidget(notificationContainer);
    top->addWidget(profileButton);
    v->addLayout(top);

    auto *body = new QHBoxLayout;
    body->setSpacing(14);
    navigation = new QListWidget;
    navigation->setObjectName(QStringLiteral("sideNav"));
    navigation->setFixedWidth(64);
    navigation->setSpacing(4);
    navigation->setIconSize(QSize(22, 22));
    mainContent = new QStackedWidget;
    mainContent->setObjectName(QStringLiteral("pageContent"));

    auto addPage = [this](const QString &title, QWidget *page) {
        auto *item = new QListWidgetItem(title, navigation);
        item->setData(Qt::UserRole, title);
        item->setData(Qt::AccessibleTextRole, title);
        item->setToolTip(title);
        mainPages.append(page);
        mainContent->addWidget(page);
    };
    addPage(QStringLiteral("首页"), createDashboardPage());
    borrowPage = new Library::Team2::BorrowPage(borrowService);
    addPage(QStringLiteral("我的图书馆"), borrowPage);
    catalogPage = new Library::Team1::BooksPage(books);
    addPage(QStringLiteral("图书目录"), catalogPage);
    bookManagementPage = new Library::Team1::BookPage(bookService, kindService);
    addPage(QStringLiteral("图书管理"), bookManagementPage);
    kindPage = new Library::Team1::KindPage(kindService);
    addPage(QStringLiteral("分类管理"), kindPage);
    addPage(QStringLiteral("借阅管理"), new QWidget);
    readerManagementPage = new ReaderManagementPage(userService, readers, workers,
                                                    nextReaderId);
    connect(readerManagementPage, &ReaderManagementPage::dataChanged,
            this, [this] {
        saveData();
        refreshDashboard();
    });
    connect(readerManagementPage, &ReaderManagementPage::loansChanged,
            this, &MainWindow::refreshLoans);
    connect(readerManagementPage, &ReaderManagementPage::errorOccurred,
            this, &MainWindow::error);
    addPage(QStringLiteral("读者管理"), readerManagementPage);

    workerManagementPage = new WorkerManagementPage(workerService, workers, readers,
                                                    nextWorkerId);
    connect(workerManagementPage, &WorkerManagementPage::dataChanged,
            this, &MainWindow::saveData);
    connect(workerManagementPage, &WorkerManagementPage::errorOccurred,
            this, &MainWindow::error);
    addPage(QStringLiteral("馆员管理"), workerManagementPage);
    addPage(QStringLiteral("统计看板"), new Library::Team4::StatisticsPage(&statisticsService));
    addPage(QStringLiteral("系统设置"), new Library::Team4::SettingsPage(&informationService));
    noticesPage = new Library::Team4::NoticesPage(&noticeService);
    addPage(QStringLiteral("公告管理"), noticesPage);
    addPage(QStringLiteral("操作日志"), new Library::Team4::AuditPage(&auditLogService));

    const QStyle::StandardPixmap navigationIcons[] = {
        QStyle::SP_ComputerIcon,
        QStyle::SP_DirHomeIcon,
        QStyle::SP_FileDialogContentsView,
        QStyle::SP_FileDialogDetailedView,
        QStyle::SP_DirIcon,
        QStyle::SP_BrowserReload,
        QStyle::SP_DirHomeIcon,
        QStyle::SP_FileDialogInfoView,
        QStyle::SP_ComputerIcon,
        QStyle::SP_FileDialogDetailedView,
        QStyle::SP_MessageBoxInformation,
        QStyle::SP_FileDialogInfoView
    };
    for (int i = 0; i < navigation->count(); ++i) {
        auto *item = navigation->item(i);
        item->setIcon(style()->standardIcon(navigationIcons[i]));
        item->setText(QString());
        item->setTextAlignment(Qt::AlignCenter);
    }

    detailPage = new Library::Team1::BookDetailPage(books);
    mainContent->addWidget(detailPage);

    body->addWidget(navigation);
    body->addWidget(mainContent, 1);
    v->addLayout(body, 1);

    connect(navToggle, &QToolButton::clicked, this, [this, navToggle] {
        const bool expanded = navigation->width() < 100;
        navigation->setFixedWidth(expanded ? 190 : 64);
        for (int i = 0; i < navigation->count(); ++i) {
            auto *item = navigation->item(i);
            item->setText(expanded ? item->data(Qt::UserRole).toString() : QString());
            item->setTextAlignment(expanded ? Qt::AlignVCenter | Qt::AlignLeft
                                            : Qt::AlignCenter);
        }
        navToggle->setToolTip(expanded ? QStringLiteral("收起导航")
                                       : QStringLiteral("展开导航"));
    });

    // 切到统计/公告/日志页时自动刷新，保证看到最新数据。
    connect(mainContent, &QStackedWidget::currentChanged, this, [this](int) {
        QWidget *current = mainContent->currentWidget();
        if (current == mainPages.value(0)) {
            refreshDashboard();
        }
        if (current == borrowPage) {
            const auto settingsResult = informationService.reload();
            if (!settingsResult.ok) {
                statusBar()->showMessage("系统设置刷新失败：" + settingsResult.message, 10000);
            }
            borrowPage->refresh();
        }
        if (current == readerManagementPage) {
            readerManagementPage->refresh();
        }
        if (current == workerManagementPage) {
            workerManagementPage->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::StatisticsPage *>(current)) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::SettingsPage *>(current)) {
            page->refreshFromStore();
        }
        if (auto *page = qobject_cast<Library::Team4::NoticesPage *>(current)) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::AuditPage *>(current)) {
            page->refresh();
        }
    });
    connect(notificationMenu, &QMenu::aboutToShow, this, [this, notificationMenu] {
        refreshNotifications();
        notificationMenu->clear();
        auto *heading = notificationMenu->addAction(QStringLiteral("通知中心"));
        heading->setEnabled(false);
        notificationMenu->addSeparator();

        int itemCount = 0;
        const auto notices = noticeService.all();
        for (const auto &notice : notices) {
            if (!notice.published) {
                continue;
            }
            auto *action = notificationMenu->addAction(
                QStringLiteral("图书馆公告 · %1").arg(notice.title));
            const QString content = notice.content;
            const QString title = notice.title;
            connect(action, &QAction::triggered, this, [this, title, content] {
                QMessageBox::information(this, title, content);
            });
            ++itemCount;
        }

        const auto session = appContext.session();
        const QDate today = QDate::currentDate();
        QList<Loan> overdueLoans;
        QList<Loan> dueSoonLoans;
        if (session.role != Library::WorkerRole::Statistician) {
            for (const auto &loan : loans) {
                if (loan.returned || !loan.dueDate.isValid()) {
                    continue;
                }
                if (session.role == Library::WorkerRole::Reader && loan.readerId != session.userId) {
                    continue;
                }
                if (loan.dueDate < today) {
                    overdueLoans.append(loan);
                } else if (loan.dueDate <= today.addDays(7)) {
                    dueSoonLoans.append(loan);
                }
            }
        }
        std::sort(overdueLoans.begin(), overdueLoans.end(), [](const Loan &left, const Loan &right) {
            return left.dueDate < right.dueDate;
        });
        std::sort(dueSoonLoans.begin(), dueSoonLoans.end(), [](const Loan &left, const Loan &right) {
            return left.dueDate < right.dueDate;
        });

        if (!overdueLoans.isEmpty()) {
            if (session.role == Library::WorkerRole::Reader) {
                for (const auto &loan : overdueLoans) {
                    auto *action = notificationMenu->addAction(
                        QStringLiteral("已逾期 %1 天 · %2")
                            .arg(loan.dueDate.daysTo(today))
                            .arg(bookTitle(loan.bookId)));
                    connect(action, &QAction::triggered, this, [this] {
                        borrowPage->showLoans(2);
                        showBorrowPage();
                    });
                    ++itemCount;
                }
            } else {
                auto *action = notificationMenu->addAction(
                    QStringLiteral("逾期借阅：%1 条").arg(overdueLoans.size()));
                connect(action, &QAction::triggered, this, [this] {
                    borrowPage->showLoans(2);
                    showBorrowPage();
                });
                ++itemCount;
            }
        }
        if (!dueSoonLoans.isEmpty()) {
            if (session.role == Library::WorkerRole::Reader) {
                for (const auto &loan : dueSoonLoans) {
                    auto *action = notificationMenu->addAction(
                        QStringLiteral("即将到期 · %1 · %2")
                            .arg(bookTitle(loan.bookId),
                                 loan.dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
                    connect(action, &QAction::triggered, this, [this] {
                        borrowPage->showLoans(4);
                        showBorrowPage();
                    });
                    ++itemCount;
                }
            } else {
                auto *action = notificationMenu->addAction(
                    QStringLiteral("7 天内到期：%1 条").arg(dueSoonLoans.size()));
                connect(action, &QAction::triggered, this, [this] {
                    borrowPage->showLoans(4);
                    showBorrowPage();
                });
                ++itemCount;
            }
        }

        if (itemCount == 0) {
            auto *empty = notificationMenu->addAction(QStringLiteral("暂无提醒"));
            empty->setEnabled(false);
        }
    });
    connect(noticesPage, &Library::Team4::NoticesPage::noticesChanged,
            this, &MainWindow::refreshNotifications);
    connect(navigation, &QListWidget::currentRowChanged, this, &MainWindow::showPage);
    connect(catalogPage, &Library::Team1::BooksPage::bookSelected, this, [this](int bookId) {
        const auto book = std::find_if(books.cbegin(), books.cend(),
                                       [bookId](const Book &item) { return item.id == bookId; });
        detailPage->setReturnCategory(book == books.cend() ? QString() : book->category);
        if (!detailPage->showBook(bookId)) {
            error(QStringLiteral("未找到该图书。"));
            return;
        }
        mainContent->setCurrentWidget(detailPage);
    });
    bookManagementPage->setActiveLoanChecker([this](int bookId) {
        return std::any_of(loans.cbegin(), loans.cend(), [bookId](const Loan &loan) {
            return loan.bookId == bookId && !loan.returned;
        });
    });
    bookManagementPage->setLoanHistoryChecker([this](int bookId) {
        const bool hasLoanHistory =
            std::any_of(loans.cbegin(), loans.cend(), [bookId](const Loan &loan) {
                return loan.bookId == bookId;
            });
        const bool hasReservationHistory =
            std::any_of(reservations.cbegin(), reservations.cend(),
                        [bookId](const Reservation &reservation) {
                            return reservation.bookId == bookId;
                        });
        return hasLoanHistory || hasReservationHistory;
    });
    connect(bookManagementPage, &Library::Team1::BookPage::booksChanged, this, [this] {
        saveData();
        refreshBooks();
    });
    connect(bookManagementPage, &Library::Team1::BookPage::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 5000); });
    connect(kindPage, &Library::Team1::KindPage::kindsChanged, this, [this] {
        saveData();
        bookManagementPage->refreshKinds();
        refreshBooks();
    });
    connect(kindPage, &Library::Team1::KindPage::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 5000); });
    // 借阅记录/预约变化后统一落库，并刷新图书库存、首页概览和借阅页自身。
    connect(borrowPage, &Library::Team2::BorrowPage::loansChanged, this, [this] {
        saveData();
        refreshBooks();
        refreshDashboard();
    });
    connect(borrowPage, &Library::Team2::BorrowPage::reservationsChanged, this, [this] {
        saveData();
    });
    connect(borrowPage, &Library::Team2::BorrowPage::statusMessage, this,
            [this](const QString &message) { statusBar()->showMessage(message, 5000); });
    connect(borrowPage, &Library::Team2::BorrowPage::auditRequested, this,
            [this](const QString &action, const QString &detail) { audit(action, detail); });
    connect(detailPage, &Library::Team1::BookDetailPage::backRequested, this, [this] {
        const auto category = detailPage->returnCategory();
        if (!category.isEmpty()) {
            catalogPage->setCategoryFilter(category);
        }
        navigation->setCurrentRow(2);
        mainContent->setCurrentWidget(catalogPage);
    });
    connect(detailPage, &Library::Team1::BookDetailPage::relatedBooksRequested, this,
            [this](const QString &keyword) {
        catalogPage->setSearchQuery(keyword);
        navigation->setCurrentRow(2);
    });
    connect(detailPage, &Library::Team1::BookDetailPage::borrowRequested, this,
            [this](int bookId) {
        const auto settingsResult = informationService.reload();
        if (!settingsResult.ok) {
            error("系统设置读取失败：" + settingsResult.message);
            return;
        }
        int readerId = appContext.session().userId;
        if (appContext.session().role != Library::WorkerRole::Reader
            && !appContext.session().canManageBooks()) {
            error(QStringLiteral("当前角色无权办理借阅。"));
            return;
        }
        if (appContext.session().role != Library::WorkerRole::Reader) {
            bool accepted = false;
            readerId = QInputDialog::getInt(this, QStringLiteral("办理借阅"),
                                            QStringLiteral("读者编号："), 1, 1,
                                            999999, 1, &accepted);
            if (!accepted) return;
        }
        // 借期来自“系统设置”，不再硬编码 30 天。
        const auto dueDate = QDate::currentDate().addDays(borrowService.rules().loanDays);
        const auto confirmation = QMessageBox::question(
            this, QStringLiteral("确认借阅"),
            QStringLiteral("预计归还日期：%1\n确认办理借阅？")
                .arg(dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
        if (confirmation != QMessageBox::Yes) return;
        const auto result = borrowPage->borrow(readerId, bookId);
        if (!result.ok) {
            error(result.message);
            return;
        }
        statusBar()->showMessage(result.message, 5000);
        catalogPage->refresh();
        detailPage->showBook(bookId);
    });
    connect(detailPage, &Library::Team1::BookDetailPage::reserveRequested, this,
            [this](int bookId) {
        const auto session = appContext.session();
        if (session.role != Library::WorkerRole::Reader && !session.canManageBooks()) {
            error(QStringLiteral("当前角色无权办理预约。"));
            return;
        }
        int readerId = session.userId;
        if (session.role != Library::WorkerRole::Reader) {
            bool accepted = false;
            readerId = QInputDialog::getInt(this, QStringLiteral("办理预约"),
                                            QStringLiteral("读者编号："), 1, 1,
                                            999999, 1, &accepted);
            if (!accepted) {
                return;
            }
        }
        const auto result = borrowPage->reserve(readerId, bookId);
        if (!result.ok) {
            error(result.message);
            return;
        }
        detailPage->showBook(bookId);
    });

    pages->addWidget(p);
    connect(changePassword, &QAction::triggered, this, &MainWindow::changeOwnPassword);
    connect(logout, &QAction::triggered, this, &MainWindow::logout);
    navigation->setCurrentRow(0);
}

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
    auto *page = new DashboardPage(appContext.session(), books, loans, readers);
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
    connect(page, &DashboardPage::bookSelected, this,
            [this](int bookId, const QString &category) {
        detailPage->setReturnCategory(category);
        if (detailPage->showBook(bookId)) {
            mainContent->setCurrentWidget(detailPage);
        }
    });
    dashboardPage = page;
    return page;
}

void MainWindow::refreshDashboard()
{
    if (dashboardPage) {
        dashboardPage->refresh();
    }
    refreshNotifications();
}

void MainWindow::refreshNotifications()
{
    if (!notificationBadge) {
        return;
    }
    const auto noticesResult = noticeService.reload();
    if (!noticesResult.ok) {
        statusBar()->showMessage("公告刷新失败：" + noticesResult.message, 10000);
    }

    int notificationCount = 0;
    for (const auto &notice : noticeService.all()) {
        if (notice.published) {
            ++notificationCount;
        }
    }

    const auto session = appContext.session();
    const QDate today = QDate::currentDate();
    if (session.role != Library::WorkerRole::Statistician) {
        for (const auto &loan : loans) {
            if (loan.returned || !loan.dueDate.isValid()) {
                continue;
            }
            if (session.role == Library::WorkerRole::Reader && loan.readerId != session.userId) {
                continue;
            }
            if (loan.dueDate < today || loan.dueDate <= today.addDays(7)) {
                ++notificationCount;
            }
        }
    }

    notificationBadge->setText(notificationCount > 99
                                    ? QStringLiteral("99+")
                                    : QString::number(notificationCount));
    notificationBadge->setVisible(notificationCount > 0);
    notificationBadge->setAccessibleName(
        QStringLiteral("%1 条提醒").arg(notificationCount));
}

void MainWindow::showBorrowPage()
{
    if (!borrowPage || mainPages.size() < 2
        || appContext.session().role == Library::WorkerRole::Statistician) {
        return;
    }
    const int row = appContext.session().role == Library::WorkerRole::Reader ? 1 : 5;
    if (navigation->currentRow() != row) {
        navigation->setCurrentRow(row);
    }
    mainContent->setCurrentWidget(mainPages.at(1));
}






























void MainWindow::audit(const QString &action, const QString &detail)
{
    const auto result =
        auditLogService.record(appContext.session().displayName, action, detail);
    if (!result.ok) {
        statusBar()->showMessage("操作日志保存失败：" + result.message, 10000);
    }
}

QString MainWindow::bookTitle(int id) const
{
    for (const auto &book : books) {
        if (book.id == id) {
            return QString::number(id) + " - " + book.title;
        }
    }
    return "未知图书";
}

QString MainWindow::readerName(int id) const
{
    for (const auto &reader : readers) {
        if (reader.id == id) {
            return QString::number(id) + " - " + reader.name;
        }
    }
    return "未知读者";
}

void MainWindow::error(const QString &message)
{
    QMessageBox::warning(this, "操作提示", message);
}
