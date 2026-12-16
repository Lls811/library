#include "include/team3_users/workermanagementpage.h"

#include "include/team3_users/workerservice.h"
#include "../mainwindow_ui.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

WorkerManagementPage::WorkerManagementPage(
    Library::Team3::WorkerService &service, QList<Library::Worker> &workerList,
    const QList<Reader> &readerList, int &nextId, QWidget *parent)
    : QWidget(parent), workerService(service), workers(workerList), readers(readerList),
      nextWorkerId(nextId)
{
    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(QStringLiteral("馆员管理"));
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *searchRow = new QHBoxLayout;
    search = new QLineEdit;
    search->setObjectName(QStringLiteral("workerSearch"));
    search->setClearButtonEnabled(true);
    search->setPlaceholderText(QStringLiteral("按工号、姓名、电话或账号搜索"));
    searchRow->addWidget(search, 1);
    layout->addLayout(searchRow);

    auto *form = new QGridLayout;
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(8);
    employeeNoEdit = new QLineEdit;
    nameEdit = new QLineEdit;
    phoneEdit = new QLineEdit;
    usernameEdit = new QLineEdit;
    passwordEdit = new QLineEdit;
    roleEdit = new QComboBox;
    passwordEdit->setEchoMode(QLineEdit::Password);
    employeeNoEdit->setPlaceholderText(QStringLiteral("工号"));
    nameEdit->setPlaceholderText(QStringLiteral("姓名"));
    phoneEdit->setPlaceholderText(QStringLiteral("电话"));
    usernameEdit->setPlaceholderText(QStringLiteral("登录账号"));
    passwordEdit->setPlaceholderText(QStringLiteral("初始密码"));
    roleEdit->addItem(QStringLiteral("馆员"),
                      static_cast<int>(Library::WorkerRole::Librarian));
    roleEdit->addItem(QStringLiteral("管理员"),
                      static_cast<int>(Library::WorkerRole::Administrator));
    roleEdit->addItem(QStringLiteral("统计员"),
                      static_cast<int>(Library::WorkerRole::Statistician));
    auto *add = MainWindowUi::createButton(QStringLiteral("新增馆员"));
    form->addWidget(employeeNoEdit, 0, 0);
    form->addWidget(nameEdit, 0, 1);
    form->addWidget(phoneEdit, 0, 2);
    form->addWidget(usernameEdit, 1, 0);
    form->addWidget(passwordEdit, 1, 1);
    form->addWidget(roleEdit, 1, 2);
    layout->addLayout(form);

    auto *actions = new QHBoxLayout;
    actions->addWidget(add);
    auto *edit = MainWindowUi::createButton(QStringLiteral("编辑"));
    auto *enabled = MainWindowUi::createButton(QStringLiteral("启用/停用"));
    auto *changePassword = MainWindowUi::createButton(QStringLiteral("修改密码"));
    edit->setEnabled(false);
    enabled->setEnabled(false);
    changePassword->setEnabled(false);
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(changePassword);
    actions->addStretch();
    layout->addLayout(actions);

    table = MainWindowUi::createTable(
        {QStringLiteral("编号"), QStringLiteral("工号"), QStringLiteral("姓名"),
         QStringLiteral("电话"), QStringLiteral("账号"), QStringLiteral("角色"),
         QStringLiteral("状态"), QStringLiteral("最后登录")});
    table->setObjectName(QStringLiteral("workerTable"));
    layout->addWidget(table);

    connect(search, &QLineEdit::textChanged, this, &WorkerManagementPage::refresh);
    connect(add, &QPushButton::clicked, this, &WorkerManagementPage::addWorker);
    connect(edit, &QPushButton::clicked, this, &WorkerManagementPage::editWorker);
    connect(enabled, &QPushButton::clicked, this, &WorkerManagementPage::toggleWorkerEnabled);
    connect(changePassword, &QPushButton::clicked,
            this, &WorkerManagementPage::changeWorkerPassword);
    connect(table, &QTableWidget::itemSelectionChanged, this,
            [this, edit, enabled, changePassword] {
        const bool selected = table->currentRow() >= 0;
        edit->setEnabled(selected);
        enabled->setEnabled(selected);
        changePassword->setEnabled(selected);
    });
    refresh();
}

Library::Worker *WorkerManagementPage::selectedWorker()
{
    if (!table || table->currentRow() < 0 || !table->item(table->currentRow(), 0)) {
        return nullptr;
    }

    const int id = table->item(table->currentRow(), 0)->text().toInt();
    for (auto &worker : workers) {
        if (worker.id == id) {
            return &worker;
        }
    }
    return nullptr;
}

void WorkerManagementPage::refresh()
{
    if (!table) {
        return;
    }
    table->setRowCount(0);
    for (const auto &worker : workerService.searchWorkers(search->text().trimmed())) {
        QString role;
        switch (worker.role) {
        case Library::WorkerRole::Administrator: role = QStringLiteral("管理员"); break;
        case Library::WorkerRole::Statistician: role = QStringLiteral("统计员"); break;
        case Library::WorkerRole::Librarian: role = QStringLiteral("馆员"); break;
        case Library::WorkerRole::Reader: role = QStringLiteral("读者"); break;
        }
        const int row = table->rowCount();
        table->insertRow(row);
        MainWindowUi::setRow(table, row, {
            QString::number(worker.id), worker.employeeNo, worker.name, worker.phone,
            worker.username, role,
            worker.enabled ? QStringLiteral("启用") : QStringLiteral("停用"),
            worker.lastLoginDate.isValid()
                ? worker.lastLoginDate.toString(QStringLiteral("yyyy-MM-dd"))
                : QStringLiteral("从未登录")
        });
    }
}

void WorkerManagementPage::setCurrentUserId(int userId)
{
    currentUserId = userId;
}

void WorkerManagementPage::addWorker()
{
    while (std::any_of(readers.cbegin(), readers.cend(),
                       [this](const Reader &reader) {
                           return reader.id == nextWorkerId;
                       })) {
        ++nextWorkerId;
    }
    Library::Worker worker;
    worker.id = nextWorkerId;
    worker.employeeNo = employeeNoEdit->text().trimmed();
    worker.name = nameEdit->text().trimmed();
    worker.phone = phoneEdit->text().trimmed();
    worker.username = usernameEdit->text().trimmed();
    worker.role = static_cast<Library::WorkerRole>(roleEdit->currentData().toInt());
    const auto result = workerService.createWorker(worker, passwordEdit->text());
    if (!result.ok) {
        emit errorOccurred(result.message);
        return;
    }
    ++nextWorkerId;
    emit dataChanged();
    employeeNoEdit->clear();
    nameEdit->clear();
    phoneEdit->clear();
    usernameEdit->clear();
    passwordEdit->clear();
    refresh();
}

void WorkerManagementPage::editWorker()
{
    auto *worker = selectedWorker();
    if (!worker) {
        emit errorOccurred(QStringLiteral("请先选择馆员。"));
        return;
    }

    bool accepted = false;
    auto updated = *worker;
    updated.employeeNo = QInputDialog::getText(
        this, QStringLiteral("编辑馆员"), QStringLiteral("工号："),
        QLineEdit::Normal, worker->employeeNo, &accepted);
    if (!accepted) return;
    updated.name = QInputDialog::getText(
        this, QStringLiteral("编辑馆员"), QStringLiteral("姓名："),
        QLineEdit::Normal, worker->name, &accepted);
    if (!accepted) return;
    updated.phone = QInputDialog::getText(
        this, QStringLiteral("编辑馆员"), QStringLiteral("电话："),
        QLineEdit::Normal, worker->phone, &accepted);
    if (!accepted) return;
    updated.username = QInputDialog::getText(
        this, QStringLiteral("编辑馆员"), QStringLiteral("登录账号："),
        QLineEdit::Normal, worker->username, &accepted);
    if (!accepted) return;

    const QStringList roles = {
        QStringLiteral("馆员"), QStringLiteral("管理员"), QStringLiteral("统计员")
    };
    const int currentRole = worker->role == Library::WorkerRole::Administrator
                                ? 1
                                : worker->role == Library::WorkerRole::Statistician ? 2 : 0;
    const auto role = QInputDialog::getItem(
        this, QStringLiteral("编辑馆员"), QStringLiteral("角色："),
        roles, currentRole, false, &accepted);
    if (!accepted) return;
    updated.role = role == QStringLiteral("管理员") ? Library::WorkerRole::Administrator
                    : role == QStringLiteral("统计员") ? Library::WorkerRole::Statistician
                                                      : Library::WorkerRole::Librarian;

    const auto result = workerService.saveWorker(updated);
    if (!result.ok) {
        emit errorOccurred(result.message);
        return;
    }
    emit dataChanged();
    refresh();
}

void WorkerManagementPage::toggleWorkerEnabled()
{
    auto *worker = selectedWorker();
    if (!worker) {
        emit errorOccurred(QStringLiteral("请先选择馆员。"));
        return;
    }
    if (worker->id == currentUserId) {
        emit errorOccurred(QStringLiteral("不能停用当前登录的馆员账号。"));
        return;
    }
    const auto result = workerService.setWorkerEnabled(worker->id, !worker->enabled);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
    refresh();
}

void WorkerManagementPage::changeWorkerPassword()
{
    auto *worker = selectedWorker();
    if (!worker) {
        emit errorOccurred(QStringLiteral("请先选择馆员。"));
        return;
    }
    bool accepted = false;
    const auto value = QInputDialog::getText(
        this, QStringLiteral("修改馆员密码"),
        QStringLiteral("新密码（至少 5 个字符）："),
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto result = workerService.changeWorkerPassword(worker->id, value);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
}
