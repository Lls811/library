#include "mainwindow.h"
#include <QInputDialog>
#include <QComboBox>
#include <QLineEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include "mainwindow_ui.h"
#include "mainwindow_ui.h"

Reader *MainWindow::selectedReader()
{
    if (!readerTable || readerTable->currentRow() < 0) {
        return nullptr;
    }

    const int id = readerTable->item(readerTable->currentRow(), 0)->text().toInt();
    for (auto &reader : readers) {
        if (reader.id == id) {
            return &reader;
        }
    }
    return nullptr;
}

Library::Worker *MainWindow::selectedWorker()
{
    if (!workerTable || workerTable->currentRow() < 0) {
        return nullptr;
    }

    const int id = workerTable->item(workerTable->currentRow(), 0)->text().toInt();
    for (auto &worker : workers) {
        if (worker.id == id) {
            return &worker;
        }
    }
    return nullptr;
}

void MainWindow::refreshReaders()
{
    if (!readerTable) return;
    readerTable->setRowCount(0);
    const auto query = readerSearch ? readerSearch->text().trimmed() : QString();
    for (const auto &reader : userService.searchReaders(query)) {
        const int row = readerTable->rowCount();
        readerTable->insertRow(row);
        MainWindowUi::setRow(readerTable, row, {
            QString::number(reader.id), reader.name, reader.type, reader.phone,
            reader.username, reader.enabled ? "启用" : "停用",
            reader.blacklisted ? "是" : "否",
            reader.lastLogin.isValid()
                ? reader.lastLogin.toString("yyyy-MM-dd HH:mm")
                : "从未登录"
        });
    }
    if (readerEmptyHint) {
        readerEmptyHint->setVisible(readerTable->rowCount() == 0);
    }
}

void MainWindow::refreshWorkers()
{
    if (!workerTable) return;
    workerTable->setRowCount(0);
    const auto query = workerSearch ? workerSearch->text().trimmed() : QString();
    for (const auto &worker : workerService.searchWorkers(query)) {
        QString role;
        switch (worker.role) {
        case Library::WorkerRole::Administrator: role = "管理员"; break;
        case Library::WorkerRole::Statistician: role = "统计员"; break;
        case Library::WorkerRole::Librarian: role = "馆员"; break;
        case Library::WorkerRole::Reader: role = "读者"; break;
        }
        const int row = workerTable->rowCount();
        workerTable->insertRow(row);
        MainWindowUi::setRow(workerTable, row, {
            QString::number(worker.id), worker.employeeNo, worker.name, worker.phone,
            worker.username, role, worker.enabled ? "启用" : "停用",
            worker.lastLoginDate.isValid()
                ? worker.lastLoginDate.toString("yyyy-MM-dd")
                : "从未登录"
        });
    }
    if (workerEmptyHint) {
        workerEmptyHint->setVisible(workerTable->rowCount() == 0);
    }
}

void MainWindow::addReader()
{
    while (std::any_of(workers.cbegin(), workers.cend(),
                       [this](const Library::Worker &worker) {
                           return worker.id == nextReaderId;
                       })) {
        ++nextReaderId;
    }
    Reader reader;
    reader.id = nextReaderId;
    reader.name = readerNameEdit->text().trimmed();
    reader.type = readerTypeEdit->text().trimmed().isEmpty()
                      ? "本科生" : readerTypeEdit->text().trimmed();
    reader.phone = readerPhoneEdit->text().trimmed();
    reader.username = readerUsernameEdit->text().trimmed();
    const auto result = userService.createReader(reader, readerPasswordEdit->text());
    if (!result.ok) {
        error(result.message);
        return;
    }
    ++nextReaderId;
    saveData();

    readerNameEdit->clear();
    readerTypeEdit->clear();
    readerPhoneEdit->clear();
    readerUsernameEdit->clear();
    readerPasswordEdit->clear();
    refreshReaders();
}

void MainWindow::editReader()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }

    bool accepted = false;
    Reader updated = *reader;
    updated.name = QInputDialog::getText(
        this, "编辑读者", "姓名：", QLineEdit::Normal, reader->name, &accepted);
    if (!accepted) return;
    updated.type = QInputDialog::getText(
        this, "编辑读者", "类别：", QLineEdit::Normal, reader->type, &accepted);
    if (!accepted) return;
    updated.phone = QInputDialog::getText(
        this, "编辑读者", "电话：", QLineEdit::Normal, reader->phone, &accepted);
    if (!accepted) return;
    updated.username = QInputDialog::getText(
        this, "编辑读者", "登录账号：", QLineEdit::Normal, reader->username, &accepted);
    if (!accepted) return;

    const auto result = userService.saveReader(updated);
    if (!result.ok) {
        error(result.message);
        return;
    }
    saveData();
    refreshReaders();
    refreshLoans();
}

void MainWindow::toggleReaderEnabled()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }
    const auto result = userService.setReaderEnabled(reader->id, !reader->enabled);
    if (!result.ok) error(result.message);
    else saveData();
    refreshReaders();
}

void MainWindow::toggleReaderBlacklist()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }
    const auto result = userService.setReaderBlacklisted(reader->id, !reader->blacklisted);
    if (!result.ok) error(result.message);
    else saveData();
    refreshReaders();
}

void MainWindow::changeReaderPassword()
{
    auto *reader = selectedReader();
    if (!reader) {
        error("请先选择读者。");
        return;
    }
    bool accepted = false;
    const auto value = QInputDialog::getText(
        this, "修改读者密码", "新密码（至少 5 个字符）：",
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto result = userService.changeReaderPassword(reader->id, value);
    if (!result.ok) error(result.message);
    else saveData();
}

void MainWindow::addWorker()
{
    while (std::any_of(readers.cbegin(), readers.cend(),
                       [this](const Reader &reader) {
                           return reader.id == nextWorkerId;
                       })) {
        ++nextWorkerId;
    }
    Library::Worker worker;
    worker.id = nextWorkerId;
    worker.employeeNo = workerNoEdit->text().trimmed();
    worker.name = workerNameEdit->text().trimmed();
    worker.phone = workerPhoneEdit->text().trimmed();
    worker.username = workerUsernameEdit->text().trimmed();
    worker.role = static_cast<Library::WorkerRole>(workerRoleEdit->currentData().toInt());
    const auto result = workerService.createWorker(worker, workerPasswordEdit->text());
    if (!result.ok) {
        error(result.message);
        return;
    }
    ++nextWorkerId;
    saveData();
    workerNoEdit->clear();
    workerNameEdit->clear();
    workerPhoneEdit->clear();
    workerUsernameEdit->clear();
    workerPasswordEdit->clear();
    refreshWorkers();
}

void MainWindow::editWorker()
{
    auto *worker = selectedWorker();
    if (!worker) {
        error("请先选择馆员。");
        return;
    }

    bool accepted = false;
    auto updated = *worker;
    updated.employeeNo = QInputDialog::getText(
        this, "编辑馆员", "工号：", QLineEdit::Normal, worker->employeeNo, &accepted);
    if (!accepted) return;
    updated.name = QInputDialog::getText(
        this, "编辑馆员", "姓名：", QLineEdit::Normal, worker->name, &accepted);
    if (!accepted) return;
    updated.phone = QInputDialog::getText(
        this, "编辑馆员", "电话：", QLineEdit::Normal, worker->phone, &accepted);
    if (!accepted) return;
    updated.username = QInputDialog::getText(
        this, "编辑馆员", "登录账号：", QLineEdit::Normal, worker->username, &accepted);
    if (!accepted) return;

    const QStringList roles = {"馆员", "管理员", "统计员"};
    const int currentRole = worker->role == Library::WorkerRole::Administrator
                                ? 1
                                : worker->role == Library::WorkerRole::Statistician ? 2 : 0;
    const auto role = QInputDialog::getItem(
        this, "编辑馆员", "角色：", roles, currentRole, false, &accepted);
    if (!accepted) return;
    updated.role = role == "管理员" ? Library::WorkerRole::Administrator
                    : role == "统计员" ? Library::WorkerRole::Statistician
                                        : Library::WorkerRole::Librarian;

    const auto result = workerService.saveWorker(updated);
    if (!result.ok) {
        error(result.message);
        return;
    }
    saveData();
    refreshWorkers();
}

void MainWindow::toggleWorkerEnabled()
{
    auto *worker = selectedWorker();
    if (!worker) {
        error("请先选择馆员。");
        return;
    }
    if (worker->id == appContext.session().userId) {
        error("不能停用当前登录的馆员账号。");
        return;
    }
    const auto result = workerService.setWorkerEnabled(worker->id, !worker->enabled);
    if (!result.ok) error(result.message);
    else saveData();
    refreshWorkers();
}

void MainWindow::changeWorkerPassword()
{
    auto *worker = selectedWorker();
    if (!worker) {
        error("请先选择馆员。");
        return;
    }
    bool accepted = false;
    const auto value = QInputDialog::getText(
        this, "修改馆员密码", "新密码（至少 5 个字符）：",
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto result = workerService.changeWorkerPassword(worker->id, value);
    if (!result.ok) error(result.message);
    else saveData();
}
