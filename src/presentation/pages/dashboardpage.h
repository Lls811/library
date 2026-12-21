#ifndef LIBRARY_COMMON_DASHBOARDPAGE_H
#define LIBRARY_COMMON_DASHBOARDPAGE_H

#include "application/dto/DashboardSnapshot.h"
#include "common/Session.h"

#include <QWidget>

class QLabel;
class QListWidget;

class DashboardPage final : public QWidget
{
    Q_OBJECT
public:
    DashboardPage(const Library::Session &session, const Library::DashboardSnapshot &snapshot,
                  QWidget *parent = nullptr);

    void setData(const Library::DashboardSnapshot &snapshot);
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

private:
    void buildUi();

    Library::Session session;
    Library::DashboardSnapshot snapshot;
    QLabel *metricValues[4] = {nullptr, nullptr, nullptr, nullptr};
    QListWidget *categories = nullptr;
    QListWidget *recommendations = nullptr;
};

#endif
