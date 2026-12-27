#ifndef LIBRARY_COMMON_DASHBOARDPAGE_H
#define LIBRARY_COMMON_DASHBOARDPAGE_H

#include "application/contracts/PresentationContracts.h"
#include "application/dto/DashboardSnapshot.h"
#include "common/Session.h"

#include <QWidget>

class QLabel;
class QListWidget;
class QTableWidget;
class QVBoxLayout;
class QFrame;

namespace Library::Presentation {
class StatCard;
class LineChartWidget;
class DonutChartWidget;
class PagerWidget;
}

class DashboardPage final : public QWidget
{
    Q_OBJECT
public:
    DashboardPage(const Library::Session &session, const Library::DashboardSnapshot &snapshot,
                  QWidget *parent = nullptr);

    void setData(const Library::DashboardSnapshot &snapshot);
    // 由 MainWindow 从应用层读模型注入，页面只做展示聚合，不写 SQL、不承载业务规则。
    void setLoanViews(const QList<Library::Application::LoanView> &views);
    void refresh();

signals:
    void catalogRequested(const QString &query);
    void categoryRequested(const QString &category);
    void myLibraryRequested();
    void statisticsRequested();
    void bookManagementRequested();
    void circulationManagementRequested();
    void readerManagementRequested();
    void staffManagementRequested();
    void settingsRequested();
    void auditRequested();
    void bookSelected(int bookId, const QString &category);
    void bookDrawerRequested(int bookId);

private:
    void buildUi();
    void buildStaffUi(QVBoxLayout *root);
    void buildReaderUi(QVBoxLayout *root);
    void refreshStaff();
    void refreshReader();

    Library::Session session;
    Library::DashboardSnapshot snapshot;
    QList<Library::Application::LoanView> loanViews;
    QLabel *metricValues[4] = {nullptr, nullptr, nullptr, nullptr};
    Library::Presentation::StatCard *metricCards[4] = {nullptr, nullptr, nullptr, nullptr};
    QListWidget *categories = nullptr;
    QListWidget *recommendations = nullptr;
    Library::Presentation::StatCard *readerOverviewCards[4] = {nullptr, nullptr, nullptr, nullptr};
    QLabel *subtitle = nullptr;
    QLabel *readerNotice = nullptr;
    QTableWidget *loanTable = nullptr;
    QFrame *todoBox = nullptr;
    Library::Presentation::LineChartWidget *trendChart = nullptr;
    Library::Presentation::DonutChartWidget *donutChart = nullptr;
    Library::Presentation::PagerWidget *loanPager = nullptr;
    QList<Library::Application::LoanView> displayedLoanViews;
    int loanPage = 1;
};

#endif
