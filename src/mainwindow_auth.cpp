#include "mainwindow.h"
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolButton>
#include <QDateTime>
#include "include/team3_users/accountsecurity.h"

void MainWindow::login()
{
    if (!dataLoaded) {
        error("无法登录：数据库连接或数据加载失败。请检查数据库配置和启动状态。");
        return;
    }

    const auto user = loginPage->username().trimmed();
    const auto pass = loginPage->password();
    Library::Session session;
    bool authenticated = false;
    for (const auto &reader : readers) {
        if (reader.username.compare(user, Qt::CaseInsensitive) != 0) continue;
        if (!reader.enabled || reader.blacklisted) {
            error("该读者账号已停用或被列入黑名单。");
            return;
        }
        if (!Library::Team3::AccountSecurity::verifyPassword(
                pass, reader.passwordSalt, reader.passwordHash)) {
            break;
        }
        session.userId = reader.id;
        session.username = reader.username;
        session.displayName = reader.name;
        session.client = Library::ClientType::User;
        session.role = Library::WorkerRole::Reader;
        authenticated = true;
        const auto loginRecorded =
            userService.recordReaderLogin(reader.id, QDateTime::currentDateTime());
        if (!loginRecorded.ok) {
            error("无法记录读者登录：" + loginRecorded.message);
            return;
        }
        break;
    }

    if (!authenticated) {
        for (const auto &worker : workers) {
            if (worker.username.compare(user, Qt::CaseInsensitive) != 0) continue;
            if (!worker.enabled) {
                error("该馆员账号已停用。");
                return;
            }
            if (!Library::Team3::AccountSecurity::verifyPassword(
                    pass, worker.passwordSalt, worker.passwordHash)) {
                break;
            }
            session.userId = worker.id;
            session.username = worker.username;
            session.displayName = worker.name;
            session.client = Library::ClientType::Manager;
            session.role = worker.role;
            authenticated = true;
            const auto loginRecorded =
                workerService.recordWorkerLogin(worker.id, QDate::currentDate());
            if (!loginRecorded.ok) {
                error("无法记录馆员登录：" + loginRecorded.message);
                return;
            }
            break;
        }
    }

    if (!authenticated) {
        error("用户名或密码错误，或账号未在数据库中启用。");
        return;
    }
    observedRevisions.core = database.coreRevision();

    appContext.setSession(session);
    audit(QStringLiteral("登录"), session.username);

    buildMainPage();
    profileButton->setText(session.displayName.isEmpty()
                                ? session.username
                                : session.displayName);
    const QString libraryLabel = QStringLiteral("我的图书馆");
    navigation->item(1)->setData(Qt::UserRole, libraryLabel);
    navigation->item(1)->setData(Qt::AccessibleTextRole, libraryLabel);
    navigation->item(1)->setToolTip(libraryLabel);
    if (navigation->width() >= 100) {
        navigation->item(1)->setText(libraryLabel);
    }
    navigation->item(0)->setHidden(false);
    navigation->item(1)->setHidden(session.role != Library::WorkerRole::Reader);
    navigation->item(2)->setHidden(false);
    navigation->item(3)->setHidden(!session.canManageBooks());
    navigation->item(4)->setHidden(!session.canManageBooks());
    navigation->item(5)->setHidden(session.role == Library::WorkerRole::Statistician
                                   || session.role == Library::WorkerRole::Reader);
    navigation->item(6)->setHidden(!session.canManageReaders());
    navigation->item(7)->setHidden(!session.canManageWorkers());
    navigation->item(8)->setHidden(!session.canViewStatistics());
    navigation->item(9)->setHidden(!session.canManageWorkers());
    navigation->item(10)->setHidden(!session.canManageWorkers());
    navigation->item(11)->setHidden(!session.canManageWorkers());
    const bool readerSession = session.role == Library::WorkerRole::Reader;
    detailPage->setBorrowAllowed(readerSession || session.canManageBooks());
    bookManagementPage->setManagementEnabled(session.canManageBooks());
    kindPage->setManagementEnabled(session.canManageBooks());
    // 借阅页按角色切换“本人视图/馆员视图”，读者只能给自己借书和预约。
    borrowPage->setSession(session);
    workerManagementPage->setCurrentUserId(session.userId);
    refreshLoans();
    refreshNotifications();
    navigation->setCurrentRow(0);
    mainContent->setCurrentIndex(0);
    pages->setCurrentIndex(1);
}

void MainWindow::logout()
{
    audit(QStringLiteral("退出登录"), appContext.session().username);
    appContext.logout();
    loginPage->clearInputs();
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

    Library::OperationResult result;
    if (session.role == Library::WorkerRole::Reader) {
        auto reader = std::find_if(readers.begin(), readers.end(),
                                    [&session](const Reader &item) {
                                        return item.id == session.userId;
                                    });
        if (reader == readers.end()
            || !Library::Team3::AccountSecurity::verifyPassword(
                currentPassword, reader->passwordSalt, reader->passwordHash)) {
            error("当前密码不正确。");
            return;
        }
        result = userService.changeReaderPassword(session.userId, newPassword);
    } else {
        auto worker = std::find_if(workers.begin(), workers.end(),
                                    [&session](const Library::Worker &item) {
                                        return item.id == session.userId;
                                    });
        if (worker == workers.end()
            || !Library::Team3::AccountSecurity::verifyPassword(
                currentPassword, worker->passwordSalt, worker->passwordHash)) {
            error("当前密码不正确。");
            return;
        }
        result = workerService.changeWorkerPassword(session.userId, newPassword);
    }

    if (!result.ok) {
        error(result.message);
    } else {
        statusBar()->showMessage(QStringLiteral("密码修改成功。"), 5000);
    }
}
