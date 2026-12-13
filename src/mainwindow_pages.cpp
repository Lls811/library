#include "mainwindow.h"
#include <QGridLayout>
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

QWidget *MainWindow::readersPage() {
    auto *p = new QWidget;
    auto *v = new QVBoxLayout(p);
    v->setContentsMargins(20, 18, 20, 18);
    v->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("读者管理"));
    title->setObjectName(QStringLiteral("pageTitle"));
    v->addWidget(title);

    auto *subtitle = new QLabel(QStringLiteral("维护读者资料、账号状态和黑名单；新增或编辑在下方表单中完成。"));
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    v->addWidget(subtitle);

    auto *searchRow = new QHBoxLayout;
    readerSearch = new QLineEdit;
    readerSearch->setClearButtonEnabled(true);
    readerSearch->setPlaceholderText("按姓名、类别、电话或账号搜索");
    searchRow->addWidget(readerSearch, 1);
    v->addLayout(searchRow);

    readerTable = MainWindowUi::createTable(
        {"编号", "姓名", "类别", "电话", "账号", "状态", "黑名单", "最后登录"});
    v->addWidget(readerTable, 1);

    readerEmptyHint = new QLabel(QStringLiteral("暂无读者，使用下方「新增 / 编辑读者」添加第一位读者。"));
    readerEmptyHint->setObjectName(QStringLiteral("emptyHint"));
    readerEmptyHint->setAlignment(Qt::AlignCenter);
    readerEmptyHint->hide();
    v->addWidget(readerEmptyHint);

    auto *formBox = new QGroupBox(QStringLiteral("新增 / 编辑读者"));
    auto *formRoot = new QVBoxLayout(formBox);
    formRoot->setSpacing(10);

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
    readerTypeEdit->setPlaceholderText("类别（默认本科生）");
    readerPhoneEdit->setPlaceholderText("电话");
    readerUsernameEdit->setPlaceholderText("登录账号");
    readerPasswordEdit->setPlaceholderText("初始密码（至少 5 位）");
    form->addWidget(readerNameEdit, 0, 0);
    form->addWidget(readerTypeEdit, 0, 1);
    form->addWidget(readerPhoneEdit, 0, 2);
    form->addWidget(readerUsernameEdit, 1, 0, 1, 2);
    form->addWidget(readerPasswordEdit, 1, 2);
    formRoot->addLayout(form);

    auto *actions = new QHBoxLayout;
    auto *add = MainWindowUi::createButton("新增读者");
    add->setObjectName(QStringLiteral("primaryButton"));
    add->setToolTip("使用上方表单创建读者账号");
    auto *edit = MainWindowUi::createButton("保存修改");
    edit->setEnabled(false);
    auto *enabled = MainWindowUi::createButton("启用/停用");
    enabled->setEnabled(false);
    auto *blacklist = MainWindowUi::createButton("黑名单");
    blacklist->setEnabled(false);
    auto *changePassword = MainWindowUi::createButton("修改密码");
    changePassword->setEnabled(false);
    actions->addWidget(add);
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(blacklist);
    actions->addWidget(changePassword);
    actions->addStretch();
    formRoot->addLayout(actions);
    v->addWidget(formBox);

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
    v->setContentsMargins(20, 18, 20, 18);
    v->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("馆员管理"));
    title->setObjectName(QStringLiteral("pageTitle"));
    v->addWidget(title);

    auto *subtitle = new QLabel(QStringLiteral("维护馆员账号、角色与权限；新增或编辑在下方表单中完成。"));
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    v->addWidget(subtitle);

    auto *searchRow = new QHBoxLayout;
    workerSearch = new QLineEdit;
    workerSearch->setClearButtonEnabled(true);
    workerSearch->setPlaceholderText("按工号、姓名、电话或账号搜索");
    searchRow->addWidget(workerSearch, 1);
    v->addLayout(searchRow);

    workerTable = MainWindowUi::createTable(
        {"编号", "工号", "姓名", "电话", "账号", "角色", "状态", "最后登录"});
    v->addWidget(workerTable, 1);

    workerEmptyHint = new QLabel(QStringLiteral("暂无馆员，使用下方「新增 / 编辑馆员」添加账号。"));
    workerEmptyHint->setObjectName(QStringLiteral("emptyHint"));
    workerEmptyHint->setAlignment(Qt::AlignCenter);
    workerEmptyHint->hide();
    v->addWidget(workerEmptyHint);

    auto *formBox = new QGroupBox(QStringLiteral("新增 / 编辑馆员"));
    auto *formRoot = new QVBoxLayout(formBox);
    formRoot->setSpacing(10);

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
    workerPasswordEdit->setPlaceholderText("初始密码（至少 5 位）");
    workerRoleEdit->addItem("馆员", static_cast<int>(Library::WorkerRole::Librarian));
    workerRoleEdit->addItem("管理员", static_cast<int>(Library::WorkerRole::Administrator));
    workerRoleEdit->addItem("统计员", static_cast<int>(Library::WorkerRole::Statistician));
    form->addWidget(workerNoEdit, 0, 0);
    form->addWidget(workerNameEdit, 0, 1);
    form->addWidget(workerPhoneEdit, 0, 2);
    form->addWidget(workerUsernameEdit, 1, 0);
    form->addWidget(workerPasswordEdit, 1, 1);
    form->addWidget(workerRoleEdit, 1, 2);
    formRoot->addLayout(form);

    auto *actions = new QHBoxLayout;
    auto *add = MainWindowUi::createButton("新增馆员");
    add->setObjectName(QStringLiteral("primaryButton"));
    add->setToolTip("使用上方表单创建馆员账号");
    auto *edit = MainWindowUi::createButton("保存修改");
    edit->setEnabled(false);
    auto *enabled = MainWindowUi::createButton("启用/停用");
    enabled->setEnabled(false);
    auto *changePassword = MainWindowUi::createButton("修改密码");
    changePassword->setEnabled(false);
    actions->addWidget(add);
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(changePassword);
    actions->addStretch();
    formRoot->addLayout(actions);
    v->addWidget(formBox);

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
