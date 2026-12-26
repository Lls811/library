#include "presentation/widgets/tablekit.h"

#include "presentation/widgets/commonwidgets.h"

#include <QBrush>
#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QStyle>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

namespace Library::Presentation {
namespace {

constexpr int kRowHeight = 38;
constexpr int kHeaderHeight = 38;
// 提示条展示时长：成功转瞬即逝，错误留出足够阅读时间，但都不长期占用版面。
constexpr int kNoticeOkMs = 3500;
constexpr int kNoticeInfoMs = 5000;
constexpr int kNoticeWarnMs = 6000;
constexpr int kNoticeErrMs = 8000;
constexpr int kBadgeColumnPadding = 20;

} // namespace

namespace TableKit {

void apply(QTableWidget *table, bool sortable)
{
    if (!table || table->property("tableKitApplied").toBool()) {
        return;
    }
    table->setProperty("tableKitApplied", true);
    table->setProperty("tableKitSortable", sortable);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(false); // 交替底色由 table.qss 统一为白
    table->setShowGrid(false);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(kRowHeight);
    table->horizontalHeader()->setFixedHeight(kHeaderHeight);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setSortIndicatorShown(sortable);
    table->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder);
    table->setAttribute(Qt::WA_StyledBackground, true);

    if (!sortable) {
        return;
    }
    // 手动排序：不启用 QTableWidget 的自动排序，避免页面填充数据时行序被重排。
    auto *header = table->horizontalHeader();
    QObject::connect(header, &QHeaderView::sectionClicked, table,
                     [table, header](int column) {
        Qt::SortOrder order = Qt::AscendingOrder;
        if (header->sortIndicatorSection() == column
            && header->sortIndicatorOrder() == Qt::AscendingOrder) {
            order = Qt::DescendingOrder;
        }
        table->sortItems(column, order);
        header->setSortIndicator(column, order);
    });
}

void setRowKey(QTableWidget *table, int row, int key)
{
    if (!table) return;
    auto *item = table->item(row, 0);
    if (!item) {
        item = new QTableWidgetItem;
        table->setItem(row, 0, item);
    }
    item->setData(Qt::UserRole, key);
}

int rowKey(const QTableWidget *table, int row)
{
    if (!table || row < 0) return -1;
    const auto *item = table->item(row, 0);
    if (!item) return row;
    const QVariant key = item->data(Qt::UserRole);
    return key.isValid() ? key.toInt() : row;
}

void setBadge(QTableWidget *table, int row, int column,
              StatusBadge::Tone tone, const QString &text)
{
    if (!table) {
        return;
    }
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(Qt::AlignCenter);
    // cellWidget 的容器背景是透明的，QTableWidget 仍会绘制底层 item 文本。
    // 「已逾期 N 天」这类较长状态会与徽标文字叠在一起，因此只保留文本数据、
    // 把前景设为透明，显示完全交给 StatusBadge。
    item->setForeground(QBrush(QColor(0, 0, 0, 0)));
    table->setItem(row, column, item);

    auto *badge = new StatusBadge(tone, text, table);
    auto *holder = new QWidget(table);
    holder->setObjectName(QStringLiteral("uiBadgeCell"));
    holder->setAttribute(Qt::WA_StyledBackground, true);
    auto *holderLayout = new QHBoxLayout(holder);
    holderLayout->setContentsMargins(8, 0, 8, 0);
    holderLayout->setSpacing(0);
    holderLayout->addWidget(badge, 0, Qt::AlignCenter);
    table->setCellWidget(row, column, holder);

    // 状态列过窄时徽标会被挤压到与相邻列/底层文本重叠，按徽标实际宽度留足空间。
    const int needed = badge->sizeHint().width() + kBadgeColumnPadding;
    if (table->columnWidth(column) < needed) {
        table->setColumnWidth(column, needed);
    }
}

void attachPager(QVBoxLayout *layout, QTableWidget *table, int pageSize,
                 const QString &emptyText)
{
    if (!layout || !table) {
        return;
    }
    QLabel *hint = nullptr;
    if (!emptyText.isEmpty()) {
        hint = new QLabel(emptyText);
        hint->setObjectName(QStringLiteral("emptyHint"));
        hint->setAlignment(Qt::AlignCenter);
        hint->setWordWrap(true);
        hint->hide();
        layout->addWidget(hint);
    }
    auto *pager = new PagerWidget;
    layout->addWidget(pager);
    auto *paginator = new TablePaginator(table, pager, table);
    paginator->setPageSize(pageSize);
    if (hint) {
        paginator->setEmptyHint(hint, emptyText);
    }
}

void sync(QTableWidget *table)
{
    if (!table) {
        return;
    }
    const auto paginators = table->findChildren<TablePaginator *>();
    for (auto *paginator : paginators) {
        paginator->refresh();
    }
}

int noticeDuration(const QString &tone)
{
    if (tone == QStringLiteral("ok")) return kNoticeOkMs;
    if (tone == QStringLiteral("info")) return kNoticeInfoMs;
    if (tone == QStringLiteral("warn")) return kNoticeWarnMs;
    return kNoticeErrMs;
}

void notice(QLabel *label, const QString &tone, const QString &text)
{
    notice(label, tone, text, noticeDuration(tone));
}

void notice(QLabel *label, const QString &tone, const QString &text, int milliseconds)
{
    if (!label) {
        return;
    }
    label->setObjectName(QStringLiteral("uiNoticeBar"));
    label->setProperty("tone", tone);
    label->setText(text);
    label->setWordWrap(true);
    label->style()->unpolish(label);
    label->style()->polish(label);
    label->setVisible(!text.isEmpty());

    // 每条提示条挂一个可重启的单次计时器：新消息自动取消上一条的消失动作。
    auto *timer = label->findChild<QTimer *>(QStringLiteral("uiNoticeTimer"));
    if (!timer) {
        timer = new QTimer(label);
        timer->setObjectName(QStringLiteral("uiNoticeTimer"));
        timer->setSingleShot(true);
        QObject::connect(timer, &QTimer::timeout, label, [label] {
            label->clear();
            label->hide();
        });
    }
    if (text.isEmpty()) {
        timer->stop();
        return;
    }
    timer->start(qMax(100, milliseconds));
}

} // namespace TableKit

TablePaginator::TablePaginator(QTableWidget *table, PagerWidget *pager, QObject *parent)
    : QObject(parent), table(table), pager(pager)
{
    if (pager) {
        connect(pager, &PagerWidget::pageRequested, this, [this](int page) {
            current = page;
            applyPage();
        });
    }
    // 表头排序会真正移动行，排在排序之后重新套用当前页的隐藏状态。
    if (table && table->horizontalHeader()) {
        connect(table->horizontalHeader(), &QHeaderView::sectionClicked,
                this, [this](int) {
            QTimer::singleShot(0, this, [this] { applyPage(); });
        });
    }
}

void TablePaginator::setPageSize(int size)
{
    pageSize = qMax(1, size);
    applyPage();
}

void TablePaginator::setEmptyHint(QLabel *hint, const QString &text)
{
    emptyHint = hint;
    emptyText = text;
}

void TablePaginator::refresh()
{
    applyPage();
}

void TablePaginator::applyPage()
{
    if (!table) {
        return;
    }
    const int rows = table->rowCount();
    const int pageCount = qMax(1, (rows + pageSize - 1) / pageSize);
    current = qBound(1, current, pageCount);
    const int first = (current - 1) * pageSize;
    for (int row = 0; row < rows; ++row) {
        table->setRowHidden(row, row < first || row >= first + pageSize);
    }
    const int visible = qMin(pageSize, qMax(0, rows - first));
    if (pager) {
        pager->setSummary(QStringLiteral("显示 %1-%2 / 共 %3 条")
                              .arg(rows == 0 ? 0 : first + 1)
                              .arg(first + visible)
                              .arg(rows));
        pager->setPage(current, pageCount);
    }
    if (emptyHint) {
        if (rows == 0) {
            if (!emptyText.isEmpty()) emptyHint->setText(emptyText);
            emptyHint->show();
        } else {
            emptyHint->hide();
        }
    }
}

} // namespace Library::Presentation
