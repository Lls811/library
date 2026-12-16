#include "include/team3_users/readermanagementpage.h"

#include "include/team3_users/userservice.h"
#include "../mainwindow_ui.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

ReaderManagementPage::ReaderManagementPage(
    Library::Team3::UserService &service, QList<Reader> &readerList,
    const QList<Library::Worker> &workerList, int &nextId, QWidget *parent)
    : QWidget(parent), userService(service), readers(readerList), workers(workerList),
      nextReaderId(nextId)
{
    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(QStringLiteral("读者管理"));
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    auto *searchRow = new QHBoxLayout;
    search = new QLineEdit;
    search->setObjectName(QStringLiteral("readerSearch"));
    search->setClearButtonEnabled(true);
    search->setPlaceholderText(QStringLiteral("按姓名、类别、电话或账号搜索"));
    searchRow->addWidget(search, 1);
    layout->addLayout(searchRow);

    auto *form = new QGridLayout;
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(8);
    nameEdit = new QLineEdit;
    typeEdit = new QLineEdit;
    phoneEdit = new QLineEdit;
    usernameEdit = new QLineEdit;
    passwordEdit = new QLineEdit;
    passwordEdit->setEchoMode(QLineEdit::Password);
    nameEdit->setPlaceholderText(QStringLiteral("姓名"));
    typeEdit->setPlaceholderText(QStringLiteral("类别"));
    phoneEdit->setPlaceholderText(QStringLiteral("电话"));
    usernameEdit->setPlaceholderText(QStringLiteral("登录账号"));
    passwordEdit->setPlaceholderText(QStringLiteral("初始密码"));

    auto *add = MainWindowUi::createButton(QStringLiteral("新增"));
    auto *edit = MainWindowUi::createButton(QStringLiteral("编辑"));
    auto *enabled = MainWindowUi::createButton(QStringLiteral("启用/停用"));
    auto *blacklist = MainWindowUi::createButton(QStringLiteral("黑名单"));
    auto *changePassword = MainWindowUi::createButton(QStringLiteral("修改密码"));
    form->addWidget(nameEdit, 0, 0);
    form->addWidget(typeEdit, 0, 1);
    form->addWidget(phoneEdit, 0, 2);
    form->addWidget(usernameEdit, 1, 0, 1, 2);
    form->addWidget(passwordEdit, 1, 2);
    layout->addLayout(form);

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
    layout->addLayout(actions);

    table = MainWindowUi::createTable(
        {QStringLiteral("编号"), QStringLiteral("姓名"), QStringLiteral("类别"),
         QStringLiteral("电话"), QStringLiteral("账号"), QStringLiteral("状态"),
         QStringLiteral("黑名单"), QStringLiteral("最后登录")});
    table->setObjectName(QStringLiteral("readerTable"));
    layout->addWidget(table);

    connect(search, &QLineEdit::textChanged, this, &ReaderManagementPage::refresh);
    connect(add, &QPushButton::clicked, this, &ReaderManagementPage::addReader);
    connect(edit, &QPushButton::clicked, this, &ReaderManagementPage::editReader);
    connect(enabled, &QPushButton::clicked,
            this, &ReaderManagementPage::toggleReaderEnabled);
    connect(blacklist, &QPushButton::clicked,
            this, &ReaderManagementPage::toggleReaderBlacklist);
    connect(changePassword, &QPushButton::clicked,
            this, &ReaderManagementPage::changeReaderPassword);
    connect(table, &QTableWidget::itemSelectionChanged, this,
            [this, edit, enabled, blacklist, changePassword] {
        const bool selected = table->currentRow() >= 0;
        edit->setEnabled(selected);
        enabled->setEnabled(selected);
        blacklist->setEnabled(selected);
        changePassword->setEnabled(selected);
    });
    refresh();
}

Reader *ReaderManagementPage::selectedReader()
{
    if (!table || table->currentRow() < 0 || !table->item(table->currentRow(), 0)) {
        return nullptr;
    }

    const int id = table->item(table->currentRow(), 0)->text().toInt();
    for (auto &reader : readers) {
        if (reader.id == id) {
            return &reader;
        }
    }
    return nullptr;
}

void ReaderManagementPage::refresh()
{
    if (!table) {
        return;
    }
    table->setRowCount(0);
    for (const auto &reader : userService.searchReaders(search->text().trimmed())) {
        const int row = table->rowCount();
        table->insertRow(row);
        MainWindowUi::setRow(table, row, {
            QString::number(reader.id), reader.name, reader.type, reader.phone,
            reader.username, reader.enabled ? QStringLiteral("启用") : QStringLiteral("停用"),
            reader.blacklisted ? QStringLiteral("是") : QStringLiteral("否"),
            reader.lastLogin.isValid()
                ? reader.lastLogin.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                : QStringLiteral("从未登录")
        });
    }
}

void ReaderManagementPage::addReader()
{
    while (std::any_of(workers.cbegin(), workers.cend(),
                       [this](const Library::Worker &worker) {
                           return worker.id == nextReaderId;
                       })) {
        ++nextReaderId;
    }
    Reader reader;
    reader.id = nextReaderId;
    reader.name = nameEdit->text().trimmed();
    reader.type = typeEdit->text().trimmed().isEmpty()
                      ? QStringLiteral("本科生") : typeEdit->text().trimmed();
    reader.phone = phoneEdit->text().trimmed();
    reader.username = usernameEdit->text().trimmed();
    const auto result = userService.createReader(reader, passwordEdit->text());
    if (!result.ok) {
        emit errorOccurred(result.message);
        return;
    }
    ++nextReaderId;
    emit dataChanged();

    nameEdit->clear();
    typeEdit->clear();
    phoneEdit->clear();
    usernameEdit->clear();
    passwordEdit->clear();
    refresh();
}

void ReaderManagementPage::editReader()
{
    auto *reader = selectedReader();
    if (!reader) {
        emit errorOccurred(QStringLiteral("请先选择读者。"));
        return;
    }

    bool accepted = false;
    Reader updated = *reader;
    updated.name = QInputDialog::getText(
        this, QStringLiteral("编辑读者"), QStringLiteral("姓名："),
        QLineEdit::Normal, reader->name, &accepted);
    if (!accepted) return;
    updated.type = QInputDialog::getText(
        this, QStringLiteral("编辑读者"), QStringLiteral("类别："),
        QLineEdit::Normal, reader->type, &accepted);
    if (!accepted) return;
    updated.phone = QInputDialog::getText(
        this, QStringLiteral("编辑读者"), QStringLiteral("电话："),
        QLineEdit::Normal, reader->phone, &accepted);
    if (!accepted) return;
    updated.username = QInputDialog::getText(
        this, QStringLiteral("编辑读者"), QStringLiteral("登录账号："),
        QLineEdit::Normal, reader->username, &accepted);
    if (!accepted) return;

    const auto result = userService.saveReader(updated);
    if (!result.ok) {
        emit errorOccurred(result.message);
        return;
    }
    emit dataChanged();
    emit loansChanged();
    refresh();
}

void ReaderManagementPage::toggleReaderEnabled()
{
    auto *reader = selectedReader();
    if (!reader) {
        emit errorOccurred(QStringLiteral("请先选择读者。"));
        return;
    }
    const auto result = userService.setReaderEnabled(reader->id, !reader->enabled);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
    refresh();
}

void ReaderManagementPage::toggleReaderBlacklist()
{
    auto *reader = selectedReader();
    if (!reader) {
        emit errorOccurred(QStringLiteral("请先选择读者。"));
        return;
    }
    const auto result = userService.setReaderBlacklisted(reader->id, !reader->blacklisted);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
    refresh();
}

void ReaderManagementPage::changeReaderPassword()
{
    auto *reader = selectedReader();
    if (!reader) {
        emit errorOccurred(QStringLiteral("请先选择读者。"));
        return;
    }
    bool accepted = false;
    const auto value = QInputDialog::getText(
        this, QStringLiteral("修改读者密码"),
        QStringLiteral("新密码（至少 5 个字符）："),
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    const auto result = userService.changeReaderPassword(reader->id, value);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
}
