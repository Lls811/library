#include "presentation/pages/noticespage.h"
#include "presentation/widgets/confirmdialog.h"
#include "presentation/widgets/tablekit.h"

#include "presentation/style/presentationstyle.h"

#include <QHBoxLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QModelIndex>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>

namespace {
constexpr auto kSettingsKey = "notices";
constexpr auto kDatabaseMigrationKey = "noticesMigratedToDatabase";
}

namespace Library::Presentation {

NoticesPage::NoticesPage(Application::INoticeFacade *service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    root->addWidget(Style::makeHeader(
        QStringLiteral("公告管理"),
        QStringLiteral("发布和维护面向读者的通知；已下架的公告不会在读者端展示。")));

    table = new QTableWidget;
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels(
        {QStringLiteral("编号"), QStringLiteral("标题"), QStringLiteral("状态"),
         QStringLiteral("发布时间")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setMinimumHeight(200);
    TableKit::apply(table);
    root->addWidget(table, 1);
    TableKit::attachPager(root, table, 20);

    emptyHint = new QLabel(QStringLiteral("还没有公告，填写下方标题和内容后点「新增公告」。"));
    emptyHint->setObjectName(QStringLiteral("emptyHint"));
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->hide();
    root->addWidget(emptyHint);

    auto *formBox = new QGroupBox(QStringLiteral("公告内容"));
    auto *formRow = new QHBoxLayout(formBox);
    formRow->setSpacing(10);

    auto *formColumn = new QVBoxLayout;
    formColumn->setSpacing(4);
    titleEdit = new QLineEdit;
    titleEdit->setPlaceholderText(QStringLiteral("公告标题"));
    titleError = new QLabel;
    titleError->setObjectName(QStringLiteral("fieldError"));
    titleError->hide();
    contentEdit = new QPlainTextEdit;
    contentEdit->setPlaceholderText(QStringLiteral("公告内容"));
    contentEdit->setMaximumHeight(90);
    formColumn->addWidget(titleEdit);
    formColumn->addWidget(titleError);
    formColumn->addWidget(contentEdit);

    auto *buttons = new QVBoxLayout;
    buttons->setSpacing(6);
    auto *addButton = Style::makeButton(QStringLiteral("新增公告"), QStringLiteral("primary"));
    auto *saveButton = Style::makeButton(QStringLiteral("保存修改"), QStringLiteral("secondary"));
    auto *publishButton = Style::makeButton(QStringLiteral("上架/下架"), QStringLiteral("secondary"));
    auto *deleteButton = Style::makeButton(QStringLiteral("删除"), QStringLiteral("danger"));
    buttons->addWidget(addButton);
    buttons->addWidget(saveButton);
    buttons->addWidget(publishButton);
    buttons->addWidget(deleteButton);
    buttons->addStretch();

    formRow->addLayout(formColumn, 1);
    formRow->addLayout(buttons);
    root->addWidget(formBox);

    statusBanner = Style::makeStatusBanner();
    root->addWidget(statusBanner);

    connect(addButton, &QPushButton::clicked, this, &NoticesPage::addNotice);
    connect(saveButton, &QPushButton::clicked, this, &NoticesPage::saveNotice);
    connect(deleteButton, &QPushButton::clicked, this, &NoticesPage::removeNotice);
    connect(publishButton, &QPushButton::clicked, this, &NoticesPage::togglePublished);
    connect(table, &QTableWidget::itemSelectionChanged, this, &NoticesPage::loadSelection);

    if (loadOnCreate) refresh();
}

void NoticesPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void NoticesPage::refresh()
{
    if (!service) {
        return;
    }
    const auto loaded = service->all();
    if (!loaded.ok) {
        Style::showStatus(statusBanner, false, loaded.message);
        return;
    }
    const auto &notices = loaded.items;
    table->setRowCount(notices.size());
    for (int row = 0; row < notices.size(); ++row) {
        const auto &notice = notices.at(row);
        table->setItem(row, 0, new QTableWidgetItem(QString::number(notice.id)));
        table->setItem(row, 1, new QTableWidgetItem(notice.title));
        TableKit::setBadge(table, row, 2,
            notice.published ? StatusBadge::Tone::Ok : StatusBadge::Tone::Gray,
            notice.published ? QStringLiteral("已发布") : QStringLiteral("已下架"));
        table->setItem(row, 3, new QTableWidgetItem(
            notice.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))));
    }

    table->setVisible(!notices.isEmpty());
    emptyHint->setVisible(notices.isEmpty());
    TableKit::sync(table);
}

void NoticesPage::addNotice()
{
    if (!service) {
        return;
    }

    titleError->hide();
    if (titleEdit->text().trimmed().isEmpty()) {
        titleError->setText(QStringLiteral("请先填写公告标题。"));
        titleError->show();
        titleEdit->setFocus();
        return;
    }

    const auto result = service->add(session, titleEdit->text(), contentEdit->toPlainText());
    Style::showStatus(statusBanner, result.ok, result.message);
    if (result.ok) {
        titleEdit->clear();
        contentEdit->clear();
        currentId = 0;
        refresh();
        emit noticesChanged();
    }
}

void NoticesPage::saveNotice()
{
    if (!service) {
        return;
    }
    if (currentId <= 0) {
        Style::showStatus(statusBanner, false, QStringLiteral("请先在表格中选择一条公告。"));
        return;
    }

    titleError->hide();
    if (titleEdit->text().trimmed().isEmpty()) {
        titleError->setText(QStringLiteral("公告标题不能为空。"));
        titleError->show();
        titleEdit->setFocus();
        return;
    }

    const auto result = service->update(session, currentId, titleEdit->text(), contentEdit->toPlainText());
    Style::showStatus(statusBanner, result.ok, result.message);
    if (result.ok) {
        refresh();
        emit noticesChanged();
    }
}

void NoticesPage::removeNotice()
{
    if (!service) {
        return;
    }
    if (currentId <= 0) {
        Style::showStatus(statusBanner, false, QStringLiteral("请先在表格中选择一条公告。"));
        return;
    }

    if (!Library::Presentation::ConfirmDialog::ask(
            this, QStringLiteral("删除公告"),
            QStringLiteral("确定删除这条公告吗？删除后读者端将不再显示。"),
            QStringLiteral("确认删除"), true)) {
        return;
    }

    const auto result = service->remove(session, currentId);
    Style::showStatus(statusBanner, result.ok, result.message);
    if (result.ok) {
        currentId = 0;
        titleEdit->clear();
        contentEdit->clear();
        titleError->hide();
        refresh();
        emit noticesChanged();
    }
}

void NoticesPage::togglePublished()
{
    if (!service) {
        return;
    }
    if (currentId <= 0) {
        Style::showStatus(statusBanner, false, QStringLiteral("请先在表格中选择一条公告。"));
        return;
    }

    const auto notices = service->all();
    if (!notices.ok) {
        Style::showStatus(statusBanner, false, notices.message);
        return;
    }
    for (const auto &notice : notices.items) {
        if (notice.id == currentId) {
            const auto result = service->setPublished(session, currentId, !notice.published);
            Style::showStatus(statusBanner, result.ok, result.message);
            if (result.ok) {
                refresh();
                emit noticesChanged();
            }
            return;
        }
    }
}

void NoticesPage::loadSelection()
{
    const auto rows = table->selectionModel()
                          ? table->selectionModel()->selectedRows()
                          : QModelIndexList();
    if (rows.isEmpty()) {
        currentId = 0;
        return;
    }

    const auto row = rows.first().row();
    const auto idItem = table->item(row, 0);
    currentId = idItem ? idItem->text().toInt() : 0;

    titleError->hide();
    if (!service) {
        return;
    }
    const auto notices = service->all();
    if (!notices.ok) {
        Style::showStatus(statusBanner, false, notices.message);
        return;
    }
    for (const auto &notice : notices.items) {
        if (notice.id == currentId) {
            titleEdit->setText(notice.title);
            contentEdit->setPlainText(notice.content);
            return;
        }
    }
}

} // namespace Library::Presentation
