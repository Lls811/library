#include "presentation/pages/workermanagementpage.h"

#include "presentation/widgets/confirmdialog.h"
#include "presentation/widgets/tablekit.h"
#include "presentation/style/styletokens.h"

#include <QBrush>
#include <QCursor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

using Library::OperationResult;
using Library::PageRequest;
using Library::Worker;
using Library::WorkerRole;
using Library::Application::WorkerQuery;

namespace {

QPushButton *makeButton(const QString &text, const QString &kind = {})
{
    auto *button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    if (!kind.isEmpty()) button->setProperty("kind", kind);
    return button;
}

} // namespace

WorkerManagementPage::WorkerManagementPage(
    Library::Application::IUserFacade &service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), workerService(service)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    // 第一行：搜索与筛选，交互形式与图书管理页保持一致。
    auto *filters = new QHBoxLayout;
    searchEdit = new QLineEdit;
    searchEdit->setObjectName(QStringLiteral("workerSearch"));
    searchEdit->setPlaceholderText(QStringLiteral("按工号、姓名、电话或账号搜索"));
    searchEdit->setClearButtonEnabled(true);

    roleFilter = new QComboBox;
    roleFilter->setObjectName(QStringLiteral("workerRoleFilter"));
    roleFilter->setMinimumWidth(130);
    roleFilter->addItem(QStringLiteral("全部角色"), -1);
    roleFilter->addItem(QStringLiteral("馆员"), static_cast<int>(WorkerRole::Librarian));
    roleFilter->addItem(QStringLiteral("管理员"), static_cast<int>(WorkerRole::Administrator));

    statusFilter = new QComboBox;
    statusFilter->setObjectName(QStringLiteral("workerStatusFilter"));
    statusFilter->setMinimumWidth(120);
    statusFilter->addItem(QStringLiteral("全部状态"), 0);
    statusFilter->addItem(QStringLiteral("启用"), 1);
    statusFilter->addItem(QStringLiteral("停用"), 2);

    auto *queryButton = makeButton(QStringLiteral("查询"));
    auto *refreshButton = makeButton(QStringLiteral("刷新"), QStringLiteral("ghost"));

    filters->addWidget(new QLabel(QStringLiteral("搜索")));
    filters->addWidget(searchEdit, 1);
    filters->addWidget(roleFilter);
    filters->addWidget(statusFilter);
    filters->addWidget(queryButton);
    filters->addWidget(refreshButton);
    layout->addLayout(filters);

    // 第二行：人员汇总和写操作按钮。
    auto *actions = new QHBoxLayout;
    summaryLabel = new QLabel;
    summaryLabel->setObjectName(QStringLiteral("uiMuted"));

    addButton = makeButton(QStringLiteral("新增人员"), QStringLiteral("primary"));
    addButton->setObjectName(QStringLiteral("workerAddButton"));
    editButton = makeButton(QStringLiteral("编辑"));
    editButton->setObjectName(QStringLiteral("workerEditButton"));
    enableButton = makeButton(QStringLiteral("启用"));
    enableButton->setObjectName(QStringLiteral("workerEnableButton"));
    disableButton = makeButton(QStringLiteral("停用"), QStringLiteral("danger"));
    disableButton->setObjectName(QStringLiteral("workerDisableButton"));
    passwordButton = makeButton(QStringLiteral("修改密码"), QStringLiteral("secondary"));
    passwordButton->setObjectName(QStringLiteral("workerPasswordButton"));

    actions->addWidget(summaryLabel);
    actions->addStretch();
    actions->addWidget(addButton);
    actions->addWidget(editButton);
    actions->addWidget(enableButton);
    actions->addWidget(disableButton);
    actions->addWidget(passwordButton);
    layout->addLayout(actions);

    // 主体：左侧人员表格，右侧人员详情面板。
    table = new QTableWidget;
    table->setObjectName(QStringLiteral("workerTable"));
    table->setColumnCount(8);
    table->setHorizontalHeaderLabels({QStringLiteral("编号"), QStringLiteral("工号"),
                                      QStringLiteral("姓名"), QStringLiteral("电话"),
                                      QStringLiteral("账号"), QStringLiteral("角色"),
                                      QStringLiteral("状态"), QStringLiteral("最后登录")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setMinimumWidth(620);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    Library::Presentation::TableKit::apply(table);

    auto *details = new QGroupBox(QStringLiteral("人员详情"));
    details->setObjectName(QStringLiteral("workerDetails"));
    details->setMinimumWidth(270);
    auto *detailsLayout = new QVBoxLayout(details);
    detailsLayout->setSpacing(6);

    detailTitle = new QLabel;
    detailTitle->setObjectName(QStringLiteral("workerDetailTitle"));
    detailTitle->setWordWrap(true);
    detailEmployeeNo = new QLabel;
    detailRole = new QLabel;
    detailAccount = new QLabel;
    detailPhone = new QLabel;
    detailStatus = new QLabel;
    detailLastLogin = new QLabel;
    detailLastLogin->setWordWrap(true);
    detailNote = new QLabel;
    detailNote->setWordWrap(true);
    detailNote->setObjectName(QStringLiteral("uiMuted"));

    detailsLayout->addWidget(detailTitle);
    detailsLayout->addWidget(detailEmployeeNo);
    detailsLayout->addWidget(detailRole);
    detailsLayout->addWidget(detailAccount);
    detailsLayout->addWidget(detailPhone);
    detailsLayout->addWidget(detailStatus);
    detailsLayout->addWidget(detailLastLogin);
    detailsLayout->addWidget(detailNote);
    detailsLayout->addStretch();

    // 人员管理界面同步展示馆员维护的读者黑名单：跨客户端变更后由 refresh() 重查。
    auto *rightPane = new QWidget;
    rightPane->setMinimumWidth(270);
    auto *rightPaneLayout = new QVBoxLayout(rightPane);
    rightPaneLayout->setContentsMargins(0, 0, 0, 0);
    rightPaneLayout->setSpacing(12);
    rightPaneLayout->addWidget(details, 1);
    auto *blacklistBox = new QGroupBox(QStringLiteral("读者黑名单"), rightPane);
    blacklistBox->setObjectName(QStringLiteral("workerBlacklistPanel"));
    auto *blacklistLayout = new QVBoxLayout(blacklistBox);
    blacklistSummary = new QLabel;
    blacklistSummary->setObjectName(QStringLiteral("workerBlacklistSummary"));
    blacklistSummary->setWordWrap(true);
    blacklistNames = new QLabel;
    blacklistNames->setObjectName(QStringLiteral("workerBlacklistNames"));
    blacklistNames->setWordWrap(true);
    blacklistNames->setTextInteractionFlags(Qt::TextSelectableByMouse);
    blacklistLayout->addWidget(blacklistSummary);
    blacklistLayout->addWidget(blacklistNames);
    rightPaneLayout->addWidget(blacklistBox);

    auto *tablePane = new QWidget;
    auto *tablePaneLayout = new QVBoxLayout(tablePane);
    tablePaneLayout->setContentsMargins(0, 0, 0, 0);
    tablePaneLayout->setSpacing(0);
    tablePaneLayout->addWidget(table, 1);
    Library::Presentation::TableKit::attachPager(
        tablePaneLayout, table, 20,
        QStringLiteral("没有符合条件的人员，试试调整搜索或筛选条件。"));

    auto *splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(tablePane);
    splitter->addWidget(rightPane);
    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    splitter->setSizes(QList<int>{780, 270});
    layout->addWidget(splitter, 1);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("workerStatusLabel"));
    layout->addWidget(statusLabel);

    connect(queryButton, &QPushButton::clicked, this, &WorkerManagementPage::applyFilter);
    connect(refreshButton, &QPushButton::clicked, this, &WorkerManagementPage::refresh);
    connect(searchEdit, &QLineEdit::returnPressed, this, &WorkerManagementPage::applyFilter);
    connect(roleFilter, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &WorkerManagementPage::applyFilter);
    connect(statusFilter, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &WorkerManagementPage::applyFilter);
    connect(addButton, &QPushButton::clicked, this, &WorkerManagementPage::addWorker);
    connect(editButton, &QPushButton::clicked, this, &WorkerManagementPage::editWorker);
    connect(enableButton, &QPushButton::clicked, this, &WorkerManagementPage::enableSelected);
    connect(disableButton, &QPushButton::clicked, this, &WorkerManagementPage::disableSelected);
    connect(passwordButton, &QPushButton::clicked, this, &WorkerManagementPage::changeWorkerPassword);
    connect(table, &QTableWidget::itemSelectionChanged, this,
            &WorkerManagementPage::updateDetails);
    connect(table, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        if (editButton && editButton->isEnabled()) editWorker();
    });

    if (loadOnCreate) refresh();
}

void WorkerManagementPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
    refresh();
}

int WorkerManagementPage::selectedWorkerId() const
{
    if (table == nullptr || table->selectionModel() == nullptr
        || table->selectionModel()->selectedRows().isEmpty()) {
        return 0;
    }
    const int row = table->currentRow();
    if (row < 0) return 0;
    const auto *item = table->item(row, 0);
    return item == nullptr ? 0 : item->data(Qt::UserRole).toInt();
}

std::optional<Worker> WorkerManagementPage::selectedWorker() const
{
    const int id = selectedWorkerId();
    return id > 0 ? workerService.findWorker(id) : std::nullopt;
}

QString WorkerManagementPage::roleText(WorkerRole role) const
{
    switch (role) {
    case WorkerRole::Administrator: return QStringLiteral("管理员");
    case WorkerRole::Librarian: return QStringLiteral("馆员");
    case WorkerRole::Reader: return QStringLiteral("读者");
    }
    return QStringLiteral("未知");
}

QString WorkerManagementPage::statusText(bool enabled) const
{
    return enabled ? QStringLiteral("启用") : QStringLiteral("停用");
}

void WorkerManagementPage::refresh()
{
    if (!table) return;

    WorkerQuery query;
    query.keyword = searchEdit ? searchEdit->text() : QString();
    const int roleValue = roleFilter ? roleFilter->currentData().toInt() : -1;
    if (roleValue >= 0) {
        query.filterByRole = true;
        query.role = static_cast<WorkerRole>(roleValue);
    }
    query.status = statusFilter ? statusFilter->currentData().toInt() : 0;

    const int keepId = selectedWorkerId();
    const auto found = workerService.searchWorkers(
        query, PageRequest{1, PageRequest::MaximumPageSize});
    if (!found.ok) {
        Library::Presentation::TableKit::notice(statusLabel, QStringLiteral("err"),
            found.message + QStringLiteral("  ·  点「刷新」重试"));
        return;
    }
    Library::Presentation::TableKit::notice(statusLabel, QStringLiteral("info"), QString());
    fillTable(found.items);
    Library::Presentation::TableKit::sync(table);
    if (keepId > 0) focusWorker(keepId);
    updateSummary();
    updateDetails();
    updateBlacklistPanel();
    updateActionState();
}

void WorkerManagementPage::applyFilter()
{
    refresh();
}

void WorkerManagementPage::fillTable(const QList<Worker> &rows)
{
    table->setRowCount(0);
    const QColor disabledColor = Library::Presentation::Tokens::Muted;
    for (const auto &worker : rows) {
        const int row = table->rowCount();
        table->insertRow(row);

        auto *idItem = new QTableWidgetItem(QString::number(worker.id));
        idItem->setData(Qt::UserRole, worker.id);
        table->setItem(row, 0, idItem);
        table->setItem(row, 1, new QTableWidgetItem(worker.employeeNo));
        table->setItem(row, 2, new QTableWidgetItem(worker.name));
        table->setItem(row, 3, new QTableWidgetItem(worker.phone));
        table->setItem(row, 4, new QTableWidgetItem(worker.username));
        table->setItem(row, 5, new QTableWidgetItem(roleText(worker.role)));
        Library::Presentation::TableKit::setBadge(
            table, row, 6,
            worker.enabled ? Library::Presentation::StatusBadge::Tone::Ok
                           : Library::Presentation::StatusBadge::Tone::Gray,
            statusText(worker.enabled));
        table->setItem(row, 7, new QTableWidgetItem(
            worker.lastLoginDate.isValid()
                ? worker.lastLoginDate.toString(QStringLiteral("yyyy-MM-dd"))
                : QStringLiteral("从未登录")));

        if (!worker.enabled) {
            for (int column = 0; column < table->columnCount(); ++column) {
                if (auto *item = table->item(row, column)) {
                    item->setForeground(QBrush(disabledColor));
                }
            }
        }
    }
}

void WorkerManagementPage::focusWorker(int workerId)
{
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto *item = table->item(row, 0);
        if (item != nullptr && item->data(Qt::UserRole).toInt() == workerId) {
            table->selectRow(row);
            updateDetails();
            return;
        }
    }
}

void WorkerManagementPage::updateSummary()
{
    const auto result = workerService.workerSummary();
    if (!result.ok) {
        summaryLabel->setText(result.message);
        return;
    }
    const auto &summary = result.items.first();
    auto text = QStringLiteral("共 %1 人 · 启用 %2 人 · 馆员 %3 人 · 管理员 %4 人")
                    .arg(summary.total)
                    .arg(summary.enabled)
                    .arg(summary.librarians)
                    .arg(summary.administrators);
    if (summary.superAdministrators > 0) {
        text += QStringLiteral(" · 含初始超级管理员 %1 人").arg(summary.superAdministrators);
    }
    summaryLabel->setText(text);
}

void WorkerManagementPage::updateBlacklistPanel()
{
    if (!blacklistSummary || !blacklistNames) return;
    const auto result = workerService.blacklistedReaders();
    if (!result.ok) {
        blacklistSummary->setText(QStringLiteral("黑名单加载失败：%1").arg(result.message));
        blacklistNames->clear();
        return;
    }
    blacklistSummary->setText(QStringLiteral("共 %1 人 · 与读者管理实时同步")
                                  .arg(result.items.size()));
    QStringList labels;
    for (const auto &reader : result.items) {
        labels.append(QStringLiteral("%1（%2）")
                          .arg(reader.name.isEmpty() ? reader.username : reader.name)
                          .arg(reader.id));
    }
    const QString full = labels.join(QStringLiteral("、"));
    blacklistNames->setToolTip(full);
    constexpr int kVisible = 8;
    if (labels.size() > kVisible) {
        labels = labels.mid(0, kVisible);
        labels.append(QStringLiteral("等 %1 人").arg(result.items.size()));
    }
    blacklistNames->setText(labels.isEmpty() ? QStringLiteral("当前没有黑名单读者。")
                                             : labels.join(QStringLiteral("、")));
}

void WorkerManagementPage::updateDetails()
{
    const auto selected = selectedWorker();
    if (!selected) {
        detailTitle->setText(QStringLiteral("未选择人员"));
        detailEmployeeNo->setText(QStringLiteral("在左侧表格中选择一位人员查看详情。"));
        detailRole->clear();
        detailAccount->clear();
        detailPhone->clear();
        detailStatus->clear();
        detailLastLogin->clear();
        detailNote->clear();
        updateActionState();
        return;
    }
    const Worker &worker = *selected;
    detailTitle->setText(worker.name.isEmpty() ? worker.username : worker.name);
    detailEmployeeNo->setText(QStringLiteral("工号：%1")
                                  .arg(worker.employeeNo.isEmpty() ? QStringLiteral("未填写")
                                                                   : worker.employeeNo));
    detailRole->setText(QStringLiteral("角色：%1%2")
                            .arg(roleText(worker.role),
                                 worker.isSuperAdmin ? QStringLiteral("（初始超级管理员）")
                                                     : QString()));
    detailAccount->setText(QStringLiteral("账号：%1").arg(worker.username));
    detailPhone->setText(QStringLiteral("电话：%1")
                             .arg(worker.phone.isEmpty() ? QStringLiteral("未填写") : worker.phone));
    detailStatus->setText(QStringLiteral("状态：%1").arg(statusText(worker.enabled)));
    detailLastLogin->setText(QStringLiteral("最后登录：%1")
                                 .arg(worker.lastLoginDate.isValid()
                                          ? worker.lastLoginDate.toString(QStringLiteral("yyyy-MM-dd"))
                                          : QStringLiteral("从未登录")));
    detailNote->setText(worker.isSuperAdmin
                            ? QStringLiteral("初始超级管理员用于管理管理员账号，不能降级或停用。")
                            : QStringLiteral("普通管理员仅可管理馆员；管理员账号由初始超级管理员维护。"));
    updateActionState();
}

void WorkerManagementPage::updateActionState()
{
    const bool canManage = session.authenticated && workerService.canManageWorkers(session);
    const auto selected = selectedWorker();
    const bool hasSelection = selected.has_value();
    const bool canModify = hasSelection && workerService.canManageWorker(session, *selected);
    const bool selfPassword = hasSelection && session.authenticated
                              && session.role != WorkerRole::Reader
                              && selected->id == session.userId;

    if (addButton) addButton->setEnabled(canManage);
    if (editButton) editButton->setEnabled(canModify);
    if (enableButton) enableButton->setEnabled(canModify && hasSelection && !selected->enabled);
    if (disableButton) {
        disableButton->setEnabled(canModify && hasSelection && selected->enabled
                                  && selected->id != session.userId && !selected->isSuperAdmin);
    }
    if (passwordButton) passwordButton->setEnabled(canModify || selfPassword);
}

bool WorkerManagementPage::showWorkerDialog(Worker &worker, const QString &dialogTitle,
                                            bool isNew, QString &password)
{
    QDialog dialog(this);
    dialog.setWindowTitle(dialogTitle);
    dialog.setMinimumWidth(420);
    auto *form = new QFormLayout(&dialog);

    auto *employeeNoEdit = new QLineEdit(worker.employeeNo);
    employeeNoEdit->setPlaceholderText(QStringLiteral("例如：L-001"));
    auto *nameEdit = new QLineEdit(worker.name);
    auto *phoneEdit = new QLineEdit(worker.phone);
    auto *usernameEdit = new QLineEdit(worker.username);
    auto *passwordEdit = new QLineEdit;
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText(QStringLiteral("至少 5 个字符"));

    auto *roleCombo = new QComboBox;
    if (!isNew && worker.isSuperAdmin) {
        roleCombo->addItem(QStringLiteral("管理员"), static_cast<int>(WorkerRole::Administrator));
        roleCombo->setEnabled(false);
    } else {
        roleCombo->addItem(QStringLiteral("馆员"), static_cast<int>(WorkerRole::Librarian));
        if (workerService.canManageAdministrators(session)) {
            roleCombo->addItem(QStringLiteral("管理员"), static_cast<int>(WorkerRole::Administrator));
        }
        const int index = roleCombo->findData(static_cast<int>(worker.role));
        if (index >= 0) roleCombo->setCurrentIndex(index);
    }

    form->addRow(QStringLiteral("工号"), employeeNoEdit);
    form->addRow(QStringLiteral("姓名"), nameEdit);
    form->addRow(QStringLiteral("电话"), phoneEdit);
    form->addRow(QStringLiteral("登录账号"), usernameEdit);
    if (isNew) form->addRow(QStringLiteral("初始密码"), passwordEdit);
    form->addRow(QStringLiteral("角色"), roleCombo);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;

    worker.employeeNo = employeeNoEdit->text();
    worker.name = nameEdit->text();
    worker.phone = phoneEdit->text();
    worker.username = usernameEdit->text();
    worker.role = static_cast<WorkerRole>(roleCombo->currentData().toInt());
    password = passwordEdit->text();
    return true;
}

void WorkerManagementPage::showResult(const OperationResult &result)
{
    Library::Presentation::TableKit::notice(statusLabel,
        result.ok ? QStringLiteral("ok") : QStringLiteral("err"), result.message);
    if (!result.ok) emit errorOccurred(result.message);
}

void WorkerManagementPage::addWorker()
{
    Worker worker;
    worker.role = WorkerRole::Librarian;
    QString password;
    if (!showWorkerDialog(worker, QStringLiteral("新增人员"), true, password)) return;

    const auto result = workerService.createWorker(session, worker, password);
    showResult(result);
    if (!result.ok) return;

    emit dataChanged();
    refresh();
    const auto all = workerService.allWorkers();
    if (all.ok) {
        for (const auto &item : all.items) {
            if (item.username.compare(worker.username.trimmed(), Qt::CaseInsensitive) == 0) {
                focusWorker(item.id);
                break;
            }
        }
    }
}

void WorkerManagementPage::editWorker()
{
    const int id = selectedWorkerId();
    const auto current = id > 0 ? workerService.findWorker(id) : std::nullopt;
    if (!current) {
        emit errorOccurred(QStringLiteral("请先选择人员。"));
        return;
    }
    Worker updated = *current;
    QString ignored;
    if (!showWorkerDialog(updated, QStringLiteral("编辑人员"), false, ignored)) return;

    const auto result = workerService.saveWorker(session, updated);
    showResult(result);
    if (!result.ok) return;

    emit dataChanged();
    refresh();
    focusWorker(id);
}

void WorkerManagementPage::enableSelected()
{
    const auto worker = selectedWorker();
    if (!worker) {
        emit errorOccurred(QStringLiteral("请先选择人员。"));
        return;
    }
    const auto result = workerService.setWorkerEnabled(session, worker->id, true);
    showResult(result);
    if (!result.ok) return;
    emit dataChanged();
    refresh();
    focusWorker(worker->id);
}

void WorkerManagementPage::disableSelected()
{
    const auto worker = selectedWorker();
    if (!worker) {
        emit errorOccurred(QStringLiteral("请先选择人员。"));
        return;
    }
    if (!Library::Presentation::ConfirmDialog::ask(
            this, QStringLiteral("停用确认"),
            QStringLiteral("确认停用「%1」的账号？停用后该账号将无法登录。").arg(worker->name),
            QStringLiteral("确认停用"), true)) {
        return;
    }
    const auto result = workerService.setWorkerEnabled(session, worker->id, false);
    showResult(result);
    if (!result.ok) return;
    emit dataChanged();
    refresh();
    focusWorker(worker->id);
}

void WorkerManagementPage::changeWorkerPassword()
{
    const auto worker = selectedWorker();
    if (!worker) {
        emit errorOccurred(QStringLiteral("请先选择人员。"));
        return;
    }
    bool accepted = false;
    const auto password = QInputDialog::getText(
        this, QStringLiteral("修改人员密码"),
        QStringLiteral("新密码（至少 5 个字符）："),
        QLineEdit::Password, {}, &accepted);
    if (!accepted) return;
    if (!Library::Presentation::ConfirmDialog::ask(
            this, QStringLiteral("重置密码确认"),
            QStringLiteral("确认重置「%1」的登录密码？").arg(worker->name),
            QStringLiteral("确认重置"), true)) {
        return;
    }
    const auto result = workerService.changeWorkerPassword(session, worker->id, password);
    showResult(result);
    if (!result.ok) return;
    emit dataChanged();
    refresh();
    focusWorker(worker->id);
}
