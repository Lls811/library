#ifndef LIBRARY_COMMON_DASHBOARDPAGE_H
#define LIBRARY_COMMON_DASHBOARDPAGE_H

#include "domain.h"
#include "library_api.h"

#include <QWidget>

class QLabel;
class QListWidget;

class DashboardPage final : public QWidget
{
    Q_OBJECT
public:
    DashboardPage(const Library::Session &session, const QList<Book> &books,
                  const QList<Loan> &loans, const QList<Reader> &readers,
                  QWidget *parent = nullptr);

    void refresh();

signals:
    void catalogRequested(const QString &query);
    void categoryRequested(const QString &category);
    void myLibraryRequested();
    void statisticsRequested();
    void bookManagementRequested();
    void circulationManagementRequested();
    void readerManagementRequested();
    void bookSelected(int bookId, const QString &category);

private:
    void buildUi();

    Library::Session session;
    const QList<Book> &books;
    const QList<Loan> &loans;
    const QList<Reader> &readers;
    QLabel *metricValues[4] = {nullptr, nullptr, nullptr, nullptr};
    QListWidget *categories = nullptr;
    QListWidget *recommendations = nullptr;
};

#endif
