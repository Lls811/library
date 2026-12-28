#include "presentation/mainwindow/mainwindow.h"

#include "presentation/style/styletokens.h"
#include "presentation/widgets/bookcover.h"
#include "presentation/widgets/statusbadge.h"

#include <QAction>
#include <QApplication>
#include <QDate>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QSizeGrip>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>

namespace {

namespace Tokens = Library::Presentation::Tokens;

// 线性导航图标：24×24 自绘，避免系统图标风格与视觉稿不一致。
QIcon makeNavIcon(int index, const QColor &color)
{
    QPixmap pixmap(24, 24);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    QPainterPath path;

    switch (index) {
    case 0: // 数据总览：四宫格
        for (int r = 0; r < 2; ++r)
            for (int c = 0; c < 2; ++c)
                path.addRoundedRect(QRectF(4 + c * 9, 4 + r * 9, 7, 7), 1.5, 1.5);
        break;
    case 1: // 我的图书馆：打开的书
        path.moveTo(12, 6);
        path.cubicTo(9, 4, 5, 4, 3, 5);
        path.lineTo(3, 18);
        path.cubicTo(6, 17, 10, 17.5, 12, 19);
        path.cubicTo(14, 17.5, 18, 17, 21, 18);
        path.lineTo(21, 5);
        path.cubicTo(19, 4, 15, 4, 12, 6);
        path.moveTo(12, 6); path.lineTo(12, 19);
        break;
    case 2: // 图书目录：书 + 书脊
        path.addRoundedRect(QRectF(5, 3, 14, 18), 2, 2);
        path.moveTo(9, 3); path.lineTo(9, 21);
        path.moveTo(12, 9); path.lineTo(16, 9);
        path.moveTo(12, 13); path.lineTo(16, 13);
        break;
    case 3: // 图书管理：书 + 铅笔
        path.moveTo(4, 5); path.cubicTo(7, 3.5, 10, 4, 12, 5.5);
        path.lineTo(12, 20); path.cubicTo(10, 18.5, 7, 18, 4, 19.5);
        path.closeSubpath();
        path.moveTo(15, 8); path.lineTo(20, 4); path.lineTo(21, 7); path.lineTo(16, 11);
        path.closeSubpath();
        break;
    case 4: // 分类管理：标签
        path.moveTo(4, 12); path.lineTo(12, 4); path.lineTo(20, 12); path.lineTo(12, 20);
        path.closeSubpath();
        painter.drawPath(path);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(8.5, 8.5), 1.3, 1.3);
        painter.setBrush(Qt::NoBrush);
        path = QPainterPath();
        break;
    case 5: // 借阅管理：箭头 + 列表
        path.moveTo(3, 7); path.lineTo(14, 7);
        path.moveTo(10, 3.5); path.lineTo(14, 7); path.lineTo(10, 10.5);
        path.moveTo(3, 13); path.lineTo(14, 13);
        path.moveTo(3, 18); path.lineTo(14, 18);
        path.moveTo(18, 4); path.lineTo(18, 20);
        path.moveTo(15, 17); path.lineTo(18, 20); path.lineTo(21, 17);
        break;
    case 6: // 读者管理：双人
        path.addEllipse(QPointF(9, 8), 3.2, 3.2);
        path.moveTo(3, 19); path.cubicTo(3, 14.5, 6, 13, 9, 13);
        path.cubicTo(12, 13, 15, 14.5, 15, 19);
        path.moveTo(16, 6.5); path.cubicTo(17.5, 5, 19.5, 5.3, 20.5, 6.8);
        path.moveTo(16.5, 13); path.cubicTo(19, 13.2, 21, 15, 21, 18.5);
        break;
    case 7: // 人员管理：盾牌
        path.moveTo(12, 3); path.lineTo(20, 6); path.lineTo(20, 12);
        path.cubicTo(20, 17, 16, 20, 12, 21.5);
        path.cubicTo(8, 20, 4, 17, 4, 12); path.lineTo(4, 6);
        path.closeSubpath();
        path.moveTo(9, 12); path.lineTo(11.2, 14.3); path.lineTo(15.5, 10);
        break;
    case 8: // 统计看板：折线
        path.moveTo(3, 19); path.lineTo(21, 19);
        path.moveTo(4, 15); path.lineTo(8.5, 10.5); path.lineTo(12.5, 13.5);
        path.lineTo(16, 6); path.lineTo(20, 9);
        break;
    case 9: { // 系统设置：齿轮
        path.addEllipse(QPointF(12, 12), 3.4, 3.4);
        for (int i = 0; i < 8; ++i) {
            const double a = i * 3.14159265358979323846 / 4.0;
            path.moveTo(12 + qCos(a) * 6.2, 12 + qSin(a) * 6.2);
            path.lineTo(12 + qCos(a) * 9.2, 12 + qSin(a) * 9.2);
        }
        break;
    }
    case 10: // 公告管理：铃铛
        path.moveTo(5, 17); path.cubicTo(7, 15.5, 7.5, 14, 7.5, 12);
        path.lineTo(7.5, 10); path.cubicTo(7.5, 6.5, 9.5, 4.5, 12, 4.5);
        path.cubicTo(14.5, 4.5, 16.5, 6.5, 16.5, 10);
        path.lineTo(16.5, 12); path.cubicTo(16.5, 14, 17, 15.5, 19, 17);
        path.closeSubpath();
        path.moveTo(10.3, 19.5); path.cubicTo(10.8, 20.5, 13.2, 20.5, 13.7, 19.5);
        break;
    default: // 操作日志：列表
        path.addRoundedRect(QRectF(4, 3, 16, 18), 2, 2);
        path.moveTo(8, 8); path.lineTo(16, 8);
        path.moveTo(8, 12); path.lineTo(16, 12);
        path.moveTo(8, 16); path.lineTo(14, 16);
        break;
    }
    if (!path.isEmpty()) painter.drawPath(path);
    return QIcon(pixmap);
}

QIcon bellIcon()
{
    return makeNavIcon(10, Tokens::Text2);
}

QString roleName(const Library::Session &session)
{
    switch (session.role) {
    case Library::WorkerRole::Reader:       return QStringLiteral("读者");
    case Library::WorkerRole::Librarian:    return QStringLiteral("馆员");
    case Library::WorkerRole::Administrator:
        return session.isSuperAdmin ? QStringLiteral("超级管理员") : QStringLiteral("管理员");
    }
    return QStringLiteral("访客");
}

// 无边框登录窗的手动缩放：边缘命中与光标形状。
constexpr int kResizeMargin = 6;
constexpr int EdgeLeft = 1;
constexpr int EdgeRight = 2;
constexpr int EdgeTop = 4;
constexpr int EdgeBottom = 8;

bool isResizeCursor(Qt::CursorShape shape)
{
    return shape == Qt::SizeHorCursor || shape == Qt::SizeVerCursor
        || shape == Qt::SizeFDiagCursor || shape == Qt::SizeBDiagCursor;
}

Qt::CursorShape resizeCursor(int edges)
{
    const bool horizontal = (edges & EdgeLeft) || (edges & EdgeRight);
    const bool vertical = (edges & EdgeTop) || (edges & EdgeBottom);
    if (horizontal && vertical) {
        return ((edges & EdgeLeft) && (edges & EdgeBottom))
            || ((edges & EdgeRight) && (edges & EdgeTop))
            ? Qt::SizeBDiagCursor : Qt::SizeFDiagCursor;
    }
    return horizontal ? Qt::SizeHorCursor : Qt::SizeVerCursor;
}

QPoint mouseGlobal(QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

// 递归清空抽屉布局：嵌套 QHBoxLayout 里的 QLabel 也是布局项而非 widget 项，
// 只 delete item->widget() 会让旧字段文字残留在 bodyWidget 上，与新内容重叠成重影。
void clearDrawerLayout(QLayout *layout)
{
    if (!layout) return;
    QLayoutItem *item = nullptr;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (QLayout *child = item->layout()) clearDrawerLayout(child);
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        // QLayout 是 QObject，deleteLater 与 QLayoutItem 析构中的即时删除互不冲突。
        if (QLayout *child = item->layout()) child->deleteLater();
        delete item;
    }
}

} // namespace

MainWindow::MainWindow(const Library::Application::ServiceRegistry &serviceRegistry,
                       const Library::OperationResult &startupResult,
                       const DataRevisions &initialRevisions,
                       const QString &revisionError, QWidget *parent)
    : QMainWindow(parent), services(serviceRegistry)
{
    // 无边框 + 自定义 30px 标题栏，尺寸与三段式布局按视觉稿固定。
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);
    resize(Tokens::WindowWidth, Tokens::WindowHeight);
    // 登录界面允许自由缩放；进入主界面后再恢复管理端最小尺寸。
    setMinimumSize(Tokens::LoginMinWindowWidth, Tokens::LoginMinWindowHeight);
    setWindowTitle(QStringLiteral("智慧图书馆管理系统"));
    statusBar()->setSizeGripEnabled(false);
    // 应用级事件过滤器：无边框登录壳的边缘拖拽缩放需要看到子控件上的鼠标事件。
    qApp->installEventFilter(this);
    loadData(startupResult, initialRevisions, revisionError);
    buildLoginPage();
}

void MainWindow::buildTitleBar(QVBoxLayout *root)
{
    titleBar = new QFrame;
    titleBar->setObjectName(QStringLiteral("titleBar"));
    titleBar->setAttribute(Qt::WA_StyledBackground, true);
    titleBar->setFixedHeight(Tokens::TitleBarHeight);
    auto *layout = new QHBoxLayout(titleBar);
    layout->setContentsMargins(14, 0, 6, 0);
    layout->setSpacing(8);

    auto *mark = new QLabel(QStringLiteral("图"), titleBar);
    mark->setObjectName(QStringLiteral("titleBarMark"));
    mark->setAlignment(Qt::AlignCenter);
    layout->addWidget(mark);
    auto *text = new QLabel(QStringLiteral("智慧图书馆管理系统 · 工作台"), titleBar);
    text->setObjectName(QStringLiteral("titleBarText"));
    layout->addWidget(text);
    layout->addStretch();

    const QStringList glyphs = {QStringLiteral("─"), QStringLiteral("□"), QStringLiteral("✕")};
    for (int i = 0; i < glyphs.size(); ++i) {
        auto *button = new QToolButton(titleBar);
        button->setObjectName(QStringLiteral("titleBarCtrl"));
        button->setText(glyphs.at(i));
        button->setToolTip(i == 0 ? QStringLiteral("最小化")
                                 : i == 1 ? QStringLiteral("最大化 / 还原")
                                          : QStringLiteral("关闭"));
        if (i == 2) button->setProperty("closeButton", QStringLiteral("true"));
        layout->addWidget(button);
        if (i == 0) connect(button, &QToolButton::clicked, this, &QMainWindow::showMinimized);
        if (i == 1) connect(button, &QToolButton::clicked, this, [this] {
            isMaximized() ? showNormal() : showMaximized();
        });
        if (i == 2) connect(button, &QToolButton::clicked, this, &QMainWindow::close);
    }
    titleBar->installEventFilter(this);
    root->addWidget(titleBar);
}

void MainWindow::buildNavigation(QHBoxLayout *appLayout)
{
    navPanel = new QFrame;
    navPanel->setObjectName(QStringLiteral("navPanel"));
    navPanel->setAttribute(Qt::WA_StyledBackground, true);
    navPanel->setFixedWidth(Tokens::NavExpanded);
    auto *v = new QVBoxLayout(navPanel);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto *brand = new QFrame(navPanel);
    brand->setObjectName(QStringLiteral("navBrand"));
    brand->setAttribute(Qt::WA_StyledBackground, true);
    brand->setFixedHeight(64);
    auto *brandLayout = new QHBoxLayout(brand);
    brandLayout->setContentsMargins(16, 0, 12, 0);
    brandLayout->setSpacing(10);
    auto *logo = new QFrame(brand);
    logo->setObjectName(QStringLiteral("navLogo"));
    logo->setAttribute(Qt::WA_StyledBackground, true);
    auto *logoLayout = new QHBoxLayout(logo);
    logoLayout->setContentsMargins(0, 0, 0, 0);
    auto *logoIcon = new QLabel(logo);
    logoIcon->setPixmap(makeNavIcon(2, Tokens::Card).pixmap(18, 18));
    logoIcon->setAlignment(Qt::AlignCenter);
    logoLayout->addWidget(logoIcon);
    brandLayout->addWidget(logo);

    auto *brandTextWidget = new QWidget(brand);
    auto *brandText = new QVBoxLayout(brandTextWidget);
    brandText->setContentsMargins(0, 0, 0, 0);
    brandText->setSpacing(1);
    auto *brandTitle = new QLabel(QStringLiteral("智慧图书馆"), brandTextWidget);
    brandTitle->setObjectName(QStringLiteral("navBrandTitle"));
    auto *brandSub = new QLabel(QStringLiteral("SMART LIBRARY"), brandTextWidget);
    brandSub->setObjectName(QStringLiteral("navBrandSub"));
    brandText->addWidget(brandTitle);
    brandText->addWidget(brandSub);
    brandLayout->addWidget(brandTextWidget, 1);
    v->addWidget(brand);

    navGroup = new QLabel(QStringLiteral("工作台"), navPanel);
    navGroup->setObjectName(QStringLiteral("navGroup"));
    v->addWidget(navGroup);

    navigation = new QListWidget(navPanel);
    navigation->setObjectName(QStringLiteral("sideNav"));
    navigation->setAttribute(Qt::WA_StyledBackground, true);
    navigation->setFrameShape(QFrame::NoFrame);
    navigation->setIconSize(QSize(18, 18));
    navigation->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navigation->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    navigation->setSpacing(0);
    navigation->setFocusPolicy(Qt::NoFocus);
    v->addWidget(navigation, 1);

    navFoot = new QFrame(navPanel);
    navFoot->setObjectName(QStringLiteral("navFoot"));
    navFoot->setAttribute(Qt::WA_StyledBackground, true);
    navFoot->setFixedHeight(52);
    auto *footLayout = new QHBoxLayout(navFoot);
    footLayout->setContentsMargins(14, 0, 12, 0);
    footLayout->setSpacing(9);
    navAvatar = new QLabel(QStringLiteral("图"), navFoot);
    navAvatar->setObjectName(QStringLiteral("avatar"));
    navAvatar->setAlignment(Qt::AlignCenter);
    footLayout->addWidget(navAvatar);
    auto *who = new QWidget(navFoot);
    auto *whoLayout = new QVBoxLayout(who);
    whoLayout->setContentsMargins(0, 0, 0, 0);
    whoLayout->setSpacing(0);
    navUserName = new QLabel(QStringLiteral("未登录"), who);
    navUserName->setObjectName(QStringLiteral("navUserName"));
    navUserRole = new QLabel(QStringLiteral("请先登录"), who);
    navUserRole->setObjectName(QStringLiteral("navUserRole"));
    whoLayout->addWidget(navUserName);
    whoLayout->addWidget(navUserRole);
    footLayout->addWidget(who, 1);
    v->addWidget(navFoot);

    appLayout->addWidget(navPanel);
}

void MainWindow::buildToolbar(QVBoxLayout *rightLayout)
{
    auto *bar = new QFrame;
    bar->setObjectName(QStringLiteral("toolbar"));
    bar->setAttribute(Qt::WA_StyledBackground, true);
    bar->setFixedHeight(Tokens::ToolbarHeight);
    auto *h = new QHBoxLayout(bar);
    h->setContentsMargins(24, 0, 24, 0);
    h->setSpacing(12);

    crumbPrefix = new QLabel(QStringLiteral("工作台"), bar);
    crumbPrefix->setObjectName(QStringLiteral("crumb"));
    h->addWidget(crumbPrefix);
    auto *crumbSep = new QLabel(QStringLiteral("/"), bar);
    crumbSep->setObjectName(QStringLiteral("crumb"));
    h->addWidget(crumbSep);
    crumbLabel = new QLabel(QStringLiteral("数据总览"), bar);
    crumbLabel->setObjectName(QStringLiteral("crumbCurrent"));
    h->addWidget(crumbLabel);

    globalSearchFrame = new QFrame(bar);
    globalSearchFrame->setObjectName(QStringLiteral("globalsearch"));
    globalSearchFrame->setAttribute(Qt::WA_StyledBackground, true);
    globalSearchFrame->setFixedWidth(340);
    auto *searchLayout = new QHBoxLayout(globalSearchFrame);
    searchLayout->setContentsMargins(10, 0, 8, 0);
    searchLayout->setSpacing(6);
    auto *searchIcon = new QLabel(globalSearchFrame);
    searchIcon->setObjectName(QStringLiteral("globalSearchIcon"));
    searchIcon->setText(QStringLiteral("⌕"));
    searchIcon->setFixedWidth(16);
    searchLayout->addWidget(searchIcon);
    globalSearchEdit = new QLineEdit(globalSearchFrame);
    globalSearchEdit->setPlaceholderText(QStringLiteral("搜索图书、作者、ISBN..."));
    searchLayout->addWidget(globalSearchEdit, 1);
    auto *shortcutHint = new QLabel(QStringLiteral("Ctrl K"), globalSearchFrame);
    shortcutHint->setObjectName(QStringLiteral("globalSearchHint"));
    searchLayout->addWidget(shortcutHint);
    h->addSpacing(12);
    h->addWidget(globalSearchFrame);
    h->addStretch(1);

    auto *notificationContainer = new QWidget(bar);
    auto *notificationLayout = new QGridLayout(notificationContainer);
    notificationLayout->setContentsMargins(0, 0, 0, 0);
    notificationLayout->setSpacing(0);
    auto *notificationButton = new QToolButton(notificationContainer);
    notificationButton->setObjectName(QStringLiteral("notificationsButton"));
    notificationButton->setAccessibleName(QStringLiteral("通知中心"));
    notificationButton->setIcon(bellIcon());
    notificationButton->setIconSize(QSize(18, 18));
    notificationButton->setPopupMode(QToolButton::InstantPopup);
    auto *notificationMenu = new QMenu(notificationButton);
    notificationMenu->setMinimumWidth(360);
    notificationButton->setMenu(notificationMenu);
    notificationLayout->addWidget(notificationButton, 0, 0);
    notificationBadge = new QLabel(notificationContainer);
    notificationBadge->setObjectName(QStringLiteral("notificationBadge"));
    notificationBadge->setAlignment(Qt::AlignCenter);
    notificationBadge->hide();
    notificationLayout->addWidget(notificationBadge, 0, 0, Qt::AlignTop | Qt::AlignRight);
    h->addWidget(notificationContainer);

    auto *profileBox = new QFrame(bar);
    profileBox->setObjectName(QStringLiteral("profileBox"));
    profileBox->setAttribute(Qt::WA_StyledBackground, true);
    auto *profileLayout = new QHBoxLayout(profileBox);
    profileLayout->setContentsMargins(6, 0, 6, 0);
    profileLayout->setSpacing(8);
    profileAvatar = new QLabel(QStringLiteral("图"), profileBox);
    profileAvatar->setObjectName(QStringLiteral("avatar"));
    profileAvatar->setAlignment(Qt::AlignCenter);
    profileLayout->addWidget(profileAvatar);
    auto *profileText = new QWidget(profileBox);
    profileText->setObjectName(QStringLiteral("profileText"));
    auto *profileTextLayout = new QVBoxLayout(profileText);
    profileTextLayout->setContentsMargins(0, 0, 0, 0);
    profileTextLayout->setSpacing(0);
    auto *profileName = new QLabel(QStringLiteral("未登录"), profileText);
    profileName->setObjectName(QStringLiteral("navUserName"));
    auto *profileRole = new QLabel(QStringLiteral("请先登录"), profileText);
    profileRole->setObjectName(QStringLiteral("navUserRole"));
    profileTextLayout->addWidget(profileName);
    profileTextLayout->addWidget(profileRole);
    profileLayout->addWidget(profileText);
    profileButton = new QToolButton(profileBox);
    profileButton->setObjectName(QStringLiteral("profileButton"));
    profileButton->setText(QStringLiteral("›"));
    profileButton->setPopupMode(QToolButton::InstantPopup);
    profileLayout->addWidget(profileButton);
    h->addWidget(profileBox);
    rightLayout->addWidget(bar);

    auto *userMenu = new QMenu(profileButton);
    auto *profileHeading = userMenu->addAction(QStringLiteral("个人信息"));
    auto *menuName = userMenu->addAction(QString());
    auto *menuAccount = userMenu->addAction(QString());
    auto *menuRole = userMenu->addAction(QString());
    profileHeading->setEnabled(false);
    menuName->setEnabled(false);
    menuAccount->setEnabled(false);
    menuRole->setEnabled(false);
    userMenu->addSeparator();
    auto *changePassword = userMenu->addAction(QStringLiteral("修改本人密码"));
    auto *dbSettings = userMenu->addAction(QStringLiteral("数据库连接设置…"));
    auto *logout = userMenu->addAction(QStringLiteral("退出登录"));
    profileButton->setMenu(userMenu);
    connect(userMenu, &QMenu::aboutToShow, this,
            [this, menuName, menuAccount, menuRole, dbSettings] {
        const auto session = appContext.session();
        menuName->setText(QStringLiteral("姓名：%1").arg(session.displayName));
        menuAccount->setText(QStringLiteral("账号：%1").arg(session.username));
        menuRole->setText(QStringLiteral("身份：%1").arg(roleName(session)));
        dbSettings->setVisible(bool(configureDatabase) && session.authenticated
                               && session.role == Library::WorkerRole::Administrator);
    });
    connect(changePassword, &QAction::triggered, this, &MainWindow::changeOwnPassword);
    connect(dbSettings, &QAction::triggered, this, [this] {
        if (configureDatabase && configureDatabase()) {
            showToast(QStringLiteral("数据库连接已保存，重启应用后完全生效。"));
            statusBar()->showMessage(QStringLiteral("数据库连接配置已更新，重启后完全生效。"), 10000);
        }
    });
    connect(logout, &QAction::triggered, this, &MainWindow::logout);
    // 点击头像区域也能展开个人菜单。
    profileAvatar->installEventFilter(this);
    profileText->installEventFilter(this);

    auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+K")), this);
    connect(shortcut, &QShortcut::activated, this, &MainWindow::focusGlobalSearch);
    connect(globalSearchEdit, &QLineEdit::returnPressed,
            this, &MainWindow::globalSearchRequested);
    connect(notificationMenu, &QMenu::aboutToShow, this, [this, notificationMenu] {
        refreshNotifications();
        notificationMenu->clear();
        auto *heading = notificationMenu->addAction(QStringLiteral("通知中心"));
        heading->setEnabled(false);
        notificationMenu->addSeparator();

        const auto session = appContext.session();
        Library::NotificationSnapshot snapshot;
        const auto loaded = services.notificationService.load(session, snapshot);
        if (!loaded.ok) {
            statusBar()->showMessage("通知加载失败：" + loaded.message, 10000);
            auto *failed = notificationMenu->addAction(loaded.message);
            failed->setEnabled(false);
            return;
        }

        for (const auto &notice : snapshot.publishedNotices) {
            auto *action = notificationMenu->addAction(
                QStringLiteral("图书馆公告 · %1").arg(notice.title));
            const QString content = notice.content;
            const QString title = notice.title;
            connect(action, &QAction::triggered, this, [this, title, content] {
                showToast(QStringLiteral("%1 · %2").arg(title, content));
            });
        }

        const bool individualLoans = session.role == Library::WorkerRole::Reader;
        // 管理员无借阅管理页面，逾期/到期提醒不显示可点击动作，只保留公告。
        const bool showLoanReminders = session.role != Library::WorkerRole::Administrator;
        if (showLoanReminders && !snapshot.overdueLoans.isEmpty()) {
            if (individualLoans) {
                for (const auto &reminder : snapshot.overdueLoans) {
                    auto *action = notificationMenu->addAction(
                        QStringLiteral("已逾期 %1 天 · %2")
                            .arg(reminder.overdueDays).arg(reminder.bookLabel));
                    connect(action, &QAction::triggered, this, [this] {
                        borrowPage->showLoans(2);
                        showBorrowPage();
                    });
                }
            } else {
                auto *action = notificationMenu->addAction(
                    QStringLiteral("逾期借阅：%1 条").arg(snapshot.overdueLoans.size()));
                connect(action, &QAction::triggered, this, [this] {
                    borrowPage->showLoans(2);
                    showBorrowPage();
                });
            }
        }
        if (showLoanReminders && !snapshot.dueSoonLoans.isEmpty()) {
            if (individualLoans) {
                for (const auto &reminder : snapshot.dueSoonLoans) {
                    auto *action = notificationMenu->addAction(
                        QStringLiteral("即将到期 · %1 · %2")
                            .arg(reminder.bookLabel,
                                 reminder.dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
                    connect(action, &QAction::triggered, this, [this] {
                        borrowPage->showLoans(4);
                        showBorrowPage();
                    });
                }
            } else {
                auto *action = notificationMenu->addAction(
                    QStringLiteral("7 天内到期：%1 条").arg(snapshot.dueSoonLoans.size()));
                connect(action, &QAction::triggered, this, [this] {
                    borrowPage->showLoans(4);
                    showBorrowPage();
                });
            }
        }

        if (snapshot.totalCount() == 0) {
            auto *empty = notificationMenu->addAction(QStringLiteral("暂无提醒"));
            empty->setEnabled(false);
        }
    });
}

void MainWindow::buildMainPage()
{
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

    mainShell = new QWidget;
    mainShell->setObjectName(QStringLiteral("mainShell"));
    auto *root = new QVBoxLayout(mainShell);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    buildTitleBar(root);

    auto *appLayout = new QHBoxLayout;
    appLayout->setContentsMargins(0, 0, 0, 0);
    appLayout->setSpacing(0);
    buildNavigation(appLayout);
    auto *right = new QWidget;
    right->setObjectName(QStringLiteral("rightPane"));
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);
    buildToolbar(rightLayout);

    auto *contentFrame = new QFrame;
    contentFrame->setObjectName(QStringLiteral("contentFrame"));
    contentFrame->setAttribute(Qt::WA_StyledBackground, true);
    auto *contentLayout = new QVBoxLayout(contentFrame);
    contentLayout->setContentsMargins(22, 22, 24, 24);
    contentLayout->setSpacing(0);
    mainContent = new QStackedWidget;
    mainContent->setObjectName(QStringLiteral("pageContent"));
    contentLayout->addWidget(mainContent);
    rightLayout->addWidget(contentFrame, 1);
    appLayout->addWidget(right, 1);
    root->addLayout(appLayout, 1);

    // 遮罩 / 抽屉 / Toast 覆盖在内容区之上，几何由 resizeEvent 维护。
    drawerMask = new QFrame(mainShell);
    drawerMask->setObjectName(QStringLiteral("drawerMask"));
    drawerMask->setAttribute(Qt::WA_StyledBackground, true);
    drawerMask->hide();
    drawerMask->installEventFilter(this);
    drawer = new Library::Presentation::DetailDrawer(mainShell);
    toast = new Library::Presentation::Toast(mainShell);
    auto *grip = new QSizeGrip(mainShell);
    grip->setFixedSize(14, 14);

    auto addPage = [this](const QString &title, QWidget *page) {
        auto *item = new QListWidgetItem(title, navigation);
        item->setData(Qt::UserRole, title);
        item->setData(Qt::AccessibleTextRole, title);
        item->setToolTip(title);
        item->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        mainPages.append(page);
        mainContent->addWidget(page);
    };
    addPage(QStringLiteral("数据总览"), createDashboardPage());
    borrowPage = new Library::Presentation::BorrowPage(services.loanService, nullptr, !services.remote);
    borrowPage->setRequireReturnConfirmation(true);
    addPage(QStringLiteral("我的图书馆"), borrowPage);
    const auto catalogBooks = services.remote
        ? Library::QueryResult<Book>::success({}, {}, 0)
        : services.bookService.searchAllBooks();
    if (!catalogBooks.ok) {
        statusBar()->showMessage("图书目录加载失败：" + catalogBooks.message, 10000);
    }
    catalogPage = new Library::Presentation::BooksPage(catalogBooks.items);
    if (services.remote) catalogPage->setCoverSource(services.remote);
    addPage(QStringLiteral("图书目录"), catalogPage);
    bookManagementPage = new Library::Presentation::BookPage(services.bookService, nullptr, !services.remote);
    addPage(QStringLiteral("图书管理"), bookManagementPage);
    kindPage = new Library::Presentation::KindPage(services.bookService, nullptr, !services.remote);
    addPage(QStringLiteral("分类管理"), kindPage);
    addPage(QStringLiteral("借阅管理"), new QWidget);
    readerManagementPage = new ReaderManagementPage(services.userService, nullptr, !services.remote);
    connect(readerManagementPage, &ReaderManagementPage::dataChanged,
            this, [this] {
        // 读者状态变化（尤其是黑名单）要立刻同步到人员管理页与统计/首页读模型。
        if (readerManagementPage) readerManagementPage->refresh();
        if (workerManagementPage && services.authService.canManageWorkers(appContext.session())) workerManagementPage->refresh();
        if (statisticsPage) statisticsPage->refresh();
        refreshDashboard();
    });
    connect(readerManagementPage, &ReaderManagementPage::loansChanged,
            this, &MainWindow::refreshLoans);
    connect(readerManagementPage, &ReaderManagementPage::errorOccurred,
            this, &MainWindow::error);
    addPage(QStringLiteral("读者管理"), readerManagementPage);

    workerManagementPage = new WorkerManagementPage(services.userService, nullptr, !services.remote);
    connect(workerManagementPage, &WorkerManagementPage::dataChanged,
            this, [this] {
        workerManagementPage->refresh();
        const auto current = appContext.session();
        if (const auto updated = services.userService.findWorker(current.userId)) {
            Library::Session refreshed = current;
            refreshed.displayName = updated->name;
            refreshed.username = updated->username;
            refreshed.isSuperAdmin = updated->isSuperAdmin;
            appContext.setSession(refreshed);
            updateSessionIdentity();
        }
        refreshDashboard();
        if (statisticsPage) statisticsPage->refresh();
    });
    connect(workerManagementPage, &WorkerManagementPage::errorOccurred,
            this, &MainWindow::error);
    addPage(QStringLiteral("人员管理"), workerManagementPage);
    statisticsPage = new Library::Presentation::StatisticsPage(&services.statisticsService, nullptr, !services.remote);
    addPage(QStringLiteral("统计看板"), statisticsPage);
    settingsPage = new Library::Presentation::SettingsPage(&services.settingsService);
    addPage(QStringLiteral("系统设置"), settingsPage);
    noticesPage = new Library::Presentation::NoticesPage(&services.noticeService, nullptr, !services.remote);
    addPage(QStringLiteral("公告管理"), noticesPage);
    auditPage = new Library::Presentation::AuditPage(&services.auditService, nullptr, !services.remote);
    addPage(QStringLiteral("操作日志"), auditPage);

    updateNavigationIcons();

    detailPage = new Library::Presentation::BookDetailPage(catalogBooks.items);
    mainContent->addWidget(detailPage);

    connect(mainContent, &QStackedWidget::currentChanged, this, [this](int) {
        QWidget *current = mainContent->currentWidget();
        if (current == mainPages.value(0)) refreshDashboard();
        if (services.remote && current == catalogPage) catalogPage->refresh();
        if (services.remote && current == bookManagementPage) {
            bookManagementPage->refreshKinds();
            bookManagementPage->refresh();
        }
        if (services.remote && current == kindPage) kindPage->refresh();
        if (current == borrowPage) {
            const auto settingsResult = services.settingsService.reload();
            if (!settingsResult.ok) {
                statusBar()->showMessage("系统设置刷新失败：" + settingsResult.message, 10000);
            }
            borrowPage->refresh();
        }
        // 进入分类相关页面时无条件重查 kinds 表：不能只靠"恰好有人 emit kindsChanged"，
        // 否则换页/重新登录/另一客户端新增分类后，下拉框会停留在旧的两项。
        if (current == catalogPage || current == bookManagementPage || current == kindPage) {
            refreshCategorySources();
        }
        if (current == bookManagementPage) bookManagementPage->refresh();
        if (current == kindPage) kindPage->refresh();
        if (current == readerManagementPage) readerManagementPage->refresh();
        if (current == workerManagementPage) workerManagementPage->refresh();
        if (current == statisticsPage) statisticsPage->refresh();
        if (current == settingsPage) settingsPage->refreshFromStore();
        if (current == noticesPage) noticesPage->refresh();
        if (current == auditPage) auditPage->refresh();
        closeDrawer();
    });
    connect(noticesPage, &Library::Presentation::NoticesPage::noticesChanged,
            this, &MainWindow::refreshNotifications);
    connect(navigation, &QListWidget::currentRowChanged, this, &MainWindow::showPage);
    connect(navigation, &QListWidget::currentRowChanged, this, &MainWindow::updateBreadcrumb);
    connect(navigation, &QListWidget::currentRowChanged, this, [this](int) {
        updateNavigationIcons();
    });
    connect(catalogPage, &Library::Presentation::BooksPage::bookSelected, this, [this](int bookId) {
        const auto book = services.bookService.findBook(bookId);
        if (services.remote) {
            if (!book) return error("未能获取图书详情。");
            detailPage->setBooks({*book});
        }
        detailPage->setReturnCategory(book ? book->category : QString());
        if (!detailPage->showBook(bookId)) {
            error(QStringLiteral("未找到该图书。"));
            return;
        }
        mainContent->setCurrentWidget(detailPage);
    });
    connect(bookManagementPage, &Library::Presentation::BookPage::booksChanged, this, [this] {
        refreshBooks();
    });
    connect(bookManagementPage, &Library::Presentation::BookPage::statusMessage, this,
            [this](const QString &message) { showToast(message); });
    connect(kindPage, &Library::Presentation::KindPage::kindsChanged, this, [this] {
        bookManagementPage->refreshKinds();
        refreshBooks();
    });
    connect(kindPage, &Library::Presentation::KindPage::statusMessage, this,
            [this](const QString &message) { showToast(message); });
    connect(borrowPage, &Library::Presentation::BorrowPage::loansChanged, this, [this] {
        // refreshBooks 内含首页与通知刷新；借阅页自身也必须立即重查，
        // 否则从详情页发起的借还没法在我借阅/阅读历史中立刻出现。
        refreshBooks();
        if (borrowPage) borrowPage->refresh();
    });
    connect(borrowPage, &Library::Presentation::BorrowPage::reservationsChanged, this,
            &MainWindow::refreshNotifications);
    connect(borrowPage, &Library::Presentation::BorrowPage::statusMessage, this,
            [this](const QString &message) { showToast(message); });
    connect(borrowPage, &Library::Presentation::BorrowPage::auditRequested, this,
            [this](const QString &action, const QString &detail) { audit(action, detail); });
    connect(borrowPage, &Library::Presentation::BorrowPage::reminderRequested,
            this, &MainWindow::sendDueReminder);
    // 读者在图书详情页办理借阅/预约：此前信号未接线，业务层完全收不到请求。
    connect(detailPage, &Library::Presentation::BookDetailPage::borrowRequested,
            this, &MainWindow::borrowFromDetail);
    connect(detailPage, &Library::Presentation::BookDetailPage::reserveRequested,
            this, &MainWindow::reserveFromDetail);
    connect(detailPage, &Library::Presentation::BookDetailPage::loanHistoryRequested,
            this, &MainWindow::showBookLoans);
    connect(detailPage, &Library::Presentation::BookDetailPage::editBookRequested,
            this, &MainWindow::editBookFromDetail);
    connect(detailPage, &Library::Presentation::BookDetailPage::backRequested, this, [this] {
        const auto category = detailPage->returnCategory();
        if (!category.isEmpty()) catalogPage->setCategoryFilter(category);
        navigation->setCurrentRow(2);
        mainContent->setCurrentWidget(catalogPage);
    });
    connect(detailPage, &Library::Presentation::BookDetailPage::relatedBooksRequested, this,
            [this](const QString &keyword) {
        catalogPage->setSearchQuery(keyword);
        navigation->setCurrentRow(2);
    });

    pages->addWidget(mainShell);
    navigation->setCurrentRow(0);
}

void MainWindow::updateNavigationIcons()
{
    if (!navigation) return;
    for (int i = 0; i < navigation->count(); ++i) {
        const bool selected = navigation->currentRow() == i;
        navigation->item(i)->setIcon(makeNavIcon(i, selected ? Tokens::Primary : Tokens::Text2));
    }
}

void MainWindow::updateBreadcrumb(int row)
{
    if (!crumbLabel || !navigation) return;
    if (auto *item = navigation->item(row)) {
        crumbLabel->setText(item->data(Qt::UserRole).toString());
    }
}

void MainWindow::updateSessionIdentity()
{
    const auto session = appContext.session();
    const QString name = session.displayName.isEmpty() ? session.username : session.displayName;
    const QString initial = name.isEmpty() ? QStringLiteral("图") : name.left(1);
    if (navAvatar) navAvatar->setText(initial);
    if (navUserName) navUserName->setText(name);
    if (navUserRole) navUserRole->setText(roleName(session));
    if (profileAvatar) profileAvatar->setText(initial);
    if (auto *box = profileButton ? profileButton->parentWidget() : nullptr) {
        const auto labels = box->findChildren<QLabel *>(QStringLiteral("navUserName"));
        if (!labels.isEmpty()) labels.first()->setText(name);
        const auto roles = box->findChildren<QLabel *>(QStringLiteral("navUserRole"));
        if (!roles.isEmpty()) roles.first()->setText(roleName(session));
    }
    const bool readerSession = session.role == Library::WorkerRole::Reader;
    if (navGroup) {
        navGroup->setText(readerSession ? QStringLiteral("读者服务")
                                        : QStringLiteral("工作台"));
    }
    // 读者端数据总览不再出现搜索栏：工具栏全局搜索仅管理端可见。
    if (crumbPrefix) crumbPrefix->setText(readerSession ? QStringLiteral("读者服务")
                                                         : QStringLiteral("工作台"));
    if (globalSearchFrame) globalSearchFrame->setVisible(!readerSession);
    if (auto *text = findChild<QLabel *>(QStringLiteral("titleBarText"))) {
        text->setText(QStringLiteral("智慧图书馆管理系统 · %1")
                          .arg(session.role == Library::WorkerRole::Reader
                                   ? QStringLiteral("读者服务") : QStringLiteral("工作台")));
    }
}

void MainWindow::globalSearchRequested()
{
    if (!globalSearchEdit || !globalSearchFrame || !globalSearchFrame->isVisible()
        || !catalogPage) return;
    const QString keyword = globalSearchEdit->text().trimmed();
    if (keyword.isEmpty()) {
        focusGlobalSearch();
        return;
    }
    catalogPage->setSearchQuery(keyword);
    navigation->setCurrentRow(2);
    showToast(QStringLiteral("已在图书目录中搜索「%1」").arg(keyword));
}

void MainWindow::focusGlobalSearch()
{
    if (!globalSearchEdit || !globalSearchFrame || !globalSearchFrame->isVisible()) return;
    globalSearchEdit->setFocus();
    globalSearchEdit->selectAll();
}

int MainWindow::loginEdgesAt(const QPoint &global) const
{
    const QRect frame = frameGeometry();
    if (!frame.adjusted(-kResizeMargin, -kResizeMargin,
                        kResizeMargin, kResizeMargin).contains(global)) {
        return 0;
    }
    int edges = 0;
    if (global.x() <= frame.left() + kResizeMargin) edges |= EdgeLeft;
    if (global.x() >= frame.right() - kResizeMargin) edges |= EdgeRight;
    if (global.y() <= frame.top() + kResizeMargin) edges |= EdgeTop;
    if (global.y() >= frame.bottom() - kResizeMargin) edges |= EdgeBottom;
    return edges;
}

bool MainWindow::handleLoginResize(QObject *watched, QEvent *event)
{
    if (!loginShell || !pages || pages->currentIndex() != 0 || isMaximized()) {
        return false;
    }
    // 鼠标拖出窗口后释放事件可能落在别处：无论目标是谁都要清掉缩放状态。
    if (event->type() == QEvent::MouseButtonRelease && loginResizing) {
        loginResizing = false;
        loginResizeEdges = 0;
        return false;
    }
    if (event->type() == QEvent::MouseButtonPress && loginResizing) {
        loginResizing = false;
    }
    auto *widget = qobject_cast<QWidget *>(watched);
    if (!widget || (widget != loginShell && !loginShell->isAncestorOf(widget))) {
        return false;
    }
    // 标题栏保留拖动与窗口按钮，不参与边缘缩放；
    // 右下角 QSizeGrip 上的拖拽也统一由这里处理（无边框窗没有系统缩放边框）。
    if (widget == loginTitleBar
        || (loginTitleBar && loginTitleBar->isAncestorOf(widget))) {
        return false;
    }
    const QEvent::Type type = event->type();
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseMove
        && type != QEvent::MouseButtonRelease) {
        return false;
    }
    auto *mouse = static_cast<QMouseEvent *>(event);
    const QPoint global = mouseGlobal(mouse);

    if (type == QEvent::MouseButtonPress) {
        if (mouse->button() != Qt::LeftButton) return false;
        const int edges = loginEdgesAt(global);
        if (edges == 0) return false;
        loginResizeEdges = edges;
        loginResizeOrigin = global;
        loginResizeGeometry = frameGeometry();
        loginResizing = true;
        return true;
    }
    if (type == QEvent::MouseButtonRelease) {
        if (!loginResizing) return false;
        loginResizing = false;
        loginResizeEdges = 0;
        return true;
    }
    if (!loginResizing) {
        const int edges = loginEdgesAt(global);
        if (edges != 0) {
            widget->setCursor(resizeCursor(edges));
        } else if (isResizeCursor(widget->cursor().shape())) {
            widget->unsetCursor();
        }
        return false;
    }

    QRect target = loginResizeGeometry;
    const int dx = global.x() - loginResizeOrigin.x();
    const int dy = global.y() - loginResizeOrigin.y();
    if (loginResizeEdges & EdgeLeft) target.setLeft(target.left() + dx);
    if (loginResizeEdges & EdgeRight) target.setRight(target.right() + dx);
    if (loginResizeEdges & EdgeTop) target.setTop(target.top() + dy);
    if (loginResizeEdges & EdgeBottom) target.setBottom(target.bottom() + dy);
    const QSize minimum = minimumSize();
    if (target.width() < minimum.width()) {
        if (loginResizeEdges & EdgeLeft) target.setLeft(target.right() - minimum.width());
        else target.setRight(target.left() + minimum.width());
    }
    if (target.height() < minimum.height()) {
        if (loginResizeEdges & EdgeTop) target.setTop(target.bottom() - minimum.height());
        else target.setBottom(target.top() + minimum.height());
    }
    setGeometry(target);
    return true;
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (loginGrip && loginShell) {
        loginGrip->move(loginShell->width() - loginGrip->width(),
                        loginShell->height() - loginGrip->height());
        loginGrip->raise();
    }
    if (!mainShell) return;
    const int top = titleBar ? titleBar->height() : Tokens::TitleBarHeight;
    const int h = qMax(0, mainShell->height() - top);
    if (drawerMask) drawerMask->setGeometry(0, top, mainShell->width(), h);
    if (drawer) {
        drawer->setGeometry(mainShell->width() - Tokens::DrawerWidth, top,
                            Tokens::DrawerWidth, h);
    }
    if (toast) {
        toast->move((mainShell->width() - toast->width()) / 2,
                    mainShell->height() - toast->height() - 36);
    }
    if (auto *grip = mainShell->findChild<QSizeGrip *>()) {
        grip->move(mainShell->width() - grip->width(), mainShell->height() - grip->height());
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // 登录壳尺寸变化后立即把缩放手柄贴到右下角（布局变化不一定触发主窗口 resizeEvent）。
    if (watched == loginShell && event->type() == QEvent::Resize && loginGrip) {
        loginGrip->move(loginShell->width() - loginGrip->width(),
                        loginShell->height() - loginGrip->height());
        loginGrip->raise();
    }
    if (handleLoginResize(watched, event)) return true;
    if (watched == drawerMask && event->type() == QEvent::MouseButtonPress) {
        closeDrawer();
        return true;
    }
    if (profileButton && (watched == profileAvatar
                          || watched->objectName() == QStringLiteral("profileText"))) {
        if (event->type() == QEvent::MouseButtonPress) {
            profileButton->showMenu();
            return true;
        }
    }
    if (watched == titleBar || watched == loginTitleBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *e = static_cast<QMouseEvent *>(event);
            if (e->button() == Qt::LeftButton) dragOrigin = mouseGlobal(e) - frameGeometry().topLeft();
        } else if (event->type() == QEvent::MouseMove) {
            auto *e = static_cast<QMouseEvent *>(event);
            if ((e->buttons() & Qt::LeftButton) && !isMaximized()) move(mouseGlobal(e) - dragOrigin);
        } else if (event->type() == QEvent::MouseButtonDblClick) {
            isMaximized() ? showNormal() : showMaximized();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeDrawer()
{
    if (drawerMask) drawerMask->hide();
    if (drawer && drawer->isOpen()) drawer->closeDrawer();
}

void MainWindow::showToast(const QString &text)
{
    if (toast) toast->showMessage(text);
}

void MainWindow::showBookDrawer(int bookId)
{
    if (!drawer || !drawerMask) return;
    const auto book = services.bookService.findBook(bookId);
    if (!book) {
        error(QStringLiteral("未找到该图书。"));
        return;
    }
    auto *body = drawer->bodyLayout();
    auto *footer = drawer->footerLayout();
    clearDrawerLayout(body);
    clearDrawerLayout(footer);
    drawer->setTitle(QStringLiteral("图书详情"));

    // 与目录/详情/工作台一致：直接渲染数据库里的封面图片字节。
    auto *cover = new QLabel;
    cover->setObjectName(QStringLiteral("uiBookCover"));
    cover->setFixedHeight(150);
    cover->setAlignment(Qt::AlignCenter);
    const QPixmap coverImage = Library::Presentation::BookCover::pixmap(
        *book, QSize(Tokens::DrawerWidth - 40, 150),
        book->title.isEmpty() ? QStringLiteral("馆藏图书") : book->title.left(12));
    if (coverImage.height() > 0) {
        cover->setPixmap(coverImage.scaled(QSize(Tokens::DrawerWidth - 40, 150),
                                           Qt::KeepAspectRatio,
                                           Qt::SmoothTransformation));
    }
    body->addWidget(cover);
    body->addSpacing(16);

    auto *title = new QLabel(book->title);
    title->setObjectName(QStringLiteral("uiHeading"));
    title->setWordWrap(true);
    body->addWidget(title);
    auto *meta = new QLabel(QStringLiteral("%1 · %2 · %3")
                                .arg(book->author.isEmpty() ? QStringLiteral("作者未提供")
                                                            : book->author,
                                     book->publisher.isEmpty() ? QStringLiteral("出版社未提供")
                                                               : book->publisher,
                                     book->publishedAt.isValid()
                                         ? QString::number(book->publishedAt.year())
                                         : QStringLiteral("—")));
    meta->setObjectName(QStringLiteral("uiMuted"));
    meta->setWordWrap(true);
    body->addSpacing(4);
    body->addWidget(meta);
    body->addSpacing(14);

    auto *badge = new Library::Presentation::StatusBadge(
        book->available > 0
            ? Library::Presentation::StatusBadge::Tone::Ok
            : Library::Presentation::StatusBadge::Tone::Err,
        book->available > 0 ? QStringLiteral("可借 %1 册").arg(book->available)
                            : QStringLiteral("当前已借出"));
    body->addWidget(badge, 0, Qt::AlignLeft);
    body->addSpacing(16);

    const QVector<QPair<QString, QString>> fields = {
        {QStringLiteral("ISBN"), book->isbn.isEmpty() ? QStringLiteral("—") : book->isbn},
        {QStringLiteral("分类"), book->category.isEmpty() ? QStringLiteral("未分类") : book->category},
        {QStringLiteral("馆藏位置"), book->location.isEmpty() ? QStringLiteral("—") : book->location},
        {QStringLiteral("馆藏 / 可借"), QStringLiteral("%1 册 / %2 册").arg(book->total).arg(book->available)},
        {QStringLiteral("页数"), book->pageCount > 0 ? QString::number(book->pageCount) : QStringLiteral("—")}
    };
    for (const auto &field : fields) {
        auto *row = new QHBoxLayout;
        auto *key = new QLabel(field.first);
        key->setObjectName(QStringLiteral("uiCaption"));
        auto *value = new QLabel(field.second);
        value->setObjectName(QStringLiteral("uiNum"));
        value->setWordWrap(true);
        row->addWidget(key, 1);
        row->addWidget(value, 2);
        body->addLayout(row);
        body->addSpacing(8);
    }
    if (!book->description.isEmpty()) {
        body->addSpacing(8);
        auto *heading = new QLabel(QStringLiteral("内容简介"));
        heading->setObjectName(QStringLiteral("uiSectionTitle"));
        body->addWidget(heading);
        body->addSpacing(6);
        auto *description = new QLabel(book->description);
        description->setObjectName(QStringLiteral("uiMuted"));
        description->setWordWrap(true);
        body->addWidget(description);
    }
    body->addStretch(1);

    auto *catalogButton = new QPushButton(QStringLiteral("在目录中查看"));
    catalogButton->setProperty("kind", QStringLiteral("ghost"));
    auto *manageButton = new QPushButton(QStringLiteral("图书管理"));
    manageButton->setProperty("kind", QStringLiteral("primary"));
    // 无权管理图书的角色（如管理员、读者）不显示该入口，避免跳到隐藏页面。
    manageButton->setVisible(services.authService.canManageBooks(appContext.session()));
    footer->addStretch(1);
    footer->addWidget(catalogButton);
    footer->addWidget(manageButton);
    connect(catalogButton, &QPushButton::clicked, this, [this, title = book->title] {
        closeDrawer();
        catalogPage->setSearchQuery(title);
        navigation->setCurrentRow(2);
    });
    connect(manageButton, &QPushButton::clicked, this, [this] {
        closeDrawer();
        navigation->setCurrentRow(3);
    });

    drawerMask->show();
    drawerMask->raise();
    drawer->raise();
    drawer->openDrawer();
}
