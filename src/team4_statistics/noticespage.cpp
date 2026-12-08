#include "include/team4_statistics/noticespage.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {
constexpr auto kSettingsKey = "notices";
}

namespace Library::Team4 {

NoticeService::NoticeService()
{
    load();
}

void NoticeService::load()
{
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    const auto raw = settings.value(QLatin1String(kSettingsKey)).toString();
    const auto document = QJsonDocument::fromJson(raw.toUtf8());
    notices.clear();

    for (const auto &value : document.array()) {
        const auto object = value.toObject();
        Notice notice;
        notice.id = object.value(QStringLiteral("id")).toInt();
        notice.title = object.value(QStringLiteral("title")).toString();
        notice.content = object.value(QStringLiteral("content")).toString();
        notice.published = object.value(QStringLiteral("published")).toBool(true);
        notice.createdAt = QDateTime::fromString(
            object.value(QStringLiteral("createdAt")).toString(), Qt::ISODate);
        notices.append(notice);
    }

    int maxId = 0;
    for (const auto &notice : notices) {
        maxId = std::max(maxId, notice.id);
    }
    nextId = maxId + 1;
}

void NoticeService::save() const
{
    QJsonArray array;
    for (const auto &notice : notices) {
        QJsonObject object;
        object.insert(QStringLiteral("id"), notice.id);
        object.insert(QStringLiteral("title"), notice.title);
        object.insert(QStringLiteral("content"), notice.content);
        object.insert(QStringLiteral("published"), notice.published);
        object.insert(QStringLiteral("createdAt"), notice.createdAt.toString(Qt::ISODate));
        array.append(object);
    }

    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    settings.setValue(QLatin1String(kSettingsKey),
                      QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
    settings.sync();
}

OperationResult NoticeService::add(const QString &title, const QString &content)
{
    if (title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("公告标题不能为空"));
    }

    Notice notice;
    notice.id = nextId++;
    notice.title = title.trimmed();
    notice.content = content.trimmed();
    notice.published = true;
    notice.createdAt = QDateTime::currentDateTime();
    notices.prepend(notice);
    save();
    return OperationResult::success(QStringLiteral("公告已发布"));
}

OperationResult NoticeService::update(int id, const QString &title, const QString &content)
{
    if (title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("公告标题不能为空"));
    }
    for (auto &notice : notices) {
        if (notice.id == id) {
            notice.title = title.trimmed();
            notice.content = content.trimmed();
            save();
            return OperationResult::success(QStringLiteral("公告已更新"));
        }
    }
    return OperationResult::failure(QStringLiteral("公告不存在"));
}

OperationResult NoticeService::remove(int id)
{
    for (int index = 0; index < notices.size(); ++index) {
        if (notices.at(index).id == id) {
            notices.removeAt(index);
            save();
            return OperationResult::success(QStringLiteral("公告已删除"));
        }
    }
    return OperationResult::failure(QStringLiteral("公告不存在"));
}

OperationResult NoticeService::setPublished(int id, bool published)
{
    for (auto &notice : notices) {
        if (notice.id == id) {
            notice.published = published;
            save();
            return OperationResult::success(published ? QStringLiteral("公告已上架")
                                                      : QStringLiteral("公告已下架"));
        }
    }
    return OperationResult::failure(QStringLiteral("公告不存在"));
}

NoticesPage::NoticesPage(NoticeService *service, QWidget *parent)
    : QWidget(parent), service(service)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("系统公告"));
    auto titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 6);
    titleFont.setBold(true);
    title->setFont(titleFont);
    root->addWidget(title);

    table = new QTableWidget;
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels(
        {QStringLiteral("编号"), QStringLiteral("标题"), QStringLiteral("状态"), QStringLiteral("发布时间")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(table, 1);

    auto *form = new QHBoxLayout;
    auto *formColumn = new QVBoxLayout;
    titleEdit = new QLineEdit;
    titleEdit->setPlaceholderText(QStringLiteral("公告标题"));
    contentEdit = new QPlainTextEdit;
    contentEdit->setPlaceholderText(QStringLiteral("公告内容"));
    contentEdit->setMaximumHeight(90);
    formColumn->addWidget(titleEdit);
    formColumn->addWidget(contentEdit);

    auto *buttons = new QVBoxLayout;
    auto *addButton = new QPushButton(QStringLiteral("新增"));
    auto *saveButton = new QPushButton(QStringLiteral("保存修改"));
    auto *deleteButton = new QPushButton(QStringLiteral("删除"));
    auto *publishButton = new QPushButton(QStringLiteral("上架/下架"));
    buttons->addWidget(addButton);
    buttons->addWidget(saveButton);
    buttons->addWidget(deleteButton);
    buttons->addWidget(publishButton);
    buttons->addStretch();

    form->addLayout(formColumn, 1);
    form->addLayout(buttons);
    root->addLayout(form);

    statusLabel = new QLabel;
    statusLabel->setStyleSheet(QStringLiteral("color:#059669;"));
    root->addWidget(statusLabel);

    connect(addButton, &QPushButton::clicked, this, &NoticesPage::addNotice);
    connect(saveButton, &QPushButton::clicked, this, &NoticesPage::saveNotice);
    connect(deleteButton, &QPushButton::clicked, this, &NoticesPage::removeNotice);
    connect(publishButton, &QPushButton::clicked, this, &NoticesPage::togglePublished);
    connect(table, &QTableWidget::itemSelectionChanged, this, &NoticesPage::loadSelection);

    refresh();
}

void NoticesPage::refresh()
{
    if (!service) {
        return;
    }

    const auto notices = service->all();
    table->setRowCount(notices.size());
    for (int row = 0; row < notices.size(); ++row) {
        const auto &notice = notices.at(row);
        table->setItem(row, 0, new QTableWidgetItem(QString::number(notice.id)));
        table->setItem(row, 1, new QTableWidgetItem(notice.title));
        table->setItem(row, 2, new QTableWidgetItem(
            notice.published ? QStringLiteral("已发布") : QStringLiteral("已下架")));
        table->setItem(row, 3, new QTableWidgetItem(
            notice.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))));
    }
}

void NoticesPage::addNotice()
{
    if (!service) {
        return;
    }
    const auto result = service->add(titleEdit->text(), contentEdit->toPlainText());
    statusLabel->setText(result.message);
    if (result.ok) {
        titleEdit->clear();
        contentEdit->clear();
        refresh();
    }
}

void NoticesPage::saveNotice()
{
    if (!service || currentId <= 0) {
        statusLabel->setText(QStringLiteral("请先在表格中选择一条公告"));
        return;
    }
    const auto result = service->update(currentId, titleEdit->text(), contentEdit->toPlainText());
    statusLabel->setText(result.message);
    if (result.ok) {
        refresh();
    }
}

void NoticesPage::removeNotice()
{
    if (!service || currentId <= 0) {
        statusLabel->setText(QStringLiteral("请先在表格中选择一条公告"));
        return;
    }
    const auto result = service->remove(currentId);
    statusLabel->setText(result.message);
    if (result.ok) {
        currentId = 0;
        titleEdit->clear();
        contentEdit->clear();
        refresh();
    }
}

void NoticesPage::togglePublished()
{
    if (!service || currentId <= 0) {
        statusLabel->setText(QStringLiteral("请先在表格中选择一条公告"));
        return;
    }

    for (const auto &notice : service->all()) {
        if (notice.id == currentId) {
            const auto result = service->setPublished(currentId, !notice.published);
            statusLabel->setText(result.message);
            if (result.ok) {
                refresh();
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

    if (!service) {
        return;
    }
    for (const auto &notice : service->all()) {
        if (notice.id == currentId) {
            titleEdit->setText(notice.title);
            contentEdit->setPlainText(notice.content);
            return;
        }
    }
}

} // namespace Library::Team4
