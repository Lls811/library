#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "application/ApplicationServices.h"
#include "common/ApplicationContext.h"
#include "common/DataRevisions.h"
#include "presentation/pages/auditpage.h"
#include "presentation/pages/bookdetailpage.h"
#include "presentation/pages/bookpage.h"
#include "presentation/pages/bookspage.h"
#include "presentation/pages/borrowpage.h"
#include "presentation/pages/dashboardpage.h"
#include "presentation/pages/kindpage.h"
#include "presentation/pages/loginpage.h"
#include "presentation/pages/noticespage.h"
#include "presentation/pages/readermanagementpage.h"
#include "presentation/pages/settingspage.h"
#include "presentation/pages/statisticspage.h"
#include "presentation/pages/workermanagementpage.h"

#include <QString>

class QToolButton;
class QListWidget;
class QStackedWidget;
class QLabel;
class QWidget;

// 主窗口：只负责页面编排、导航和事件转发，业务服务由组合根注入。
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(const Library::Application::ServiceRegistry &services,
               const Library::OperationResult &startupResult,
               const DataRevisions &initialRevisions,
               const QString &revisionError, QWidget *parent = nullptr);
    ~MainWindow() override;

public slots:
    void syncRemoteChanges(qint64 core, qint64 settings, qint64 notices, qint64 audit);
    void handleSyncError(const QString &message);
    void handleSyncRecovered();

private slots:
    void login();
    void logout();
    void changeOwnPassword();
    void refreshBooks();
    void refreshLoans();
    void refreshDashboard();
    void refreshNotifications();

private:
    void loadData(const Library::OperationResult &startupResult,
                  const DataRevisions &initialRevisions,
                  const QString &revisionError);
    void refreshLoadedData();
    void buildLoginPage();
    void buildMainPage();
    DashboardPage *createDashboardPage();
    void showPage(int index);
    void showBorrowPage();
    void error(const QString &message);
    void audit(const QString &action, const QString &detail = {});

    QStackedWidget *pages = nullptr;
    LoginPage *loginPage = nullptr;
    QListWidget *navigation = nullptr;
    QStackedWidget *mainContent = nullptr;
    DashboardPage *dashboardPage = nullptr;
    ReaderManagementPage *readerManagementPage = nullptr;
    WorkerManagementPage *workerManagementPage = nullptr;
    QToolButton *profileButton = nullptr;
    QLabel *notificationBadge = nullptr;
    Library::Presentation::BooksPage *catalogPage = nullptr;
    Library::Presentation::BookDetailPage *detailPage = nullptr;
    Library::Presentation::BookPage *bookManagementPage = nullptr;
    Library::Presentation::KindPage *kindPage = nullptr;
    QList<QWidget *> mainPages;
    Library::Presentation::BorrowPage *borrowPage = nullptr;
    Library::Presentation::StatisticsPage *statisticsPage = nullptr;
    Library::Presentation::SettingsPage *settingsPage = nullptr;
    Library::Presentation::NoticesPage *noticesPage = nullptr;
    Library::Presentation::AuditPage *auditPage = nullptr;
    bool dataLoaded = false;
    DataRevisions observedRevisions;
    QString lastDataError;
    ApplicationContext appContext;
    Library::Application::ServiceRegistry services;
};

#endif
