#include "include/team4_statistics/noticespage.h"

#include "include/database/librarydatabase.h"
#include "include/team4_statistics/team4style.h"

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

bool NoticeService::save()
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
    if (settings.status() != QSettings::NoError) {
        persistenceError = QStringLiteral("无法保存本机公告数据。");
        return false;
    }
    return true;
}

OperationResult NoticeService::attachDatabase(LibraryDatabase *database)
{
    if (!database || !database->isReady()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法加载公告。"));
    }
    this->database = database;

    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    if (!settings.value(QLatin1String(kDatabaseMigrationKey), false).toBool()) {
        if (!database->importNotices(notices)) {
            persistenceError = database->lastError();
            return OperationResult::failure(persistenceError);
        }
        settings.setValue(QLatin1String(kDatabaseMigrationKey), true);
        settings.remove(QLatin1String(kSettingsKey));
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            persistenceError = QStringLiteral("公告已迁入数据库，但无法清理本机旧公告。");
            return OperationResult::failure(persistenceError);
        }
    }

    QList<Notice> stored;
    if (!database->loadNotices(stored)) {
        persistenceError = database->lastError();
        return OperationResult::failure(persistenceError);
    }
    notices = stored;
    nextId = 1;
    for (const auto &notice : notices) {
        nextId = qMax(nextId, notice.id + 1);
    }
    return OperationResult::success();
}

OperationResult NoticeService::reload()
{
    if (!database) {
        load();
        return OperationResult::success();
    }
    QList<Notice> stored;
    if (!database->loadNotices(stored)) {
        persistenceError = database->lastError();
        return OperationResult::failure(persistenceError);
    }
    notices = stored;
    nextId = 1;
    for (const auto &notice : notices) {
        nextId = qMax(nextId, notice.id + 1);
    }
    return OperationResult::success();
}

OperationResult NoticeService::add(const QString &title, const QString &content)
{
    if (title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("公告标题不能为空"));
    }

    Notice notice;
    notice.title = title.trimmed();
    notice.content = content.trimmed();
    notice.published = true;
    notice.createdAt = QDateTime::currentDateTime();
    if (database) {
        if (!database->insertNotice(notice)) {
            persistenceError = database->lastError();
            return OperationResult::failure(persistenceError);
        }
    } else {
        notice.id = nextId++;
    }
    notices.prepend(notice);
    if (!database && !save()) {
        notices.removeFirst();
        --nextId;
        return OperationResult::failure(persistenceError);
    }
    return OperationResult::success(QStringLiteral("公告已发布"));
}

OperationResult NoticeService::update(int id, const QString &title, const QString &content)
{
    if (title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("公告标题不能为空"));
    }
    for (auto &notice : notices) {
        if (notice.id == id) {
            auto updated = notice;
            updated.title = title.trimmed();
            updated.content = content.trimmed();
            if (database) {
                if (!database->updateNotice(updated)) {
                    persistenceError = database->lastError();
                    return OperationResult::failure(persistenceError);
                }
            } else {
                const auto previous = notice;
                notice = updated;
                if (!save()) {
                    notice = previous;
                    return OperationResult::failure(persistenceError);
                }
            }
            notice = updated;
            return OperationResult::success(QStringLiteral("公告已更新"));
        }
    }
    return OperationResult::failure(QStringLiteral("公告不存在"));
}

OperationResult NoticeService::remove(int id)
{
    for (int index = 0; index < notices.size(); ++index) {
        if (notices.at(index).id == id) {
            if (database && !database->removeNotice(id)) {
                persistenceError = database->lastError();
                return OperationResult::failure(persistenceError);
            }
            const auto removed = notices.at(index);
            notices.removeAt(index);
            if (!database && !save()) {
                notices.insert(index, removed);
                return OperationResult::failure(persistenceError);
            }
            return OperationResult::success(QStringLiteral("公告已删除"));
        }
    }
    return OperationResult::failure(QStringLiteral("公告不存在"));
}

OperationResult NoticeService::setPublished(int id, bool published)
{
    for (auto &notice : notices) {
        if (notice.id == id) {
            if (database) {
                if (!database->setNoticePublished(id, published)) {
                    persistenceError = database->lastError();
                    return OperationResult::failure(persistenceError);
                }
            } else {
                const bool previous = notice.published;
                notice.published = published;
                if (!save()) {
                    notice.published = previous;
                    return OperationResult::failure(persistenceError);
                }
            }
            notice.published = published;
            return OperationResult::success(published ? QStringLiteral("公告已上架")
                                                      : QStringLiteral("公告已下架"));
        }
    }
    return OperationResult::failure(QStringLiteral("公告不存在"));
}

NoticesPage::NoticesPage(NoticeService *service, QWidget *parent)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(16);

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
    root->addWidget(table, 1);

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

    refresh();
}

void NoticesPage::refresh()
{
    if (!service) {
        return;
    }
    const auto loaded = service->reload();
    if (!loaded.ok) {
        Style::showStatus(statusBanner, false, loaded.message);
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

    table->setVisible(!notices.isEmpty());
    emptyHint->setVisible(notices.isEmpty());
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

    const auto result = service->add(titleEdit->text(), contentEdit->toPlainText());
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

    const auto result = service->update(currentId, titleEdit->text(), contentEdit->toPlainText());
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

    if (QMessageBox::question(
            this, QStringLiteral("删除公告"),
            QStringLiteral("确定删除这条公告吗？删除后读者端将不再显示。"))
        != QMessageBox::Yes) {
        return;
    }

    const auto result = service->remove(currentId);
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

    for (const auto &notice : service->all()) {
        if (notice.id == currentId) {
            const auto result = service->setPublished(currentId, !notice.published);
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
    for (const auto &notice : service->all()) {
        if (notice.id == currentId) {
            titleEdit->setText(notice.title);
            contentEdit->setPlainText(notice.content);
            return;
        }
    }
}

} // namespace Library::Team4
