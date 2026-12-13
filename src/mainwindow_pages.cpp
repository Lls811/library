#include "mainwindow.h"
#include <QGridLayout>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include "mainwindow_ui.h"

QWidget *MainWindow::readersPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *title = new QLabel(QStringLiteral("读者管理"));
    title->setObjectName(QStringLiteral("pageTitle"));
    v->addWidget(title);

    auto *searchRow = new QHBoxLayout;
    readerSearch = new QLineEdit;
    readerSearch->setClearButtonEnabled(true);
    readerSearch->setPlaceholderText("按姓名、类别、电话或账号搜索");
    searchRow->addWidget(readerSearch, 1);
    v->addLayout(searchRow);

    auto *form = new QGridLayout;
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(8);
    readerNameEdit = new QLineEdit;
    readerTypeEdit = new QLineEdit;
    readerPhoneEdit = new QLineEdit;
    readerUsernameEdit = new QLineEdit;
    readerPasswordEdit = new QLineEdit;
    readerPasswordEdit->setEchoMode(QLineEdit::Password);
    readerNameEdit->setPlaceholderText("姓名");
    readerTypeEdit->setPlaceholderText("类别");
    readerPhoneEdit->setPlaceholderText("电话");
    readerUsernameEdit->setPlaceholderText("登录账号");
    readerPasswordEdit->setPlaceholderText("初始密码");

    auto *add = MainWindowUi::createButton("新增");
    auto *edit = MainWindowUi::createButton("编辑");
    auto *enabled = MainWindowUi::createButton("启用/停用");
    auto *blacklist = MainWindowUi::createButton("黑名单");
    auto *changePassword = MainWindowUi::createButton("修改密码");
    form->addWidget(readerNameEdit, 0, 0);
    form->addWidget(readerTypeEdit, 0, 1);
    form->addWidget(readerPhoneEdit, 0, 2);
    form->addWidget(readerUsernameEdit, 1, 0, 1, 2);
    form->addWidget(readerPasswordEdit, 1, 2);
    v->addLayout(form);

    auto *actions = new QHBoxLayout;
    actions->addWidget(add);
    edit->setEnabled(false);
    enabled->setEnabled(false);
    blacklist->setEnabled(false);
    changePassword->setEnabled(false);
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(blacklist);
    actions->addWidget(changePassword);
    actions->addStretch();
    v->addLayout(actions);

    readerTable = MainWindowUi::createTable(
        {"编号", "姓名", "类别", "电话", "账号", "状态", "黑名单", "最后登录"});
    v->addWidget(readerTable);
    connect(readerSearch, &QLineEdit::textChanged, this, &MainWindow::refreshReaders);
    connect(add, &QPushButton::clicked, this, &MainWindow::addReader);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editReader);
    connect(enabled, &QPushButton::clicked, this, &MainWindow::toggleReaderEnabled);
    connect(blacklist, &QPushButton::clicked, this, &MainWindow::toggleReaderBlacklist);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeReaderPassword);
    connect(readerTable, &QTableWidget::itemSelectionChanged, this, [this, edit, enabled,
                                                                     blacklist, changePassword] {
        const bool selected = readerTable->currentRow() >= 0;
        edit->setEnabled(selected);
        enabled->setEnabled(selected);
        blacklist->setEnabled(selected);
        changePassword->setEnabled(selected);
    });
    refreshReaders();
    return p;
}

QWidget *MainWindow::workersPage()
{
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *title = new QLabel(QStringLiteral("馆员管理"));
    title->setObjectName(QStringLiteral("pageTitle"));
    v->addWidget(title);

    auto *searchRow = new QHBoxLayout;
    workerSearch = new QLineEdit;
    workerSearch->setClearButtonEnabled(true);
    workerSearch->setPlaceholderText("按工号、姓名、电话或账号搜索");
    searchRow->addWidget(workerSearch, 1);
    v->addLayout(searchRow);

    auto *form = new QGridLayout;
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(8);
    workerNoEdit = new QLineEdit;
    workerNameEdit = new QLineEdit;
    workerPhoneEdit = new QLineEdit;
    workerUsernameEdit = new QLineEdit;
    workerPasswordEdit = new QLineEdit;
    workerRoleEdit = new QComboBox;
    workerPasswordEdit->setEchoMode(QLineEdit::Password);
    workerNoEdit->setPlaceholderText("工号");
    workerNameEdit->setPlaceholderText("姓名");
    workerPhoneEdit->setPlaceholderText("电话");
    workerUsernameEdit->setPlaceholderText("登录账号");
    workerPasswordEdit->setPlaceholderText("初始密码");
    workerRoleEdit->addItem("馆员", static_cast<int>(Library::WorkerRole::Librarian));
    workerRoleEdit->addItem("管理员", static_cast<int>(Library::WorkerRole::Administrator));
    workerRoleEdit->addItem("统计员", static_cast<int>(Library::WorkerRole::Statistician));
    auto *add = MainWindowUi::createButton("新增馆员");
    form->addWidget(workerNoEdit, 0, 0);
    form->addWidget(workerNameEdit, 0, 1);
    form->addWidget(workerPhoneEdit, 0, 2);
    form->addWidget(workerUsernameEdit, 1, 0);
    form->addWidget(workerPasswordEdit, 1, 1);
    form->addWidget(workerRoleEdit, 1, 2);
    v->addLayout(form);

    auto *actions = new QHBoxLayout;
    actions->addWidget(add);
    auto *edit = MainWindowUi::createButton("编辑");
    auto *enabled = MainWindowUi::createButton("启用/停用");
    auto *changePassword = MainWindowUi::createButton("修改密码");
    edit->setEnabled(false);
    enabled->setEnabled(false);
    changePassword->setEnabled(false);
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(changePassword);
    actions->addStretch();
    v->addLayout(actions);

    workerTable = MainWindowUi::createTable(
        {"编号", "工号", "姓名", "电话", "账号", "角色", "状态", "最后登录"});
    v->addWidget(workerTable);
    connect(workerSearch, &QLineEdit::textChanged, this, &MainWindow::refreshWorkers);
    connect(add, &QPushButton::clicked, this, &MainWindow::addWorker);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editWorker);
    connect(enabled, &QPushButton::clicked, this, &MainWindow::toggleWorkerEnabled);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeWorkerPassword);
    connect(workerTable, &QTableWidget::itemSelectionChanged, this, [this, edit, enabled,
                                                                     changePassword] {
        const bool selected = workerTable->currentRow() >= 0;
        edit->setEnabled(selected);
        enabled->setEnabled(selected);
        changePassword->setEnabled(selected);
    });
    refreshWorkers();
    return p;
}
