#ifndef LIBRARY_PRESENTATION_STATISTICSPAGE_H
#define LIBRARY_PRESENTATION_STATISTICSPAGE_H

// 统计看板：7 张公共 StatCard + 五类自绘图表（折线×2 / 环形 / 横向条 / 纵向条）
// + 排名明细表（统一分页 / 空态 / 失败态）+ 时间范围筛选。
// 所有数据来自 StatisticsApplicationService，不编造、不写 SQL。

#include "application/contracts/PresentationContracts.h"
#include "common/Session.h"

#include <QWidget>

class QButtonGroup;
class QFrame;
class QLabel;
class QTableWidget;

namespace Library::Presentation {

class StatCard;
class LineChartWidget;
class DonutChartWidget;
class HBarChartWidget;
class VBarChartWidget;

class StatisticsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit StatisticsPage(Application::IStatisticsFacade *service,
                            QWidget *parent = nullptr, bool loadOnCreate = true);

    void setSession(const Library::Session &session);

public slots:
    void refresh();

private:
    void applyRange(int days);
    void fillTable(QTableWidget *table, const QList<QPair<QString, int>> &rows);
    void applyDailyTrend(const QList<QPair<QDate, int>> &items);
    void applyCategories(const QList<QPair<QString, int>> &items, double rangeTotal);
    void applyTopBooks(const QList<QPair<QString, int>> &items);
    void showFailure(const QString &message);

    Application::IStatisticsFacade *service = nullptr;
    Library::Session session;
    int rangeDays = 30;

    QLabel *statusLabel = nullptr;
    QButtonGroup *rangeGroup = nullptr;
    StatCard *cards[7] = {};

    LineChartWidget *trendChart = nullptr;
    LineChartWidget *cumulativeChart = nullptr;
    DonutChartWidget *categoryChart = nullptr;
    HBarChartWidget *topBooksChart = nullptr;
    VBarChartWidget *recentChart = nullptr;
    QFrame *trendCard = nullptr;
    QFrame *categoryCard = nullptr;
    QFrame *topBooksCard = nullptr;
    QFrame *recentCard = nullptr;
    QFrame *cumulativeCard = nullptr;

    QTableWidget *topBooksTable = nullptr;
    QTableWidget *topCategoriesTable = nullptr;
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_STATISTICSPAGE_H
