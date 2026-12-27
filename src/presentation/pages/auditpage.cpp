#include "presentation/pages/auditpage.h"
#include "presentation/widgets/confirmdialog.h"
#include "presentation/widgets/tablekit.h"

#include "presentation/style/presentationstyle.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {
constexpr auto kSettingsKey = "auditLogs";
constexpr auto kDatabaseMigrationKey = "auditLogsMigratedToDatabase";
constexpr int kMaxEntries = 500;
}

namespace Library::Presentation {

using Application::AuditEntry;

AuditPage::AuditPage(Application::IAuditFacade *service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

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
    TableKit::apply(table);
    root->addWidget(table, 1);
    TableKit::attachPager(root, table, 20);

    emptyHint = new QLabel;
    emptyHint->setObjectName(QStringLiteral("emptyHint"));
    emptyHint->setAlignment(Qt::AlignCenter);
    emptyHint->hide();
    root->addWidget(emptyHint);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("uiNoticeBar"));
    statusLabel->hide();
    root->addWidget(statusLabel);

    connect(refreshButton, &QPushButton::clicked, this, &AuditPage::refresh);
    connect(filterEdit, &QLineEdit::textChanged, this, &AuditPage::refresh);
    connect(clearFilterButton, &QPushButton::clicked, this, [this]() {
        filterEdit->clear();
    });
    connect(clearButton, &QPushButton::clicked, this, &AuditPage::clearAll);

    if (loadOnCreate) refresh();
}

void AuditPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void AuditPage::refresh()
{
    if (!service) {
        return;
    }
    const auto loaded = service->entries();
    if (!loaded.ok) {
        TableKit::notice(statusLabel, QStringLiteral("err"),
                         loaded.message + QStringLiteral("  ·  点「刷新」重试"));
        TableKit::sync(table);
        return;
    }
    TableKit::notice(statusLabel, QStringLiteral("info"), QString());

    const auto keyword = filterEdit->text().trimmed();
    clearFilterButton->setVisible(!keyword.isEmpty());

    QList<AuditEntry> rows;
    for (const auto &entry : loaded.items) {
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

    TableKit::sync(table);
}

void AuditPage::clearAll()
{
    if (!service) {
        return;
    }
    if (!Library::Presentation::ConfirmDialog::ask(
            this, QStringLiteral("清空日志"),
            QStringLiteral("确定清空全部操作日志吗？此操作不可恢复。"),
            QStringLiteral("确认清空"), true)) {
        return;
    }
    const auto result = service->clear(session);
    TableKit::notice(statusLabel, result.ok ? QStringLiteral("ok")
                                            : QStringLiteral("err"), result.message);
    if (result.ok) {
        refresh();
    }
}

} // namespace Library::Presentation
