#ifndef LIBRARY_PRESENTATION_STATISTICSPAGE_H
#define LIBRARY_PRESENTATION_STATISTICSPAGE_H

// 队员 4：统计看板页面。
// 顶部 7 个指标卡 + 借阅趋势柱状图 + 热门图书/分类榜。
// 不依赖 Qt Charts，用 QPainter 自绘，避免给 CMake 增加额外模块。

#include "application/StatisticsApplicationService.h"
#include "common/Session.h"

#include <QDate>
#include <QList>
#include <QPair>
#include <QWidget>

class QComboBox;
class QGridLayout;
class QLabel;
class QTableWidget;

namespace Library::Presentation {

// 简单的月度/区间借阅趋势柱状图。
class TrendChart final : public QWidget
{
public:
    explicit TrendChart(QWidget *parent = nullptr);

    void setData(const QList<QPair<QDate, int>> &data);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QList<QPair<QDate, int>> points;
};

class StatisticsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit StatisticsPage(Application::StatisticsApplicationService *service, QWidget *parent = nullptr);

    void setSession(const Library::Session &session);

public slots:
    void refresh();

private:
    QLabel *addCard(QGridLayout *grid, int column, const QString &title);
    void fillTable(QTableWidget *table, const QList<QPair<QString, int>> &rows);

    Application::StatisticsApplicationService *service = nullptr;
    Library::Session session;
    QLabel *statusLabel = nullptr;
    QComboBox *rangeBox = nullptr;
    TrendChart *chart = nullptr;
    QTableWidget *topBooksTable = nullptr;
    QTableWidget *topCategoriesTable = nullptr;
    QLabel *topBooksHint = nullptr;
    QLabel *topCategoriesHint = nullptr;
    QLabel *values[7] = {};
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_STATISTICSPAGE_H
