#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "include/common/applicationcontext.h"
#include "include/common/dashboardpage.h"
#include "include/common/domain.h"
#include "include/common/loginpage.h"
#include "include/database/librarydatabase.h"
#include "include/team3_users/readermanagementpage.h"
#include "include/team3_users/workermanagementpage.h"
#include "include/team3_users/userservice.h"
#include "include/team3_users/workerservice.h"
#include "include/team1_books/bookpage.h"
#include "include/team1_books/bookservice.h"
#include "include/team1_books/kindpage.h"
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/informationservice.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/statisticsservice.h"
#include "include/team1_books/bookdetailpage.h"
#include "include/team1_books/bookspage.h"
#include "include/team2_circulation/borrowpage.h"

class QToolButton;
class QListWidget;
class QStackedWidget;
class QLabel;
class QWidget;
class QThread;
class DatabaseRevisionWatcher;
// 主窗口只负责界面展示、用户输入校验和业务流程编排。
// 领域数据由 domain.h 定义，数据库操作由 LibraryDatabase 完成。
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    // 登录页和主界面之间的状态切换。
    void login(); void logout();
    void changeOwnPassword();
    // 图书管理：查询、展示以及基本维护。
    void refreshBooks();
    // 借还管理：变更借阅状态并同步库存。
    void refreshLoans();
    void refreshDashboard();
    void refreshNotifications();

private:
    void loadData(); void saveData();
    bool reloadCoreData();
    void refreshLoadedData();
    void syncRemoteChanges(qint64 core, qint64 settings, qint64 notices, qint64 audit);
    void buildLoginPage(); void buildMainPage();
    DashboardPage *createDashboardPage();
    void showPage(int index);
    void showBorrowPage();
    void error(const QString &message);
    void audit(const QString &action, const QString &detail = {});
    QString bookTitle(int id) const; QString readerName(int id) const;

    // pages[0] 是登录页，pages[1] 是登录成功后创建的主页面。
    QStackedWidget *pages = nullptr;
    LoginPage *loginPage = nullptr;
    QListWidget *navigation = nullptr;
    QStackedWidget *mainContent = nullptr;
    DashboardPage *dashboardPage = nullptr;
    ReaderManagementPage *readerManagementPage = nullptr;
    WorkerManagementPage *workerManagementPage = nullptr;
    QToolButton *profileButton = nullptr;
    QLabel *notificationBadge = nullptr;
    Library::Team1::BooksPage *catalogPage = nullptr;
    Library::Team1::BookDetailPage *detailPage = nullptr;
    Library::Team1::BookPage *bookManagementPage = nullptr;
    Library::Team1::KindPage *kindPage = nullptr;
    QList<QWidget *> mainPages;
    Library::Team2::BorrowPage *borrowPage = nullptr;
    Library::Team4::NoticesPage *noticesPage = nullptr;
    // 这些列表是界面运行期间的工作数据；每次修改后由 saveData() 持久化。
    QList<Book> books; QList<Reader> readers; QList<Loan> loans;
    QList<Reservation> reservations;
    QList<Library::Kind> kinds;
    QList<Library::Worker> workers;
    int nextBookId = 1000; int nextReaderId = 1; int nextWorkerId = 10000;
    bool dataLoaded = false;
    QThread *syncThread = nullptr;
    DatabaseRevisionWatcher *revisionWatcher = nullptr;
    DataRevisions observedRevisions;
    Library::Team1::BookService bookService;
    Library::Team1::KindService kindService;
    Library::Team3::UserService userService;
    Library::Team3::WorkerService workerService;
    Library::Team4::StatisticsService statisticsService;
    Library::Team4::InformationService informationService;
    Library::Team4::NoticeService noticeService;
    Library::Team4::AuditLogService auditLogService;
    Library::Team2::BorrowService borrowService;
    ApplicationContext appContext;
    LibraryDatabase database;
};

#endif
