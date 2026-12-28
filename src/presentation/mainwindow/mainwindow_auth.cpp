#include "presentation/mainwindow/mainwindow.h"
#include "presentation/style/styletokens.h"

#include <QInputDialog>
#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolButton>
#include <QDateTime>

void MainWindow::login()
{
    if (!dataLoaded) {
        error("无法登录：数据库连接或数据加载失败。请检查数据库配置和启动状态。");
        return;
    }

    const auto user = loginPage->username().trimmed();
    const auto pass = loginPage->password();
    if (services.remote) {
        if (!loginPage->isEnabled()) return;
        loginPage->setEnabled(false);
        statusBar()->showMessage("正在连接服务器…");
        services.remote->loginAsync(user, pass, this, [this](auto op, auto actor) {
            loginPage->setEnabled(true);
            statusBar()->clearMessage();
            completeLogin(op, actor);
        });
        return;
    }
    Library::Session session;
    const auto authentication =
        services.authService.authenticate(user, pass, session);
    completeLogin(authentication, session);
}

void MainWindow::completeLogin(const Library::OperationResult &authentication,
                               const Library::Session &session)
{
    if (!authentication.ok) {
        error(authentication.message);
        return;
    }

    loginPage->clearInputs();
    appContext.setSession(session);
    if (services.remote) {
        const auto op = services.settingsService.reload();
        if (!op.ok) statusBar()->showMessage(op.message, 8000);
    }
    audit(QStringLiteral("登录"), session.username);

    buildMainPage();
    updateSessionIdentity();
    const QString libraryLabel = QStringLiteral("我的图书馆");
    navigation->item(1)->setData(Qt::UserRole, libraryLabel);
    navigation->item(1)->setData(Qt::AccessibleTextRole, libraryLabel);
    navigation->item(1)->setToolTip(libraryLabel);
    if (navigation->width() >= 100) {
        navigation->item(1)->setText(libraryLabel);
    }
    // 管理员按权限只有人员管理、系统设置与统计等职责，不提供数据总览页面。
    navigation->item(0)->setHidden(session.role == Library::WorkerRole::Administrator);
    navigation->item(1)->setHidden(session.role != Library::WorkerRole::Reader);
    navigation->item(2)->setHidden(false);
    navigation->item(3)->setHidden(!services.authService.canManageBooks(session));
    navigation->item(4)->setHidden(!services.authService.canManageBooks(session));
    navigation->item(5)->setHidden(!services.authService.canManageBooks(session));
    navigation->item(6)->setHidden(!services.authService.canManageReaders(session));
    navigation->item(7)->setHidden(!services.authService.canManageWorkers(session));
    navigation->item(8)->setHidden(!services.authService.canViewStatistics(session));
    navigation->item(9)->setHidden(!services.authService.canManageWorkers(session));
    navigation->item(10)->setHidden(!services.authService.canManageWorkers(session));
    navigation->item(11)->setHidden(!services.authService.canManageWorkers(session));
    detailPage->setActionRole(session.role);
    bookManagementPage->setManagementEnabled(
        services.authService.canManageBooks(session));
    kindPage->setManagementEnabled(services.authService.canManageBooks(session));
    // 借阅页按角色切换“本人视图/馆员视图”，读者只能给自己借书和预约。
    if (!services.remote || session.role != Library::WorkerRole::Administrator) borrowPage->setSession(session);
    bookManagementPage->setSession(session);
    kindPage->setSession(session);
    readerManagementPage->setSession(session);
    if (!services.remote || services.authService.canManageWorkers(session)) workerManagementPage->setSession(session);
    statisticsPage->setSession(session);
    settingsPage->setSession(session);
    noticesPage->setSession(session);
    auditPage->setSession(session);
    refreshLoans();
    refreshNotifications();
    // 进入主界面后恢复管理端最小尺寸，登录界面的自由缩放不影响固定栅格布局。
    setMinimumSize(Library::Presentation::Tokens::MinWindowWidth,
                   Library::Presentation::Tokens::MinWindowHeight);
    // 登录后进入首个可见导航页；管理员无数据总览时不会停留在隐藏页上。
    int firstVisible = 0;
    for (int i = 0; i < navigation->count(); ++i) {
        if (!navigation->item(i)->isHidden()) {
            firstVisible = i;
            break;
        }
    }
    navigation->setCurrentRow(firstVisible);
    mainContent->setCurrentWidget(mainPages.at(firstVisible));
    pages->setCurrentIndex(1);
}

void MainWindow::expireSession()
{
    if (services.remote) {
        appContext.logout();
        hide();
        QApplication::exit(RestartLogin);
    }
}

void MainWindow::logout()
{
    if (services.remote) {
        services.remote->logout();
        expireSession();
        return;
    }
    audit(QStringLiteral("退出登录"), appContext.session().username);
    appContext.logout();
    loginPage->clearInputs();
    // 回到登录页重新开放自由缩放；若此前最大化则先还原，避免登录卡片被拉伸。
    if (isMaximized()) showNormal();
    setMinimumSize(Library::Presentation::Tokens::LoginMinWindowWidth,
                   Library::Presentation::Tokens::LoginMinWindowHeight);
    pages->setCurrentIndex(0);
}

void MainWindow::changeOwnPassword()
{
    const auto session = appContext.session();
    bool accepted = false;
    const auto currentPassword = QInputDialog::getText(
        this, "修改本人密码", "当前密码：", QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto newPassword = QInputDialog::getText(
        this, "修改本人密码", "新密码（至少 5 个字符）：",
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;

    if (services.remote) {
        const auto op = services.remote->changeOwnPassword(currentPassword, newPassword);
        if (!op.ok) return error(op.message);
        QMessageBox::information(this, "密码修改成功", "请使用新密码重新登录。");
        expireSession();
        return;
    }
    const auto verified =
        services.authService.verifyPassword(session, currentPassword);
    if (!verified.ok) {
        error(verified.message);
        return;
    }

    Library::OperationResult result;
    if (session.role == Library::WorkerRole::Reader) {
        result = services.userService.changeReaderPassword(session, session.userId, newPassword);
    } else {
        result = services.userService.changeWorkerPassword(session, session.userId, newPassword);
    }

    if (!result.ok) {
        error(result.message);
    } else {
        statusBar()->showMessage(QStringLiteral("密码修改成功。"), 5000);
    }
}
