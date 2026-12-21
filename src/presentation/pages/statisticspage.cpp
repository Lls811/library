#include "presentation/pages/statisticspage.h"

#include "application/StatisticsApplicationService.h"
#include "presentation/style/presentationstyle.h"

#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QTableWidget *createRankTable(const QStringList &headers)
{
    auto *table = new QTableWidget;
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setMinimumHeight(180);
    return table;
}

QLabel *createEmptyHint(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName(QStringLiteral("emptyHint"));
    label->setAlignment(Qt::AlignCenter);
    label->hide();
    return label;
}

} // namespace

namespace Library::Presentation {

TrendChart::TrendChart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(200);
}

void TrendChart::setData(const QList<QPair<QDate, int>> &data)
{
    points = data;
    update();
}

void TrendChart::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), Qt::white);

    painter.setPen(QPen(QColor("#E5E7EB"), 1));
    painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);

    if (points.isEmpty()) {
        painter.setPen(QColor("#9CA3AF"));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("暂无借阅数据"));
        return;
    }

    const QRectF plot = QRectF(rect()).adjusted(46, 18, -18, -34);

    int maxValue = 0;
    for (const auto &point : points) {
        maxValue = std::max(maxValue, point.second);
    }
    if (maxValue <= 0) {
        maxValue = 1;
    }

    for (int level = 0; level <= 4; ++level) {
        const double ratio = level / 4.0;
        const double y = plot.bottom() - plot.height() * ratio;
        painter.setPen(QPen(QColor("#EEF2F7"), 1));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        painter.setPen(QColor("#6B7280"));
        painter.drawText(QRectF(0, y - 8, 40, 16),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(qRound(maxValue * ratio)));
    }

    const int count = points.size();
    const double slot = plot.width() / count;
    const double barWidth = std::max(2.0, slot * 0.55);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#3B82F6"));
    for (int index = 0; index < count; ++index) {
        const double height = plot.height() * points.at(index).second / double(maxValue);
        if (height <= 0) {
            continue;
        }
        const QRectF bar(plot.left() + slot * index + (slot - barWidth) / 2.0,
                         plot.bottom() - height,
                         barWidth,
                         height);
        painter.drawRoundedRect(bar, 2, 2);
    }

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QColor("#6B7280"));
    const int step = std::max(1, count / 7);
    for (int index = 0; index < count; index += step) {
        const double centerX = plot.left() + slot * index + slot / 2.0;
        painter.drawText(QRectF(centerX - 24, plot.bottom() + 8, 48, 18),
                         Qt::AlignHCenter,
                         points.at(index).first.toString(QStringLiteral("MM-dd")));
    }
}

StatisticsPage::StatisticsPage(Application::StatisticsApplicationService *service, QWidget *parent)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(16);

    // 标题 + 说明 + 区间/刷新
    auto *header = new QHBoxLayout;
    header->setSpacing(12);
    header->addWidget(Style::makeHeader(
        QStringLiteral("统计看板"),
        QStringLiteral("馆藏、借阅与逾期的整体情况；数据来自图书与借还模块，点「刷新」获取最新结果。")));
    header->addStretch();

    rangeBox = new QComboBox;
    rangeBox->addItem(QStringLiteral("近 7 天"), 7);
    rangeBox->addItem(QStringLiteral("近 30 天"), 30);
    rangeBox->addItem(QStringLiteral("近 90 天"), 90);
    rangeBox->setCurrentIndex(1);

    auto *refreshButton = Style::makeButton(QStringLiteral("刷新"), QStringLiteral("primary"));

    header->addWidget(new QLabel(QStringLiteral("统计区间")));
    header->addWidget(rangeBox);
    header->addWidget(refreshButton);
    root->addLayout(header);

    // 指标卡
    auto *cardGrid = new QGridLayout;
    cardGrid->setHorizontalSpacing(12);
    values[0] = addCard(cardGrid, 0, QStringLiteral("图书种类"));
    values[1] = addCard(cardGrid, 1, QStringLiteral("藏书总量"));
    values[2] = addCard(cardGrid, 2, QStringLiteral("可借册数"));
    values[3] = addCard(cardGrid, 3, QStringLiteral("已借册数"));
    values[4] = addCard(cardGrid, 4, QStringLiteral("逾期记录"));
    values[5] = addCard(cardGrid, 5, QStringLiteral("注册读者"));
    values[6] = addCard(cardGrid, 6, QStringLiteral("在岗馆员"));
    root->addLayout(cardGrid);

    // 趋势图
    auto *chartTitle = new QLabel(QStringLiteral("借阅趋势"));
    chartTitle->setObjectName(QStringLiteral("sectionTitle"));
    root->addWidget(chartTitle);
    chart = new TrendChart;
    root->addWidget(chart, 1);

    // 热门榜
    auto *tables = new QHBoxLayout;
    tables->setSpacing(12);

    auto *booksBox = new QGroupBox(QStringLiteral("热门图书 Top10"));
    auto *booksLayout = new QVBoxLayout(booksBox);
    topBooksTable = createRankTable(
        {QStringLiteral("排名"), QStringLiteral("书名"), QStringLiteral("借阅次数")});
    topBooksHint = createEmptyHint(QStringLiteral("暂无借阅记录，借出图书后这里会自动统计。"));
    booksLayout->addWidget(topBooksTable);
    booksLayout->addWidget(topBooksHint);

    auto *kindsBox = new QGroupBox(QStringLiteral("热门分类 Top10"));
    auto *kindsLayout = new QVBoxLayout(kindsBox);
    topCategoriesTable = createRankTable(
        {QStringLiteral("排名"), QStringLiteral("分类"), QStringLiteral("借阅次数")});
    topCategoriesHint = createEmptyHint(QStringLiteral("暂无分类统计数据。"));
    kindsLayout->addWidget(topCategoriesTable);
    kindsLayout->addWidget(topCategoriesHint);

    tables->addWidget(booksBox);
    tables->addWidget(kindsBox);
    root->addLayout(tables);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("pageSubtitle"));
    root->addWidget(statusLabel);

    connect(refreshButton, &QPushButton::clicked, this, &StatisticsPage::refresh);
    connect(rangeBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &StatisticsPage::refresh);

    refresh();
}

QLabel *StatisticsPage::addCard(QGridLayout *grid, int column, const QString &title)
{
    auto *frame = new QFrame;
    frame->setObjectName(QStringLiteral("statCard"));

    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(2);

    auto *caption = new QLabel(title);
    caption->setObjectName(QStringLiteral("statCaption"));

    auto *value = new QLabel(QStringLiteral("--"));
    value->setObjectName(QStringLiteral("statValue"));

    layout->addWidget(caption);
    layout->addWidget(value);
    grid->addWidget(frame, 0, column);
    return value;
}

void StatisticsPage::fillTable(QTableWidget *table, const QList<QPair<QString, int>> &rows)
{
    if (!table) {
        return;
    }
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
}

void StatisticsPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void StatisticsPage::refresh()
{
    if (!service) {
        return;
    }
    const auto summary = service->summary(session);
    if (!summary.ok) {
        if (statusLabel) statusLabel->setText(summary.message);
        return;
    }
    const auto &statistics = summary.items.first();

    values[0]->setText(QString::number(statistics.totalTitles));
    values[1]->setText(QString::number(statistics.totalCopies));
    values[2]->setText(QString::number(statistics.availableCopies));
    values[3]->setText(QString::number(statistics.borrowedCopies));
    values[4]->setText(QString::number(statistics.overdueLoans));
    values[5]->setText(QString::number(statistics.registeredReaders));
    values[6]->setText(QString::number(statistics.activeWorkers));

    const int days = rangeBox ? rangeBox->currentData().toInt() : 30;
    const auto trend = service->dailyBorrows(session, days);
    if (!trend.ok) {
        if (statusLabel) statusLabel->setText(trend.message);
        chart->setData({});
    } else {
        chart->setData(trend.items);
    }

    const auto topBooksResult = service->topBooks(session, 10);
    const auto topCategoriesResult = service->topCategories(session, 10);
    if (!topBooksResult.ok || !topCategoriesResult.ok) {
        if (statusLabel) {
            statusLabel->setText(!topBooksResult.ok ? topBooksResult.message
                                                    : topCategoriesResult.message);
        }
        return;
    }
    if (statusLabel) statusLabel->clear();

    fillTable(topBooksTable, topBooksResult.items);
    const bool hasBooks = !topBooksResult.items.isEmpty();
    if (topBooksTable) topBooksTable->setVisible(hasBooks);
    if (topBooksHint) topBooksHint->setVisible(!hasBooks);

    fillTable(topCategoriesTable, topCategoriesResult.items);
    const bool hasCategories = !topCategoriesResult.items.isEmpty();
    if (topCategoriesTable) topCategoriesTable->setVisible(hasCategories);
    if (topCategoriesHint) topCategoriesHint->setVisible(!hasCategories);
}

} // namespace Library::Presentation
