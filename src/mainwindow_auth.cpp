#include "mainwindow.h"
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QStackedWidget>
#include <QDateTime>
#include "include/team3_users/accountsecurity.h"

void MainWindow::login()
{
    if (!dataLoaded) {
        error("无法登录：数据库连接或数据加载失败。请检查数据库配置和启动状态。");
        return;
    }

    const auto user = username->text().trimmed();
    const auto pass = password->text();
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
        userService.recordReaderLogin(reader.id, QDateTime::currentDateTime());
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
            workerService.recordWorkerLogin(worker.id, QDate::currentDate());
            break;
        }
    }

    if (!authenticated) {
        error("用户名或密码错误，或账号未在数据库中启用。");
        return;
    }

    appContext.setSession(session);
    audit(QStringLiteral("登录"), session.username);

    buildMainPage();
    userLabel->setText(QString("当前端：%1 | 用户：%2")
                           .arg(session.client == Library::ClientType::Manager
                                    ? "Manager"
                                    : "User",
                                session.displayName));
    navigation->item(0)->setHidden(false);
    navigation->item(1)->setHidden(false);
    navigation->item(2)->setHidden(false);
    navigation->item(4)->setHidden(session.role == Library::WorkerRole::Statistician);
    navigation->item(5)->setHidden(!session.canManageReaders());
    navigation->item(6)->setHidden(!session.canManageWorkers());
    navigation->item(7)->setHidden(!session.canViewStatistics());
    navigation->item(8)->setHidden(!session.canManageWorkers());
    navigation->item(9)->setHidden(!session.canManageWorkers());
    navigation->item(10)->setHidden(!session.canManageWorkers());
    const bool readerSession = session.role == Library::WorkerRole::Reader;
    detailPage->setBorrowAllowed(readerSession || session.canManageBooks());
    bookManagementPage->setManagementEnabled(session.canManageBooks());
    kindPage->setManagementEnabled(session.canManageBooks());
    borrowReader->setText(readerSession ? QString::number(session.userId) : QString());
    borrowReader->setReadOnly(readerSession);
    refreshLoans();
    saveData();
    navigation->setCurrentRow(0);
    mainContent->setCurrentIndex(0);
    pages->setCurrentIndex(1);
}

void MainWindow::logout()
{
    audit(QStringLiteral("退出登录"), appContext.session().username);
    appContext.logout();
    username->clear();
    password->clear();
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

    if (!result.ok) error(result.message);
    else saveData();
}
