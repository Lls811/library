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
#include "presentation/widgets/commonwidgets.h"

#include <QPoint>
#include <QRect>
#include <QString>

class QToolButton;
class QSizeGrip;
class QListWidget;
class QStackedWidget;
class QLabel;
class QWidget;
class QFrame;
class QHBoxLayout;
class QVBoxLayout;
class QLineEdit;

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
    std::function<bool()> configureDatabase;
    void expireSession();
    static constexpr int RestartLogin = 73;

public slots:
    void syncRemoteChanges(qint64 core, qint64 settings, qint64 notices, qint64 audit);
    void handleSyncError(const QString &message);
    void handleSyncRecovered();

private slots:
    void login();
    void logout();
    void changeOwnPassword();
    void refreshBooks();
    // kinds 表是分类的唯一真相；目录筛选/图书管理下拉/分类表格都从这里取数据源。
    void refreshCategorySources();
    void refreshLoans();
    void refreshDashboard();
    void refreshNotifications();
    void globalSearchRequested();
    void focusGlobalSearch();

private:
    void completeLogin(const Library::OperationResult &authentication, const Library::Session &session);
    void loadCatalog();
    int catalogRequest = 0;
    void loadData(const Library::OperationResult &startupResult,
                  const DataRevisions &initialRevisions,
                  const QString &revisionError);
    void refreshLoadedData();
    void buildLoginPage();
    void buildMainPage();
    void buildTitleBar(QVBoxLayout *root);
    void buildNavigation(QHBoxLayout *appLayout);
    void buildToolbar(QVBoxLayout *rightLayout);
    void updateBreadcrumb(int row);
    void updateNavigationIcons();
    void updateSessionIdentity();
    // 无边框登录壳：边缘拖拽缩放（QSizeGrip 处理右下角）。
    bool handleLoginResize(QObject *watched, QEvent *event);
    int loginEdgesAt(const QPoint &global) const;
    void closeDrawer();
    void showBookDrawer(int bookId);
    void showToast(const QString &text);
    DashboardPage *createDashboardPage();
    void showPage(int index);
    void showBorrowPage();
    void borrowFromDetail(int bookId);
    void reserveFromDetail(int bookId);
    void showBookLoans(int bookId);
    void editBookFromDetail(int bookId);
    void sendDueReminder();
    void error(const QString &message);
    void audit(const QString &action, const QString &detail = {});

    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

    QStackedWidget *pages = nullptr;
    QWidget *loginShell = nullptr;
    QFrame *loginTitleBar = nullptr;
    QSizeGrip *loginGrip = nullptr;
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

    // ---- 视觉稿框架控件 ----
    QWidget *mainShell = nullptr;
    QFrame *titleBar = nullptr;
    QFrame *navPanel = nullptr;
    QLabel *navGroup = nullptr;
    QFrame *navFoot = nullptr;
    QLabel *navUserName = nullptr;
    QLabel *navUserRole = nullptr;
    QLabel *navAvatar = nullptr;
    QLabel *profileAvatar = nullptr;
    QLabel *crumbPrefix = nullptr;
    QLabel *crumbLabel = nullptr;
    QFrame *globalSearchFrame = nullptr;
    QLineEdit *globalSearchEdit = nullptr;
    QFrame *drawerMask = nullptr;
    Library::Presentation::DetailDrawer *drawer = nullptr;
    Library::Presentation::Toast *toast = nullptr;
    QPoint dragOrigin;
    bool loginResizing = false;
    int loginResizeEdges = 0;
    QPoint loginResizeOrigin;
    QRect loginResizeGeometry;
};

#endif
