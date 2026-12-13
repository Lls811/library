#include "include/team4_statistics/auditpage.h"

#include "include/team4_statistics/team4style.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {
constexpr auto kSettingsKey = "auditLogs";
constexpr int kMaxEntries = 500;
}

namespace Library::Team4 {

AuditLogService::AuditLogService()
{
    load();
}

void AuditLogService::load()
{
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    const auto raw = settings.value(QLatin1String(kSettingsKey)).toString();
    const auto document = QJsonDocument::fromJson(raw.toUtf8());

    logs.clear();
    for (const auto &value : document.array()) {
        const auto object = value.toObject();
        AuditEntry entry;
        entry.time = QDateTime::fromString(
            object.value(QStringLiteral("time")).toString(), Qt::ISODate);
        entry.operatorName = object.value(QStringLiteral("operator")).toString();
        entry.action = object.value(QStringLiteral("action")).toString();
        entry.detail = object.value(QStringLiteral("detail")).toString();
        logs.append(entry);
    }
}

void AuditLogService::save() const
{
    QJsonArray array;
    for (const auto &entry : logs) {
        QJsonObject object;
        object.insert(QStringLiteral("time"), entry.time.toString(Qt::ISODate));
        object.insert(QStringLiteral("operator"), entry.operatorName);
        object.insert(QStringLiteral("action"), entry.action);
        object.insert(QStringLiteral("detail"), entry.detail);
        array.append(object);
    }

    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    settings.setValue(QLatin1String(kSettingsKey),
                      QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
    settings.sync();
}

void AuditLogService::record(const QString &operatorName, const QString &action,
                             const QString &detail)
{
    AuditEntry entry;
    entry.time = QDateTime::currentDateTime();
    entry.operatorName = operatorName;
    entry.action = action;
    entry.detail = detail;
    logs.prepend(entry);

    while (logs.size() > kMaxEntries) {
        logs.removeLast();
    }
    save();
}

void AuditLogService::clear()
{
    logs.clear();
    save();
}

AuditPage::AuditPage(AuditLogService *service, QWidget *parent)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(16);

    root->addWidget(Style::makeHeader(
        QStringLiteral("操作日志"),
        QStringLiteral("记录登录、借阅和图书维护等关键操作，最多保留最近 500 条记录。")));

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(8);
    filterEdit = new QLineEdit;
    filterEdit->setPlaceholderText(QStringLiteral("按操作人、操作或详情过滤"));
    clearFilterButton = Style::makeButton(QStringLiteral("清除筛选"), QStringLiteral("secondary"));
    auto *refreshButton = Style::makeButton(QStringLiteral("刷新"), QStringLiteral("primary"));
    auto *clearButton = Style::makeButton(QStringLiteral("清空日志"), QStringLiteral("danger"));

    toolbar->addWidget(filterEdit, 1);
    toolbar->addWidget(clearFilterButton);
    toolbar->addWidget(refreshButton);
    toolbar->addWidget(clearButton);
    root->addLayout(toolbar);

    table = new QTableWidget;
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels(
        {QStringLiteral("时间"), QStringLiteral("操作人"), QStringLiteral("操作"),
         QStringLiteral("详情")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(table, 1);

    emptyHint = new QLabel;
    emptyHint->setObjectName(QStringLiteral("emptyHint"));
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->hide();
    root->addWidget(emptyHint);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("pageSubtitle"));
    root->addWidget(statusLabel);

    connect(refreshButton, &QPushButton::clicked, this, &AuditPage::refresh);
    connect(filterEdit, &QLineEdit::textChanged, this, &AuditPage::refresh);
    connect(clearFilterButton, &QPushButton::clicked, this, [this]() {
        filterEdit->clear();
    });
    connect(clearButton, &QPushButton::clicked, this, &AuditPage::clearAll);

    refresh();
}

void AuditPage::refresh()
{
    if (!service) {
        return;
    }

    const auto keyword = filterEdit->text().trimmed();
    clearFilterButton->setVisible(!keyword.isEmpty());

    QList<AuditEntry> rows;
    for (const auto &entry : service->entries()) {
        if (!keyword.isEmpty()
            && !entry.operatorName.contains(keyword, Qt::CaseInsensitive)
            && !entry.action.contains(keyword, Qt::CaseInsensitive)
            && !entry.detail.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        rows.append(entry);
    }

    table->setRowCount(rows.size());
    for (int row = 0; row < rows.size(); ++row) {
        const auto &entry = rows.at(row);
        table->setItem(row, 0, new QTableWidgetItem(
            entry.time.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
        table->setItem(row, 1, new QTableWidgetItem(entry.operatorName));
        table->setItem(row, 2, new QTableWidgetItem(entry.action));
        table->setItem(row, 3, new QTableWidgetItem(entry.detail));
    }

    table->setVisible(!rows.isEmpty());
    emptyHint->setVisible(rows.isEmpty());
    if (rows.isEmpty()) {
        emptyHint->setText(keyword.isEmpty()
                               ? QStringLiteral("还没有操作记录，登录、借书或维护图书后会出现在这里。")
                               : QStringLiteral("没有匹配「%1」的记录，可以点「清除筛选」查看全部。")
                                     .arg(keyword));
    }

    statusLabel->setText(QStringLiteral("共 %1 条记录（最多保留 500 条）").arg(rows.size()));
}

void AuditPage::clearAll()
{
    if (!service) {
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("清空日志"),
                              QStringLiteral("确定清空全部操作日志吗？此操作不可恢复。"))
        != QMessageBox::Yes) {
        return;
    }
    service->clear();
    refresh();
}

} // namespace Library::Team4
