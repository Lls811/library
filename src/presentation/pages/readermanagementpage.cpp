#include "presentation/pages/readermanagementpage.h"

#include "application/contracts/PresentationContracts.h"
#include "presentation/widgets/mainwindow_ui.h"
#include "presentation/widgets/tablekit.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

ReaderManagementPage::ReaderManagementPage(
    Library::Application::IUserFacade &service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), userService(service)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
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

    auto *add = MainWindowUi::createButton(QStringLiteral("新增"), QStringLiteral("primary"));
    auto *edit = MainWindowUi::createButton(QStringLiteral("编辑"));
    auto *enabled = MainWindowUi::createButton(QStringLiteral("启用/停用"));
    blacklistButton = MainWindowUi::createButton(QStringLiteral("加入黑名单"));
    blacklistButton->setObjectName(QStringLiteral("readerBlacklistButton"));
    auto *changePassword = MainWindowUi::createButton(QStringLiteral("修改密码"), QStringLiteral("danger"));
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
    blacklistButton->setEnabled(false);
    changePassword->setEnabled(false);
    actions->addWidget(edit);
    actions->addWidget(enabled);
    actions->addWidget(blacklistButton);
    actions->addWidget(changePassword);
    actions->addStretch();
    layout->addLayout(actions);

    table = MainWindowUi::createTable(
        {QStringLiteral("编号"), QStringLiteral("姓名"), QStringLiteral("类别"),
         QStringLiteral("电话"), QStringLiteral("账号"), QStringLiteral("状态"),
         QStringLiteral("黑名单"), QStringLiteral("最后登录")});
    table->setObjectName(QStringLiteral("readerTable"));
    layout->addWidget(table, 1);
    Library::Presentation::TableKit::attachPager(
        layout, table, 20,
        QStringLiteral("没有符合条件的读者，试试调整搜索关键词。"));

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("uiNoticeBar"));
    statusLabel->hide();
    layout->addWidget(statusLabel);

    connect(search, &QLineEdit::textChanged, this, &ReaderManagementPage::refresh);
    connect(add, &QPushButton::clicked, this, &ReaderManagementPage::addReader);
    connect(edit, &QPushButton::clicked, this, &ReaderManagementPage::editReader);
    connect(enabled, &QPushButton::clicked,
            this, &ReaderManagementPage::toggleReaderEnabled);
    connect(blacklistButton, &QPushButton::clicked,
            this, &ReaderManagementPage::toggleReaderBlacklist);
    connect(changePassword, &QPushButton::clicked,
            this, &ReaderManagementPage::changeReaderPassword);
    connect(table, &QTableWidget::itemSelectionChanged, this,
            [this, edit, enabled, changePassword] {
        const bool selected = table->currentRow() >= 0;
        edit->setEnabled(selected);
        enabled->setEnabled(selected);
        blacklistButton->setEnabled(selected);
        changePassword->setEnabled(selected);
        syncBlacklistButton();
    });
    if (loadOnCreate) refresh();
}

std::optional<Reader> ReaderManagementPage::selectedReader()
{
    if (!table || table->currentRow() < 0 || !table->item(table->currentRow(), 0)) {
        return std::nullopt;
    }
    return userService.findReader(table->item(table->currentRow(), 0)->text().toInt());
}

void ReaderManagementPage::syncBlacklistButton()
{
    if (!blacklistButton) return;
    const auto reader = selectedReader();
    blacklistButton->setText(reader && reader->blacklisted
                                 ? QStringLiteral("移出黑名单")
                                 : QStringLiteral("加入黑名单"));
    blacklistButton->setToolTip(reader && reader->blacklisted
                                    ? QStringLiteral("恢复该读者的借阅与预约权限")
                                    : QStringLiteral("加入黑名单后该读者将无法借阅、预约或续借"));
}

void ReaderManagementPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void ReaderManagementPage::refresh()
{
    if (!table) {
        return;
    }
    table->setRowCount(0);
    const auto readers = userService.allReaders(search->text().trimmed());
    if (!readers.ok) {
        Library::Presentation::TableKit::notice(statusLabel, QStringLiteral("err"),
            readers.message + QStringLiteral("  ·  修改搜索关键词可重试"));
        emit errorOccurred(readers.message);
        return;
    }
    Library::Presentation::TableKit::notice(statusLabel, QStringLiteral("info"), QString());
    for (const auto &reader : readers.items) {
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
        Library::Presentation::TableKit::setBadge(
            table, row, 5,
            reader.enabled ? Library::Presentation::StatusBadge::Tone::Ok
                           : Library::Presentation::StatusBadge::Tone::Gray,
            reader.enabled ? QStringLiteral("启用") : QStringLiteral("停用"));
        Library::Presentation::TableKit::setBadge(
            table, row, 6,
            reader.blacklisted ? Library::Presentation::StatusBadge::Tone::Err
                               : Library::Presentation::StatusBadge::Tone::Gray,
            reader.blacklisted ? QStringLiteral("是") : QStringLiteral("否"));
    }
    Library::Presentation::TableKit::sync(table);
    // 远端同步或本页刷新后，按最新状态恢复按钮文案，避免操作方向与显示相反。
    syncBlacklistButton();
}

void ReaderManagementPage::addReader()
{
    Reader reader;
    reader.name = nameEdit->text().trimmed();
    reader.type = typeEdit->text().trimmed().isEmpty()
                      ? QStringLiteral("本科生") : typeEdit->text().trimmed();
    reader.phone = phoneEdit->text().trimmed();
    reader.username = usernameEdit->text().trimmed();
    const auto result = userService.createReader(session, reader, passwordEdit->text());
    if (!result.ok) {
        emit errorOccurred(result.message);
        return;
    }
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
    auto reader = selectedReader();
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

    const auto result = userService.saveReader(session, updated);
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
    auto reader = selectedReader();
    if (!reader) {
        emit errorOccurred(QStringLiteral("请先选择读者。"));
        return;
    }
    const auto result = userService.setReaderEnabled(session, reader->id, !reader->enabled);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
    refresh();
}

void ReaderManagementPage::toggleReaderBlacklist()
{
    auto reader = selectedReader();
    if (!reader) {
        emit errorOccurred(QStringLiteral("请先选择读者。"));
        return;
    }
    const auto result = userService.setReaderBlacklisted(session, reader->id, !reader->blacklisted);
    if (!result.ok) {
        Library::Presentation::TableKit::notice(statusLabel, QStringLiteral("err"), result.message);
        emit errorOccurred(result.message);
    } else {
        Library::Presentation::TableKit::notice(statusLabel, QStringLiteral("ok"), result.message);
        // 借阅页读者下拉框、人员管理黑名单面板与首页概览同步刷新。
        emit dataChanged();
        emit loansChanged();
    }
    refresh();
}

void ReaderManagementPage::changeReaderPassword()
{
    auto reader = selectedReader();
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
    const auto result = userService.changeReaderPassword(session, reader->id, value);
    if (!result.ok) {
        emit errorOccurred(result.message);
    } else {
        emit dataChanged();
    }
}
