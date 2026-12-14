#include "mainwindow.h"
#include "mainwindow_ui.h"
#include <QAction>
#include <QFormLayout>
#include <QGridLayout>
#include <QDate>
#include <QFrame>
#include <QGroupBox>
#include <QHash>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMap>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <algorithm>
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/settingspage.h"
#include "include/team4_statistics/statisticspage.h"

namespace {

QIcon recommendationCover(const Book &book, const QSize &size)
{
    QPixmap cover;
    if (!book.coverPath.isEmpty()) {
        cover.load(book.coverPath);
    }
    if (cover.isNull()) {
        cover = QPixmap(size);
        cover.fill(QColor(QStringLiteral("#E6F3F6")));
        QPainter painter(&cover);
        painter.setPen(QColor(QStringLiteral("#3A91A5")));
        painter.drawText(cover.rect().adjusted(8, 8, -8, -8), Qt::AlignCenter,
                         QStringLiteral("馆藏图书"));
    }
    return QIcon(cover.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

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
    auto *root = new QVBoxLayout(p);
    root->setContentsMargins(24, 36, 24, 36);
    root->addStretch();
    auto *center = new QHBoxLayout;
    center->addStretch();
    auto *box = new QFrame;
    box->setObjectName(QStringLiteral("loginPanel"));
    box->setMaximumWidth(460);
    auto *panel = new QVBoxLayout(box);
    panel->setContentsMargins(32, 30, 32, 30);
    panel->setSpacing(16);
    auto *title = new QLabel(QStringLiteral("欢迎使用图书馆"));
    title->setObjectName(QStringLiteral("pageTitle"));
    title->setAlignment(Qt::AlignCenter);
    auto *subtitle = new QLabel(QStringLiteral("图书管理与借阅服务"));
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet(QStringLiteral("color:#6B7778;"));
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

    auto *loginButton = MainWindowUi::createButton("登录");
    loginButton->setObjectName(QStringLiteral("primaryButton"));
    panel->addLayout(form);
    panel->addWidget(loginButton);
    center->addWidget(box);
    center->addStretch();
    root->addLayout(center);
    root->addStretch();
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
    addPage(QStringLiteral("首页"), dashboardPage());
    borrowPage = new Library::Team2::BorrowPage(borrowService);
    addPage(QStringLiteral("我的图书馆"), borrowPage);
    catalogPage = new Library::Team1::BooksPage(books);
    addPage(QStringLiteral("图书目录"), catalogPage);
    bookManagementPage = new Library::Team1::BookPage(bookService, kindService);
    addPage(QStringLiteral("图书管理"), bookManagementPage);
    kindPage = new Library::Team1::KindPage(kindService);
    addPage(QStringLiteral("分类管理"), kindPage);
    addPage(QStringLiteral("借阅管理"), new QWidget);
    addPage(QStringLiteral("读者管理"), readersPage());
    addPage(QStringLiteral("馆员管理"), workersPage());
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

QWidget *MainWindow::dashboardPage()
{
    auto *page = new QScrollArea;
    page->setWidgetResizable(true);
    page->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("dashboardContent"));
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(28, 24, 28, 28);
    root->setSpacing(14);

    const auto session = appContext.session();
    auto *title = new QLabel(QStringLiteral("发现好书"));
    title->setObjectName(QStringLiteral("pageTitle"));
    const QString displayName = session.displayName.isEmpty()
                                    ? session.username
                                    : session.displayName;
    title->setText(session.role == Library::WorkerRole::Reader
                       ? QStringLiteral("欢迎回来，%1").arg(displayName)
                       : QStringLiteral("今日工作台"));
    root->addWidget(title);

    auto *subtitle = new QLabel(QStringLiteral("搜索馆藏、浏览推荐，找到下一本想读的书。"));
    subtitle->setStyleSheet(QStringLiteral("color:#6B7778;"));
    root->addWidget(subtitle);

    auto *searchPanel = new QFrame;
    searchPanel->setObjectName(QStringLiteral("discoverySearch"));
    searchPanel->setStyleSheet(QStringLiteral(
        "QFrame#discoverySearch{background:white;border:1px solid #DDE6E9;"
        "border-radius:12px;}"));
    auto *searchLayout = new QVBoxLayout(searchPanel);
    searchLayout->setContentsMargins(14, 14, 14, 12);
    searchLayout->setSpacing(8);
    dashboardSearch = new QLineEdit;
    dashboardSearch->setObjectName(QStringLiteral("discoverySearchEdit"));
    dashboardSearch->setMinimumHeight(44);
    dashboardSearch->setClearButtonEnabled(true);
    dashboardSearch->setPlaceholderText(
        QStringLiteral("按书名、作者、ISBN 或出版社搜索馆藏…"));
    auto *searchRow = new QHBoxLayout;
    searchRow->addWidget(dashboardSearch, 1);
    auto *searchButton = new QPushButton(QStringLiteral("搜索"));
    searchButton->setObjectName(QStringLiteral("primaryButton"));
    searchRow->addWidget(searchButton);
    searchLayout->addLayout(searchRow);
    auto *searchActions = new QHBoxLayout;
    auto *advancedSearch = new QPushButton(QStringLiteral("分类与库存筛选 →"));
    advancedSearch->setObjectName(QStringLiteral("advancedSearchButton"));
    advancedSearch->setFlat(true);
    searchActions->addWidget(advancedSearch);
    searchActions->addStretch();
    searchLayout->addLayout(searchActions);
    root->addWidget(searchPanel);

    const auto openSearch = [this] {
        catalogPage->setSearchQuery(dashboardSearch->text().trimmed());
        navigation->setCurrentRow(2);
    };
    connect(searchButton, &QPushButton::clicked, this, openSearch);
    connect(dashboardSearch, &QLineEdit::returnPressed, this, openSearch);
    connect(advancedSearch, &QPushButton::clicked, this, [this] {
        catalogPage->setSearchQuery(dashboardSearch->text().trimmed());
        navigation->setCurrentRow(2);
    });

    auto *quickActions = new QHBoxLayout;
    auto addQuickAction = [this, quickActions, session](const QString &text, int row, bool primary) {
        auto *button = new QPushButton(text);
        if (primary) {
            button->setObjectName(QStringLiteral("primaryButton"));
        }
        quickActions->addWidget(button);
        connect(button, &QPushButton::clicked, this,
                [this, row] { navigation->setCurrentRow(row); });
    };
    if (session.role == Library::WorkerRole::Reader) {
        addQuickAction(QStringLiteral("查找图书"), 2, true);
        addQuickAction(QStringLiteral("查看我的图书馆"), 1, false);
    } else if (session.role == Library::WorkerRole::Statistician) {
        addQuickAction(QStringLiteral("图书目录"), 2, true);
        addQuickAction(QStringLiteral("统计看板"), 8, false);
    } else {
        addQuickAction(QStringLiteral("图书目录"), 2, true);
        addQuickAction(QStringLiteral("图书管理"), 3, false);
        addQuickAction(QStringLiteral("借阅管理"), 5, false);
        addQuickAction(QStringLiteral("读者管理"), 6, false);
    }
    quickActions->addStretch();
    root->addLayout(quickActions);

    if (session.role != Library::WorkerRole::Reader) {
        auto *metrics = new QGridLayout;
        const QStringList captions = {
            QStringLiteral("馆藏册数"), QStringLiteral("当前可借"),
            QStringLiteral("今日借阅"), QStringLiteral("读者数量")
        };
        for (int column = 0; column < captions.size(); ++column) {
            auto *card = new QFrame;
            card->setStyleSheet(QStringLiteral(
                "QFrame{background:white;border:1px solid #DDE6E9;border-radius:10px;}"));
            auto *layout = new QVBoxLayout(card);
            layout->setContentsMargins(12, 10, 12, 10);
            dashboardCaptions[column] = new QLabel(captions.at(column));
            dashboardValues[column] = new QLabel(QStringLiteral("0"));
            dashboardValues[column]->setStyleSheet(
                QStringLiteral("font-size:22px;font-weight:700;color:#176F82;"));
            layout->addWidget(dashboardCaptions[column]);
            layout->addWidget(dashboardValues[column]);
            metrics->addWidget(card, 0, column);
        }
        root->addLayout(metrics);
    }

    auto *categoryHeading = new QLabel(QStringLiteral("热门分类"));
    categoryHeading->setStyleSheet(QStringLiteral("font-size:17px;font-weight:600;color:#263B42;"));
    root->addWidget(categoryHeading);
    dashboardCategories = new QListWidget;
    dashboardCategories->setObjectName(QStringLiteral("popularCategories"));
    dashboardCategories->setViewMode(QListView::ListMode);
    dashboardCategories->setFlow(QListView::LeftToRight);
    dashboardCategories->setWrapping(true);
    dashboardCategories->setSpacing(8);
    dashboardCategories->setMaximumHeight(100);
    root->addWidget(dashboardCategories);

    auto *recommendationHeader = new QHBoxLayout;
    auto *recommendationTitle = new QLabel(QStringLiteral("为你推荐"));
    recommendationTitle->setStyleSheet(
        QStringLiteral("font-size:17px;font-weight:600;color:#263B42;"));
    auto *allBooks = new QPushButton(QStringLiteral("查看全部图书 →"));
    allBooks->setFlat(true);
    recommendationHeader->addWidget(recommendationTitle);
    recommendationHeader->addStretch();
    recommendationHeader->addWidget(allBooks);
    root->addLayout(recommendationHeader);
    connect(allBooks, &QPushButton::clicked, this, [this] {
        catalogPage->setSearchQuery(QString());
        navigation->setCurrentRow(2);
    });

    dashboardLatest = new QListWidget;
    dashboardLatest->setObjectName(QStringLiteral("recommendationGrid"));
    dashboardLatest->setViewMode(QListView::IconMode);
    dashboardLatest->setResizeMode(QListView::Adjust);
    dashboardLatest->setMovement(QListView::Static);
    dashboardLatest->setFlow(QListView::LeftToRight);
    dashboardLatest->setWrapping(true);
    dashboardLatest->setSpacing(10);
    dashboardLatest->setWordWrap(true);
    dashboardLatest->setUniformItemSizes(true);
    dashboardLatest->setIconSize(QSize(118, 156));
    dashboardLatest->setGridSize(QSize(172, 250));
    dashboardLatest->setMinimumHeight(520);
    root->addWidget(dashboardLatest);

    connect(dashboardCategories, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
        catalogPage->setCategoryFilter(item->data(Qt::UserRole).toString());
        navigation->setCurrentRow(2);
    });
    connect(dashboardLatest, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
        const int bookId = item->data(Qt::UserRole).toInt();
        detailPage->setReturnCategory(item->data(Qt::UserRole + 1).toString());
        if (detailPage->showBook(bookId)) {
            mainContent->setCurrentWidget(detailPage);
        }
    });
    refreshDashboard();
    page->setWidget(content);
    return page;
}

void MainWindow::refreshDashboard()
{
    if (!dashboardCategories || !dashboardLatest) {
        return;
    }
    const auto session = appContext.session();
    if (session.role != Library::WorkerRole::Reader && dashboardValues[0]) {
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
        item->setToolTip(QStringLiteral("浏览“%1”分类").arg(categories.at(i).first));
    }

    QList<Book> latest = books;
    latest.erase(std::remove_if(latest.begin(), latest.end(), [](const Book &book) {
                     return book.archived;
                 }),
                 latest.end());
    QHash<int, int> popularity;
    for (const auto &loan : loans) {
        ++popularity[loan.bookId];
    }
    std::sort(latest.begin(), latest.end(), [&popularity](const Book &left, const Book &right) {
        const int leftScore = popularity.value(left.id);
        const int rightScore = popularity.value(right.id);
        if (leftScore != rightScore) {
            return leftScore > rightScore;
        }
        return left.id > right.id;
    });
    dashboardLatest->clear();
    for (int i = 0; i < qMin(8, latest.size()); ++i) {
        const auto &book = latest.at(i);
        const QString status = book.available > 0
                                   ? QStringLiteral("可借 %1 册").arg(book.available)
                                   : QStringLiteral("当前已借出");
        auto *item = new QListWidgetItem(
            recommendationCover(book, QSize(118, 156)),
            QStringLiteral("%1\n%2\n%3")
                .arg(book.title,
                     book.author.isEmpty() ? QStringLiteral("作者未提供") : book.author,
                     status),
            dashboardLatest);
        item->setData(Qt::UserRole, book.id);
        item->setData(Qt::UserRole + 1, book.category);
        item->setToolTip(QStringLiteral("查看《%1》详情").arg(book.title));
    }
    refreshNotifications();
}

void MainWindow::refreshNotifications()
{
    if (!notificationBadge) {
        return;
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
