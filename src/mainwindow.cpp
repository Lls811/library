#include "mainwindow.h"
#include "mainwindow_ui.h"
#include <QAction>
#include <QFormLayout>
#include <QGridLayout>
#include <QDate>
#include <QFrame>
#include <QGroupBox>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMap>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QColor>
#include <QFont>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <algorithm>
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/settingspage.h"
#include "include/team4_statistics/statisticspage.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), bookService(books, kinds), kindService(kinds, books),
      userService(readers, workers), workerService(workers, readers),
      statisticsService(books, loans, readers, workers),
      borrowService(books, loans, reservations, readers, &informationService)
{
    // 构造阶段只完成数据准备和登录页创建，主页面在登录成功后按需创建。
    resize(1200, 760);
    setMinimumSize(1000, 650);
    setWindowTitle(QStringLiteral("智慧图书馆 · 图书管理系统"));
    setStyleSheet(QStringLiteral(
        "QMainWindow,#mainShell{background:#F5F8F9;color:#24363B;"
        "font-family:\"Microsoft YaHei\",\"Segoe UI\";font-size:13px;}"
        "QToolTip{background:#176F82;color:white;border:0;padding:5px 8px;}"
        "QFrame#topBar{background:#FFFFFF;border:1px solid #DFEAEC;border-radius:12px;}"
        "QLabel#topBrand{font-size:18px;font-weight:700;color:#176F82;}"
        "QLabel#topBrandCaption{font-size:11px;color:#64777D;}"
        "QToolButton#navToggle,QToolButton#notificationButton{min-height:34px;"
        "padding:2px 10px;border:1px solid #D8E3E6;border-radius:8px;"
        "background:#FFFFFF;color:#176F82;font-weight:600;}"
        "QToolButton#navToggle:hover,QToolButton#notificationButton:hover{background:#EAF4F6;}"
        "QLineEdit#globalSearch{background:#F5F8F9;border:1px solid #DFEAEC;}"
        "QLineEdit#globalSearch:focus{border:1px solid #198CA5;background:#FFFFFF;}"
        "QListWidget#sideNav,QStackedWidget#pageContent{background:#FFFFFF;"
        "border:1px solid #DFEAEC;border-radius:12px;}"
        "QListWidget#sideNav{padding:10px;outline:0;}"
        "QListWidget#sideNav::item{padding:10px 12px;border-radius:8px;}"
        "QListWidget#sideNav::item:hover{background:#EAF4F6;}"
        "QListWidget#sideNav::item:selected{background:#198CA5;color:white;}"
        "QLineEdit,QComboBox,QDateEdit,QSpinBox,QDoubleSpinBox,QTextEdit,QPlainTextEdit{"
        "min-height:34px;padding:2px 8px;border:1px solid #D8E3E6;"
        "border-radius:8px;background:#FFFFFF;}"
        "QLineEdit:focus,QComboBox:focus,QDateEdit:focus,QSpinBox:focus,"
        "QDoubleSpinBox:focus,QTextEdit:focus,QPlainTextEdit:focus{border:1px solid #198CA5;}"
        "QPushButton{min-height:34px;padding:2px 12px;border:1px solid #D8E3E6;"
        "border-radius:8px;background:#FFFFFF;color:#176F82;}"
        "QPushButton:hover{background:#EAF4F6;}"
        "QPushButton:disabled{color:#9AA9AC;background:#F1F6F7;}"
        "QPushButton#primaryButton{background:#198CA5;color:white;border:0;font-weight:600;}"
        "QPushButton#primaryButton:hover{background:#15778C;}"
        "QToolButton#profileButton{min-height:34px;padding:2px 12px;border:1px solid #D8E3E6;"
        "border-radius:8px;background:#FFFFFF;color:#176F82;font-weight:600;}"
        "QToolButton#profileButton:hover{background:#EAF4F6;}"
        "QFrame#loginPanel{background:#FFFFFF;border:1px solid #DFEAEC;border-radius:16px;}"
        "QWidget#loginSide{background:#F5F8F9;}"
        "QFrame#loginHero{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
        "stop:0 #176F82,stop:1 #198CA5);border:0;}"
        "QLabel#loginHeroEyebrow{color:#C9EDF3;font-size:12px;font-weight:700;}"
        "QLabel#loginHeroTitle{color:#FFFFFF;font-size:44px;font-weight:700;}"
        "QLabel#loginHeroSubtitle{color:#EAF8FA;font-size:19px;}"
        "QLabel#loginHeroBody{color:#E4F5F8;font-size:14px;}"
        "QLabel#loginHeroFooter{color:#C9EDF3;font-size:12px;}"
        "QLabel#loginTitle{font-size:26px;font-weight:700;color:#176F82;}"
        "QLabel#loginSubtitle{font-size:13px;color:#64777D;}"
        "QLabel#loginFooter{font-size:11px;color:#9AA9AC;}"
        "QMenu{background:white;border:1px solid #DFEAEC;padding:6px;}"
        "QMenu::item{padding:8px 24px;border-radius:4px;}"
        "QMenu::item:selected{background:#EAF4F6;color:#176F82;}"
        "QMenu::item:disabled{color:#64777D;}"
        "QMenu::separator{height:1px;margin:5px 8px;background:#DFEAEC;}"
        "QTableWidget{background:white;border:1px solid #DFEAEC;gridline-color:#E7F0F2;}"
        "QTableWidget::item{padding:6px;}"
        "QTableWidget::item:hover{background:#F4FAFB;}"
        "QTableWidget::item:selected{background:#DDEEF2;color:#176F82;}"
        "QHeaderView::section{background:#F1F6F7;color:#34484D;padding:8px;"
        "border:0;border-bottom:1px solid #DFEAEC;font-weight:600;}"
        "QLabel#pageTitle,QLabel#bookTitle{font-size:24px;font-weight:700;color:#176F82;}"
        "QGroupBox{background:#FFFFFF;font-weight:600;border:1px solid #DFEAEC;"
        "border-radius:12px;margin-top:12px;padding-top:10px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 4px;color:#176F82;}"
        "QLabel#pageSubtitle{color:#64777D;font-size:12px;}"
        "QLabel#emptyHint{color:#9AA9AC;padding:12px;}"
        "QListWidget#sideNav::item:disabled{color:#64777D;}"
    ));
    loadData();
    buildLoginPage();
}

void MainWindow::loadData()
{
    if (!database.open()) {
        statusBar()->showMessage("数据库连接失败：" + database.lastError(), 30000);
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
    if (!database.save(books, readers, loans, reservations, kinds)
        || !database.saveUserAccounts(readers, workers)) {
        statusBar()->showMessage("数据保存失败：" + database.lastError(), 10000);
    }
}

void MainWindow::buildLoginPage() {
    pages = new QStackedWidget(this);
    setCentralWidget(pages);
    auto *p = new QWidget;
    auto *root = new QHBoxLayout(p);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 左侧品牌区：系统名称、介绍与功能区信息。
    auto *hero = new QFrame;
    hero->setObjectName(QStringLiteral("loginHero"));
    auto *heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(56, 56, 56, 44);
    heroLayout->setSpacing(12);

    auto *eyebrow = new QLabel(QStringLiteral("SMART LIBRARY"));
    eyebrow->setObjectName(QStringLiteral("loginHeroEyebrow"));
    auto *heroTitle = new QLabel(QStringLiteral("智慧图书馆"));
    heroTitle->setObjectName(QStringLiteral("loginHeroTitle"));
    auto *heroSubtitle = new QLabel(QStringLiteral("现代图书馆管理系统"));
    heroSubtitle->setObjectName(QStringLiteral("loginHeroSubtitle"));
    auto *heroBody = new QLabel(
        QStringLiteral("馆藏、借阅、读者与数据，\n在一个清晰的工作台里完成。"));
    heroBody->setObjectName(QStringLiteral("loginHeroBody"));
    heroBody->setWordWrap(true);
    auto *heroFooter = new QLabel(
        QStringLiteral("图书管理 · 借阅服务 · 读者与馆员协同 · 数据洞察"));
    heroFooter->setObjectName(QStringLiteral("loginHeroFooter"));
    heroFooter->setWordWrap(true);

    heroLayout->addStretch();
    heroLayout->addWidget(eyebrow);
    heroLayout->addWidget(heroTitle);
    heroLayout->addWidget(heroSubtitle);
    heroLayout->addSpacing(16);
    heroLayout->addWidget(heroBody);
    heroLayout->addStretch();
    heroLayout->addWidget(heroFooter);

    // 右侧登录区：保持登录流程不变，只调整视觉层级。
    auto *loginSide = new QWidget;
    loginSide->setObjectName(QStringLiteral("loginSide"));
    auto *sideLayout = new QVBoxLayout(loginSide);
    sideLayout->setContentsMargins(40, 36, 40, 28);
    sideLayout->setSpacing(18);
    sideLayout->addStretch();

    auto *box = new QFrame;
    box->setObjectName(QStringLiteral("loginPanel"));
    box->setMaximumWidth(420);
    box->setMinimumWidth(340);
    auto *panel = new QVBoxLayout(box);
    panel->setContentsMargins(32, 30, 32, 30);
    panel->setSpacing(16);

    auto *title = new QLabel(QStringLiteral("登录系统"));
    title->setObjectName(QStringLiteral("loginTitle"));
    auto *subtitle = new QLabel(QStringLiteral("使用读者或馆员账号继续"));
    subtitle->setObjectName(QStringLiteral("loginSubtitle"));
    panel->addWidget(title);
    panel->addWidget(subtitle);

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft);
    form->setSpacing(12);
    username = new QLineEdit;
    password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    username->setPlaceholderText("请输入数据库中的账号");
    password->setPlaceholderText("请输入密码");
    form->addRow("用户名", username);
    form->addRow("密码", password);
    panel->addLayout(form);

    auto *loginButton = MainWindowUi::createButton("登录");
    loginButton->setObjectName(QStringLiteral("primaryButton"));
    loginButton->setMinimumHeight(38);
    panel->addWidget(loginButton);

    auto *hint = new QLabel(QStringLiteral("请使用数据库中已启用的账号登录。"));
    hint->setObjectName(QStringLiteral("loginFooter"));
    panel->addWidget(hint);

    sideLayout->addWidget(box, 0, Qt::AlignHCenter);
    sideLayout->addStretch();
    auto *copyright = new QLabel(QStringLiteral("© 2026 智慧图书馆管理系统"));
    copyright->setObjectName(QStringLiteral("loginFooter"));
    copyright->setAlignment(Qt::AlignCenter);
    sideLayout->addWidget(copyright);

    root->addWidget(hero, 55);
    root->addWidget(loginSide, 45);
    pages->addWidget(p);
    connect(loginButton, &QPushButton::clicked, this, &MainWindow::login);
    connect(password, &QLineEdit::returnPressed, this, &MainWindow::login);
}

void MainWindow::buildMainPage() {
    // 主界面只创建一次，重复登录时复用已有页面和数据表。
    if (pages->count() > 1) return;

    auto *p = new QWidget;
    p->setObjectName(QStringLiteral("mainShell"));
    auto *v = new QVBoxLayout(p);
    v->setContentsMargins(18, 14, 18, 18);
    v->setSpacing(14);
    auto *topBar = new QFrame;
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setFixedHeight(64);
    auto *top = new QHBoxLayout(topBar);
    top->setContentsMargins(14, 0, 10, 0);
    top->setSpacing(10);

    auto *sidebarToggle = new QToolButton;
    sidebarToggle->setObjectName(QStringLiteral("navToggle"));
    sidebarToggle->setText(QStringLiteral("≡"));
    sidebarToggle->setToolTip(QStringLiteral("折叠侧边栏"));
    sidebarToggle->setCursor(Qt::PointingHandCursor);

    auto *brandWrap = new QVBoxLayout;
    brandWrap->setContentsMargins(0, 0, 0, 0);
    brandWrap->setSpacing(0);
    auto *brand = new QLabel(QStringLiteral("智慧图书馆"));
    brand->setObjectName(QStringLiteral("topBrand"));
    auto *brandCaption = new QLabel(QStringLiteral("Smart Library"));
    brandCaption->setObjectName(QStringLiteral("topBrandCaption"));
    brandWrap->addWidget(brand);
    brandWrap->addWidget(brandCaption);

    auto *globalSearch = new QLineEdit;
    globalSearch->setObjectName(QStringLiteral("globalSearch"));
    globalSearch->setClearButtonEnabled(true);
    globalSearch->setPlaceholderText(QStringLiteral("搜索图书、作者或 ISBN..."));
    globalSearch->setMinimumWidth(200);
    globalSearch->setMaximumWidth(340);
    globalSearch->setToolTip(QStringLiteral("按回车在图书目录中搜索"));

    notificationButton = new QToolButton;
    notificationButton->setObjectName(QStringLiteral("notificationButton"));
    notificationButton->setText(QStringLiteral("通知"));
    notificationButton->setToolTip(QStringLiteral("查看通知与公告"));
    notificationButton->setCursor(Qt::PointingHandCursor);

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

    top->addWidget(sidebarToggle);
    top->addLayout(brandWrap);
    top->addStretch(1);
    top->addWidget(globalSearch);
    top->addWidget(notificationButton);
    top->addWidget(profileButton);
    v->addWidget(topBar);
    connect(notificationButton, &QToolButton::clicked, this,
            [this] { navigateToPage(9); });

    auto *body = new QHBoxLayout;
    body->setSpacing(14);
    navigation = new QListWidget;
    navigation->setObjectName(QStringLiteral("sideNav"));
    navigation->setFixedWidth(220);
    navigation->setSpacing(4);
    navigation->setIconSize(QSize(18, 18));
    mainContent = new QStackedWidget;
    mainContent->setObjectName(QStringLiteral("pageContent"));

    auto addGroup = [this](const QString &text) {
        auto *item = new QListWidgetItem(text);
        item->setFlags(Qt::NoItemFlags);
        item->setData(Qt::UserRole, -1);
        QFont groupFont = item->font();
        groupFont.setBold(true);
        item->setFont(groupFont);
        item->setForeground(QColor(QStringLiteral("#64777D")));
        item->setSizeHint(QSize(0, 26));
        navigation->addItem(item);
    };
    auto addPage = [this](const QString &title, QWidget *page) {
        auto *item = new QListWidgetItem(title);
        const int pageIndex = mainPages.size();
        item->setData(Qt::UserRole, pageIndex);
        item->setData(Qt::UserRole + 1, title);
        item->setToolTip(title);
        static const QStyle::StandardPixmap icons[] = {
            QStyle::SP_ComputerIcon, QStyle::SP_DirIcon,
            QStyle::SP_FileDialogDetailedView, QStyle::SP_DirHomeIcon,
            QStyle::SP_ArrowForward, QStyle::SP_FileDialogInfoView,
            QStyle::SP_FileDialogInfoView, QStyle::SP_FileDialogContentsView,
            QStyle::SP_FileDialogContentsView, QStyle::SP_MessageBoxInformation,
            QStyle::SP_FileDialogDetailedView
        };
        if (pageIndex >= 0 && pageIndex < int(sizeof(icons) / sizeof(icons[0]))) {
            item->setIcon(style()->standardIcon(icons[pageIndex]));
        }
        navigation->addItem(item);
        mainPages.append(page);
        mainContent->addWidget(page);
    };
    addGroup(QStringLiteral("工作台"));
    addPage(QStringLiteral("首页"), dashboardPage());
    addGroup(QStringLiteral("馆藏"));
    catalogPage = new Library::Team1::BooksPage(books);
    addPage(QStringLiteral("图书目录"), catalogPage);
    bookManagementPage = new Library::Team1::BookPage(bookService, kindService);
    addPage(QStringLiteral("图书管理"), bookManagementPage);
    kindPage = new Library::Team1::KindPage(kindService);
    addPage(QStringLiteral("分类管理"), kindPage);
    addGroup(QStringLiteral("借阅"));
    borrowPage = new Library::Team2::BorrowPage(borrowService);
    addPage(QStringLiteral("借阅管理"), borrowPage);
    addGroup(QStringLiteral("用户"));
    addPage(QStringLiteral("读者管理"), readersPage());
    addPage(QStringLiteral("馆员管理"), workersPage());
    addGroup(QStringLiteral("统计与系统"));
    addPage(QStringLiteral("统计看板"), new Library::Team4::StatisticsPage(&statisticsService));
    addPage(QStringLiteral("系统设置"), new Library::Team4::SettingsPage(&informationService));
    addPage(QStringLiteral("公告管理"), new Library::Team4::NoticesPage(&noticeService));
    addPage(QStringLiteral("操作日志"), new Library::Team4::AuditPage(&auditLogService));

    detailPage = new Library::Team1::BookDetailPage(books);
    mainContent->addWidget(detailPage);

    body->addWidget(navigation);
    body->addWidget(mainContent, 1);
    v->addLayout(body, 1);

    auto applySidebarState = [this, sidebarToggle](bool collapsed) {
        sidebarCollapsed = collapsed;
        navigation->setFixedWidth(collapsed ? 76 : 220);
        for (int row = 0; row < navigation->count(); ++row) {
            auto *item = navigation->item(row);
            if (item->data(Qt::UserRole).toInt() < 0) {
                item->setHidden(true);
                continue;
            }
            const QString title = item->data(Qt::UserRole + 1).toString();
            item->setText(collapsed ? QString() : title);
            item->setToolTip(title);
        }
        if (!collapsed) {
            updateGroupVisibility();
        }
        sidebarToggle->setText(collapsed ? QStringLiteral("»") : QStringLiteral("≡"));
        sidebarToggle->setToolTip(collapsed ? QStringLiteral("展开侧边栏")
                                             : QStringLiteral("折叠侧边栏"));
    };
    connect(sidebarToggle, &QToolButton::clicked, this,
            [this, sidebarToggle, applySidebarState] {
        applySidebarState(!sidebarCollapsed);
    });
    connect(globalSearch, &QLineEdit::returnPressed, this,
            [this, globalSearch] {
        catalogPage->setSearchQuery(globalSearch->text().trimmed());
        navigateToPage(1);
    });

    // 切到统计/公告/日志页时自动刷新，保证看到最新数据。
    connect(mainContent, &QStackedWidget::currentChanged, this, [this](int) {
        QWidget *current = mainContent->currentWidget();
        if (current == mainPages.value(0)) {
            refreshDashboard();
        }
        if (current == borrowPage) {
            borrowPage->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::StatisticsPage *>(current)) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::NoticesPage *>(current)) {
            page->refresh();
        }
        if (auto *page = qobject_cast<Library::Team4::AuditPage *>(current)) {
            page->refresh();
        }
    });
    connect(navigation, &QListWidget::currentRowChanged, this, &MainWindow::showPage);
    connect(catalogPage, &Library::Team1::BooksPage::bookSelected, this, [this](int bookId) {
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
        return std::any_of(loans.cbegin(), loans.cend(), [bookId](const Loan &loan) {
            return loan.bookId == bookId;
        });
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
        navigateToPage(1);
        mainContent->setCurrentWidget(catalogPage);
    });
    connect(detailPage, &Library::Team1::BookDetailPage::borrowRequested, this,
            [this](int bookId) {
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

    pages->addWidget(p);
    connect(changePassword, &QAction::triggered, this, &MainWindow::changeOwnPassword);
    connect(logout, &QAction::triggered, this, &MainWindow::logout);
    navigateToPage(0);
}

void MainWindow::showPage(int row)
{
    if (row < 0 || row >= navigation->count()) {
        return;
    }
    const auto *item = navigation->item(row);
    if (!item) {
        return;
    }
    const int pageIndex = item->data(Qt::UserRole).toInt();
    if (pageIndex >= 0 && pageIndex < mainPages.size()) {
        mainContent->setCurrentWidget(mainPages.at(pageIndex));
    }
}

void MainWindow::navigateToPage(int pageIndex)
{
    if (pageIndex < 0 || pageIndex >= mainPages.size()) {
        return;
    }
    for (int row = 0; row < navigation->count(); ++row) {
        if (navigation->item(row)->data(Qt::UserRole).toInt() == pageIndex) {
            navigation->setCurrentRow(row);
            return;
        }
    }
}

void MainWindow::setPageVisible(int pageIndex, bool visible)
{
    for (int row = 0; row < navigation->count(); ++row) {
        auto *item = navigation->item(row);
        if (item->data(Qt::UserRole).toInt() == pageIndex) {
            item->setHidden(!visible);
            return;
        }
    }
}

void MainWindow::updateGroupVisibility()
{
    int headerRow = -1;
    int visibleInGroup = 0;
    auto flush = [&]() {
        if (headerRow >= 0) {
            navigation->item(headerRow)->setHidden(sidebarCollapsed || visibleInGroup == 0);
        }
    };
    for (int row = 0; row < navigation->count(); ++row) {
        auto *item = navigation->item(row);
        if (item->data(Qt::UserRole).toInt() < 0) {
            flush();
            headerRow = row;
            visibleInGroup = 0;
        } else if (!item->isHidden()) {
            ++visibleInGroup;
        }
    }
    flush();
}

QWidget *MainWindow::dashboardPage()
{
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("dashboardContent"));
    page->setStyleSheet(QStringLiteral("QWidget#dashboardContent{background:#FFFFFF;}"));
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(18);

    const auto session = appContext.session();
    const QString displayName = session.displayName.isEmpty()
                                    ? session.username
                                    : session.displayName;
    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("欢迎回来，%1").arg(displayName));
    title->setObjectName(QStringLiteral("pageTitle"));
    auto *dateLabel = new QLabel(QDate::currentDate().toString(
        QStringLiteral("yyyy年M月d日")));
    dateLabel->setStyleSheet(QStringLiteral("color:#64777D;font-size:12px;"));
    header->addWidget(title);
    header->addStretch();
    header->addWidget(dateLabel);
    root->addLayout(header);

    auto *subtitle = new QLabel(
        session.role == Library::WorkerRole::Reader
            ? QStringLiteral("查看个人借阅进度，或继续发现感兴趣的图书。")
            : QStringLiteral("常用任务和馆藏概况一目了然。"));
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    root->addWidget(subtitle);

    auto *quickActions = new QHBoxLayout;
    auto addQuickAction = [this, quickActions](const QString &text, int row, bool primary) {
        auto *button = new QPushButton(text);
        if (primary) {
            button->setObjectName(QStringLiteral("primaryButton"));
        }
        quickActions->addWidget(button);
        connect(button, &QPushButton::clicked, this,
                [this, row] { navigateToPage(row); });
    };
    if (session.role == Library::WorkerRole::Reader) {
        addQuickAction(QStringLiteral("查找图书"), 1, true);
        addQuickAction(QStringLiteral("查看我的借阅"), 4, false);
    } else if (session.role == Library::WorkerRole::Statistician) {
        addQuickAction(QStringLiteral("图书目录"), 1, true);
        addQuickAction(QStringLiteral("统计看板"), 7, false);
    } else {
        addQuickAction(QStringLiteral("图书目录"), 1, true);
        addQuickAction(QStringLiteral("图书管理"), 2, false);
        addQuickAction(QStringLiteral("借阅管理"), 4, false);
        addQuickAction(QStringLiteral("读者管理"), 5, false);
    }
    quickActions->addStretch();
    root->addLayout(quickActions);

    auto *metrics = new QGridLayout;
    const bool readerSession = session.role == Library::WorkerRole::Reader;
    const QStringList captions = readerSession
        ? QStringList{QStringLiteral("当前借阅"), QStringLiteral("即将到期"),
                      QStringLiteral("逾期未还"), QStringLiteral("当前可借")}
        : QStringList{QStringLiteral("馆藏册数"), QStringLiteral("当前可借"),
                      QStringLiteral("今日借阅"), QStringLiteral("读者数量")};
    const QList<int> cardTargets = readerSession ? QList<int>{4, 4, 4, 1}
                                                : QList<int>{1, 1, 4, 5};
    for (int column = 0; column < captions.size(); ++column) {
        auto *card = new QFrame;
        card->setMinimumHeight(116);
        card->setStyleSheet(QStringLiteral(
            "QFrame{background:#FFFFFF;border:1px solid #DFEAEC;border-radius:12px;}"));
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 14, 18, 14);
        layout->setSpacing(6);
        auto *caption = new QLabel(captions.at(column));
        caption->setStyleSheet(QStringLiteral("color:#64777D;font-size:13px;"));
        dashboardCaptions[column] = caption;
        dashboardValues[column] = new QLabel(QStringLiteral("0"));
        dashboardValues[column]->setStyleSheet(
            QStringLiteral("font-size:28px;font-weight:700;color:#176F82;"));
        layout->addWidget(caption);
        layout->addWidget(dashboardValues[column]);
        auto *openCard = new QPushButton(QStringLiteral("查看"));
        openCard->setCursor(Qt::PointingHandCursor);
        const int targetPage = column < cardTargets.size() ? cardTargets.at(column) : 0;
        connect(openCard, &QPushButton::clicked, this,
                [this, targetPage] { navigateToPage(targetPage); });
        layout->addWidget(openCard, 0, Qt::AlignLeft);
        metrics->addWidget(card, 0, column);
    }
    root->addLayout(metrics);

    auto *insights = new QHBoxLayout;
    insights->setSpacing(14);
    auto *trendBox = new QGroupBox(QStringLiteral("近期借阅趋势（近 7 天）"));
    auto *trendLayout = new QVBoxLayout(trendBox);
    trendLayout->setContentsMargins(12, 18, 12, 12);
    dashboardTrend = new Library::Team4::TrendChart;
    dashboardTrend->setMinimumHeight(180);
    trendLayout->addWidget(dashboardTrend);

    auto *categoryBox = new QGroupBox(QStringLiteral("图书分类分布"));
    auto *categoryLayout = new QVBoxLayout(categoryBox);
    dashboardCategories = new QListWidget;
    categoryLayout->addWidget(dashboardCategories);
    dashboardCategoryEmpty = new QLabel(QStringLiteral("暂无分类数据"));
    dashboardCategoryEmpty->setObjectName(QStringLiteral("emptyHint"));
    dashboardCategoryEmpty->hide();
    categoryLayout->addWidget(dashboardCategoryEmpty);
    insights->addWidget(trendBox, 2);
    insights->addWidget(categoryBox, 1);
    root->addLayout(insights, 1);

    auto *recentBox = new QGroupBox(QStringLiteral("最新入库"));
    auto *recentLayout = new QVBoxLayout(recentBox);
    dashboardLatest = new QListWidget;
    recentLayout->addWidget(dashboardLatest);
    dashboardLatestEmpty = new QLabel(QStringLiteral("暂无新书"));
    dashboardLatestEmpty->setObjectName(QStringLiteral("emptyHint"));
    dashboardLatestEmpty->hide();
    recentLayout->addWidget(dashboardLatestEmpty);
    root->addWidget(recentBox, 1);

    connect(dashboardCategories, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
        catalogPage->setCategoryFilter(item->data(Qt::UserRole).toString());
        navigateToPage(1);
    });
    connect(dashboardLatest, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
        const int bookId = item->data(Qt::UserRole).toInt();
        if (detailPage->showBook(bookId)) {
            mainContent->setCurrentWidget(detailPage);
        }
    });
    scroll->setWidget(page);
    refreshDashboard();
    return scroll;
}

void MainWindow::refreshDashboard()
{
    if (!dashboardValues[0]) {
        return;
    }
    int totalCopies = 0;
    int availableCopies = 0;
    for (const auto &book : books) {
        if (book.archived) {
            continue;
        }
        totalCopies += book.total;
        availableCopies += book.available;
    }
    int todaysLoans = 0;
    for (const auto &loan : loans) {
        if (loan.borrowDate == QDate::currentDate()) {
            ++todaysLoans;
        }
    }
    const auto session = appContext.session();
    if (session.role == Library::WorkerRole::Reader) {
        int activeLoans = 0;
        int dueSoon = 0;
        int overdue = 0;
        const QDate today = QDate::currentDate();
        for (const auto &loan : loans) {
            if (loan.readerId != session.userId || loan.returned) {
                continue;
            }
            ++activeLoans;
            if (loan.dueDate < today) {
                ++overdue;
            } else if (loan.dueDate <= today.addDays(7)) {
                ++dueSoon;
            }
        }
        dashboardValues[0]->setText(QString::number(activeLoans));
        dashboardValues[1]->setText(QString::number(dueSoon));
        dashboardValues[2]->setText(QString::number(overdue));
        dashboardValues[3]->setText(QString::number(availableCopies));
        dashboardCaptions[1]->setToolTip(QStringLiteral("应还日期在未来 7 天内的在借记录"));
    } else {
        dashboardValues[0]->setText(QString::number(totalCopies));
        dashboardValues[1]->setText(QString::number(availableCopies));
        dashboardValues[2]->setText(QString::number(todaysLoans));
        dashboardValues[3]->setText(QString::number(readers.size()));
    }

    QMap<QString, int> categoryCounts;
    for (const auto &book : books) {
        if (!book.archived && !book.category.trimmed().isEmpty()) {
            ++categoryCounts[book.category.trimmed()];
        }
    }
    QList<QPair<QString, int>> categories;
    for (auto it = categoryCounts.cbegin(); it != categoryCounts.cend(); ++it) {
        categories.append(qMakePair(it.key(), it.value()));
    }
    std::sort(categories.begin(), categories.end(), [](const auto &left, const auto &right) {
        return left.second > right.second;
    });
    dashboardCategories->clear();
    for (int i = 0; i < qMin(8, categories.size()); ++i) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  ·  %2 本").arg(categories.at(i).first)
                .arg(categories.at(i).second),
            dashboardCategories);
        item->setData(Qt::UserRole, categories.at(i).first);
    }

    QList<Book> latest = books;
    latest.erase(std::remove_if(latest.begin(), latest.end(), [](const Book &book) {
                     return book.archived;
                 }),
                 latest.end());
    std::sort(latest.begin(), latest.end(), [](const Book &left, const Book &right) {
        return left.id > right.id;
    });
    dashboardLatest->clear();
    for (int i = 0; i < qMin(8, latest.size()); ++i) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  ·  %2").arg(latest.at(i).title, latest.at(i).author),
            dashboardLatest);
        item->setData(Qt::UserRole, latest.at(i).id);
    }
    if (dashboardCategoryEmpty) {
        dashboardCategoryEmpty->setVisible(categories.isEmpty());
    }
    if (dashboardLatestEmpty) {
        dashboardLatestEmpty->setVisible(latest.isEmpty());
    }
    if (dashboardTrend) {
        QList<QPair<QDate, int>> trend;
        const QDate today = QDate::currentDate();
        for (int offset = 6; offset >= 0; --offset) {
            const QDate day = today.addDays(-offset);
            int count = 0;
            for (const auto &loan : loans) {
                if (loan.borrowDate == day) {
                    ++count;
                }
            }
            trend.append(qMakePair(day, count));
        }
        dashboardTrend->setData(trend);
    }
}






























void MainWindow::audit(const QString &action, const QString &detail)
{
    auditLogService.record(appContext.session().displayName, action, detail);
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
