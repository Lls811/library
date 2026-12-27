#include "presentation/pages/statisticspage.h"

#include "presentation/style/presentationstyle.h"
#include "presentation/style/styletokens.h"
#include "presentation/widgets/chartwidget.h"
#include "presentation/widgets/statcard.h"
#include "presentation/widgets/tablekit.h"

#include <QButtonGroup>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace Library::Presentation {
namespace {

QFrame *makeChartCard(const QString &title, QWidget *chart, int minHeight = 230)
{
    auto *card = new QFrame;
    card->setObjectName(QStringLiteral("uiCard"));
    card->setMinimumHeight(minHeight);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 16, 18, 16);
    layout->setSpacing(10);
    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName(QStringLiteral("uiSectionTitle"));
    layout->addWidget(titleLabel);
    layout->addWidget(chart, 1);
    auto *empty = new QLabel(QStringLiteral("暂无数据，产生借阅记录后会自动统计。"), card);
    empty->setObjectName(QStringLiteral("emptyState"));
    empty->setAlignment(Qt::AlignCenter);
    empty->hide();
    layout->addWidget(empty);
    return card;
}

void setChartEmpty(QFrame *card, bool empty)
{
    if (!card) return;
    auto *hint = card->findChild<QLabel *>(QStringLiteral("emptyState"));
    if (hint) hint->setVisible(empty);
}

QTableWidget *makeRankTable(const QStringList &headers)
{
    auto *table = new QTableWidget;
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setMinimumHeight(150);
    TableKit::apply(table);
    return table;
}

} // namespace

StatisticsPage::StatisticsPage(Application::IStatisticsFacade *service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    content->setMinimumWidth(760); // 1000px 以下窗口自动收敛为横向滚动
    outer->addWidget(scroll);

    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // 标题 + 时间范围筛选（uiChip）
    auto *header = new QHBoxLayout;
    header->setSpacing(8);
    header->addWidget(Style::makeHeader(
        QStringLiteral("统计看板"),
        QStringLiteral("借阅趋势、分类占比、热门图书与逾期情况；数据来自图书与借还模块。")), 1);
    rangeGroup = new QButtonGroup(this);
    rangeGroup->setExclusive(true);
    const QList<QPair<QString, int>> ranges = {
        {QStringLiteral("近 7 天"), 7}, {QStringLiteral("近 30 天"), 30},
        {QStringLiteral("近 90 天"), 90}};
    for (const auto &range : ranges) {
        auto *chip = new QPushButton(range.first);
        chip->setObjectName(QStringLiteral("uiChip"));
        chip->setCheckable(true);
        chip->setFixedHeight(28);
        chip->setProperty("active", range.second == rangeDays
                                       ? QStringLiteral("true") : QStringLiteral("false"));
        chip->setChecked(range.second == rangeDays);
        rangeGroup->addButton(chip, range.second);
        header->addWidget(chip);
        connect(chip, &QPushButton::clicked, this, [this, days = range.second] {
            applyRange(days);
        });
    }
    root->addLayout(header);

    // 7 张公共 StatCard
    auto *cardGrid = new QGridLayout;
    cardGrid->setHorizontalSpacing(14);
    cardGrid->setVerticalSpacing(14);
    const QStringList captions = {
        QStringLiteral("图书种类"), QStringLiteral("藏书总量"),
        QStringLiteral("可借册数"), QStringLiteral("已借册数"),
        QStringLiteral("逾期记录"), QStringLiteral("注册读者"),
        QStringLiteral("在岗馆员")};
    const QStringList icons = {QStringLiteral("种"), QStringLiteral("册"),
                               QStringLiteral("可"), QStringLiteral("借"),
                               QStringLiteral("逾"), QStringLiteral("读"),
                               QStringLiteral("员")};
    for (int i = 0; i < 7; ++i) {
        cards[i] = new StatCard;
        cards[i]->setCaption(captions.at(i));
        cards[i]->setIconText(icons.at(i));
        cards[i]->setDelta(QStringLiteral("来自统计服务实时数据"));
        if (i == 4) cards[i]->setTone(StatCard::Tone::Alert);
        cardGrid->addWidget(cards[i], i / 4, i % 4);
    }
    root->addLayout(cardGrid);

    // 五类自绘图表：折线 ×2 / 环形 / 横向条 / 纵向条
    trendChart = new LineChartWidget;
    cumulativeChart = new LineChartWidget;
    cumulativeChart->setColor(Tokens::Warning);
    categoryChart = new DonutChartWidget;
    topBooksChart = new HBarChartWidget;
    recentChart = new VBarChartWidget;

    trendCard = makeChartCard(QStringLiteral("每日借阅趋势"), trendChart);
    categoryCard = makeChartCard(QStringLiteral("分类借阅占比"), categoryChart);
    topBooksCard = makeChartCard(QStringLiteral("热门图书 Top10"), topBooksChart, 300);
    recentCard = makeChartCard(QStringLiteral("近 7 日借阅对比"), recentChart);
    cumulativeCard = makeChartCard(QStringLiteral("累计借阅趋势"), cumulativeChart);

    auto *chartsTop = new QHBoxLayout;
    chartsTop->setSpacing(14);
    chartsTop->addWidget(trendCard, 1);
    chartsTop->addWidget(categoryCard, 1);
    root->addLayout(chartsTop);

    auto *chartsBottom = new QHBoxLayout;
    chartsBottom->setSpacing(14);
    chartsBottom->addWidget(topBooksCard, 1);
    chartsBottom->addWidget(recentCard, 1);
    chartsBottom->addWidget(cumulativeCard, 1);
    root->addLayout(chartsBottom);

    // 排名明细表：统一表头 / 排序 / 分页 / 空态
    auto *tables = new QHBoxLayout;
    tables->setSpacing(14);
    auto *booksBox = new QGroupBox(QStringLiteral("热门图书明细"));
    auto *booksLayout = new QVBoxLayout(booksBox);
    topBooksTable = makeRankTable(
        {QStringLiteral("排名"), QStringLiteral("书名"), QStringLiteral("借阅次数")});
    booksLayout->addWidget(topBooksTable);
    TableKit::attachPager(booksLayout, topBooksTable, 10,
                          QStringLiteral("暂无借阅记录，借出图书后这里会自动统计。"));

    auto *kindsBox = new QGroupBox(QStringLiteral("热门分类明细"));
    auto *kindsLayout = new QVBoxLayout(kindsBox);
    topCategoriesTable = makeRankTable(
        {QStringLiteral("排名"), QStringLiteral("分类"), QStringLiteral("借阅次数")});
    kindsLayout->addWidget(topCategoriesTable);
    TableKit::attachPager(kindsLayout, topCategoriesTable, 10,
                          QStringLiteral("暂无分类统计数据。"));
    tables->addWidget(booksBox);
    tables->addWidget(kindsBox);
    root->addLayout(tables);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("uiNoticeBar"));
    statusLabel->hide();
    root->addWidget(statusLabel);

    scroll->setWidget(content);
    if (loadOnCreate) refresh();
}

void StatisticsPage::applyRange(int days)
{
    rangeDays = days;
    if (rangeGroup) {
        auto *selected = rangeGroup->button(days);
        for (auto *button : rangeGroup->buttons()) {
            button->setProperty("active", button == selected
                                             ? QStringLiteral("true") : QStringLiteral("false"));
            button->style()->unpolish(button);
            button->style()->polish(button);
        }
    }
    refresh();
}

void StatisticsPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void StatisticsPage::fillTable(QTableWidget *table, const QList<QPair<QString, int>> &rows)
{
    if (!table) return;
    table->setRowCount(rows.size());
    for (int row = 0; row < rows.size(); ++row) {
        auto *rank = new QTableWidgetItem(QString::number(row + 1));
        rank->setTextAlignment(Qt::AlignCenter);
        auto *name = new QTableWidgetItem(rows.at(row).first);
        auto *count = new QTableWidgetItem(QString::number(rows.at(row).second));
        count->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 0, rank);
        table->setItem(row, 1, name);
        table->setItem(row, 2, count);
    }
    TableKit::sync(table);
}

void StatisticsPage::applyDailyTrend(const QList<QPair<QDate, int>> &items)
{
    QVector<double> values;
    QStringList labels, recentLabels;
    values.reserve(items.size());
    const int step = qMax(1, items.size() / 7);
    for (int i = 0; i < items.size(); ++i) {
        values.append(items.at(i).second);
        labels.append(i % step == 0
                          ? items.at(i).first.toString(QStringLiteral("MM-dd"))
                          : QString());
    }
    QVector<double> cumulative;
    cumulative.reserve(values.size());
    double running = 0;
    for (double value : values) {
        running += value;
        cumulative.append(running);
    }
    const int recentCount = qMin(7, values.size());
    QVector<double> recent;
    for (int i = values.size() - recentCount; i < values.size(); ++i) {
        recent.append(values.at(i));
        recentLabels.append(items.at(i).first.toString(QStringLiteral("MM-dd")));
    }
    int peakIndex = -1;
    double peak = -1;
    for (int i = 0; i < recent.size(); ++i) {
        if (recent.at(i) > peak) { peak = recent.at(i); peakIndex = i; }
    }
    trendChart->setValues(values);
    trendChart->setLabels(labels);
    cumulativeChart->setValues(cumulative);
    cumulativeChart->setLabels(labels);
    recentChart->setValues(recent);
    recentChart->setLabels(recentLabels);
    recentChart->setHighlight(peakIndex);
    setChartEmpty(trendCard, values.isEmpty());
    setChartEmpty(cumulativeCard, cumulative.isEmpty());
    setChartEmpty(recentCard, recent.isEmpty());
}

void StatisticsPage::applyCategories(const QList<QPair<QString, int>> &items, double rangeTotal)
{
    static const QColor palette[] = {Tokens::Series1, Tokens::Series2, Tokens::Series3,
                                    Tokens::Series4, Tokens::Series5};
    QVector<DonutChartWidget::Segment> segments;
    const int count = qMin(5, items.size());
    for (int i = 0; i < count; ++i) {
        segments.append({items.at(i).first, double(items.at(i).second), palette[i]});
    }
    categoryChart->setSegments(segments);
    categoryChart->setCenter(QString::number(qRound(rangeTotal)),
                             QStringLiteral("近 %1 天借阅次数").arg(rangeDays));
    setChartEmpty(categoryCard, segments.isEmpty());
}

void StatisticsPage::applyTopBooks(const QList<QPair<QString, int>> &items)
{
    QVector<HBarChartWidget::Row> rows;
    for (const auto &item : items) {
        rows.append({item.first, double(item.second), QString::number(item.second)});
    }
    topBooksChart->setRows(rows);
    setChartEmpty(topBooksCard, rows.isEmpty());
}

void StatisticsPage::showFailure(const QString &message)
{
    TableKit::notice(statusLabel, QStringLiteral("err"),
                     message.isEmpty() ? QString()
                                       : message + QStringLiteral("  ·  切换时间范围可重试"));
}

void StatisticsPage::refresh()
{
    if (!service) return;
    const auto summary = service->summary(session);
    if (!summary.ok) {
        showFailure(summary.message);
        return;
    }
    const auto &s = summary.items.first();
    const qint64 metricValues[7] = {
        s.totalTitles, s.totalCopies, s.availableCopies, s.borrowedCopies,
        s.overdueLoans, s.registeredReaders, s.activeWorkers};
    for (int i = 0; i < 7; ++i) {
        if (cards[i]) cards[i]->setValue(metricValues[i]);
    }

    double rangeTotal = 0;
    const auto trend = service->dailyBorrows(session, rangeDays);
    if (!trend.ok) {
        applyDailyTrend({});
        showFailure(trend.message);
    } else {
        for (const auto &point : trend.items) rangeTotal += point.second;
        applyDailyTrend(trend.items);
        showFailure(QString());
    }

    const auto topBooksResult = service->topBooks(session, 10);
    const auto topCategoriesResult = service->topCategories(session, 10);
    if (!topBooksResult.ok || !topCategoriesResult.ok) {
        showFailure(!topBooksResult.ok ? topBooksResult.message
                                       : topCategoriesResult.message);
        return;
    }
    fillTable(topBooksTable, topBooksResult.items);
    fillTable(topCategoriesTable, topCategoriesResult.items);
    applyTopBooks(topBooksResult.items);
    applyCategories(topCategoriesResult.items, rangeTotal);
}

} // namespace Library::Presentation
