#include "mainwindow.h"
#include <QFormLayout>
#include <QGroupBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include "mainwindow_ui.h"
#include "mainwindow_ui.h"

QWidget *MainWindow::readersPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *searchRow = new QHBoxLayout;
    readerSearch = new QLineEdit;
    readerSearch->setPlaceholderText("按姓名、类别、电话或账号搜索");
    auto *query = MainWindowUi::createButton("查询");
    searchRow->addWidget(readerSearch, 1);
    searchRow->addWidget(query);
    v->addLayout(searchRow);

    auto *h = new QHBoxLayout;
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
    h->addWidget(readerNameEdit); h->addWidget(readerTypeEdit);
    h->addWidget(readerPhoneEdit); h->addWidget(readerUsernameEdit);
    h->addWidget(readerPasswordEdit);
    h->addWidget(add); h->addWidget(edit);
    v->addLayout(h);

    auto *actions = new QHBoxLayout;
    actions->addWidget(enabled);
    actions->addWidget(blacklist);
    actions->addWidget(changePassword);
    actions->addStretch();
    v->addLayout(actions);

    readerTable = MainWindowUi::createTable(
        {"编号", "姓名", "类别", "电话", "账号", "状态", "黑名单", "最后登录"});
    v->addWidget(readerTable);
    connect(add, &QPushButton::clicked, this, &MainWindow::addReader);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editReader);
    connect(query, &QPushButton::clicked, this, &MainWindow::refreshReaders);
    connect(readerSearch, &QLineEdit::returnPressed, this, &MainWindow::refreshReaders);
    connect(enabled, &QPushButton::clicked, this, &MainWindow::toggleReaderEnabled);
    connect(blacklist, &QPushButton::clicked, this, &MainWindow::toggleReaderBlacklist);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeReaderPassword);
    refreshReaders();
    return p;
}

QWidget *MainWindow::workersPage()
{
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *searchRow = new QHBoxLayout;
    workerSearch = new QLineEdit;
    workerSearch->setPlaceholderText("按工号、姓名、电话或账号搜索");
    auto *query = MainWindowUi::createButton("查询");
    searchRow->addWidget(workerSearch, 1);
    searchRow->addWidget(query);
    v->addLayout(searchRow);

    auto *form = new QHBoxLayout;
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
    form->addWidget(workerNoEdit);
    form->addWidget(workerNameEdit);
    form->addWidget(workerPhoneEdit);
    form->addWidget(workerUsernameEdit);
    form->addWidget(workerPasswordEdit);
    form->addWidget(workerRoleEdit);
    form->addWidget(add);
    v->addLayout(form);

    auto *actions = new QHBoxLayout;
    auto *edit = MainWindowUi::createButton("编辑");
    auto *enabled = MainWindowUi::createButton("启用/停用");
    auto *changePassword = MainWindowUi::createButton("修改密码");
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(changePassword);
    actions->addStretch();
    v->addLayout(actions);

    workerTable = MainWindowUi::createTable(
        {"编号", "工号", "姓名", "电话", "账号", "角色", "状态", "最后登录"});
    v->addWidget(workerTable);
    connect(query, &QPushButton::clicked, this, &MainWindow::refreshWorkers);
    connect(workerSearch, &QLineEdit::returnPressed, this, &MainWindow::refreshWorkers);
    connect(add, &QPushButton::clicked, this, &MainWindow::addWorker);
    connect(edit, &QPushButton::clicked, this, &MainWindow::editWorker);
    connect(enabled, &QPushButton::clicked, this, &MainWindow::toggleWorkerEnabled);
    connect(changePassword, &QPushButton::clicked, this, &MainWindow::changeWorkerPassword);
    refreshWorkers();
    return p;
}

QWidget *MainWindow::loansPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    auto *h = new QHBoxLayout;
    borrowReader = new QLineEdit;
    borrowBookEdit = new QLineEdit;
    borrowReader->setPlaceholderText("读者编号");
    borrowBookEdit->setPlaceholderText("图书编号");

    auto *borrow = MainWindowUi::createButton("借书");
    auto *returnButton = MainWindowUi::createButton("还书");
    auto *refresh = MainWindowUi::createButton("刷新");
    h->addWidget(borrowReader); h->addWidget(borrowBookEdit);
    h->addWidget(borrow); h->addWidget(returnButton); h->addWidget(refresh);
    h->addStretch();
    v->addLayout(h);

    loanTable = MainWindowUi::createTable({"读者", "图书", "借书日期", "应还日期", "状态"});
    v->addWidget(loanTable);
    connect(borrow, &QPushButton::clicked, this, &MainWindow::borrowBook);
    connect(returnButton, &QPushButton::clicked, this, &MainWindow::returnBook);
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshLoans);
    refreshLoans();
    return p;
}
