#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "include/common/applicationcontext.h"
#include "include/common/domain.h"
#include "include/database/librarydatabase.h"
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

class QComboBox;
class QToolButton;
class QLineEdit;
class QListWidget;
class QStackedWidget;
class QTableWidget;
class QLabel;
class QWidget;

namespace Library::Team4 {
class TrendChart;
}
// 主窗口只负责界面展示、用户输入校验和业务流程编排。
// 领域数据由 domain.h 定义，数据库操作由 LibraryDatabase 完成。
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    // 登录页和主界面之间的状态切换。
    void login(); void logout();
    void changeOwnPassword();
    // 图书管理：查询、展示以及基本维护。
    void refreshBooks();
    // 读者管理：维护借阅人基础资料。
    void refreshReaders(); void addReader(); void editReader();
    void toggleReaderEnabled(); void toggleReaderBlacklist(); void changeReaderPassword();
    // 馆员管理：维护馆员账号、角色和状态。
    void refreshWorkers(); void addWorker(); void editWorker();
    void toggleWorkerEnabled(); void changeWorkerPassword();
    // 借还管理：变更借阅状态并同步库存。
    void refreshLoans();
    void refreshDashboard();

private:
    void loadData(); void saveData();
    void buildLoginPage(); void buildMainPage();
    QWidget *readersPage(); QWidget *workersPage();
    QWidget *dashboardPage();
    void showPage(int index);
    void navigateToPage(int pageIndex);
    void setPageVisible(int pageIndex, bool visible);
    void updateGroupVisibility();
    void error(const QString &message);
    void audit(const QString &action, const QString &detail = {});
    Reader *selectedReader(); Library::Worker *selectedWorker();
    QString bookTitle(int id) const; QString readerName(int id) const;

    // pages[0] 是登录页，pages[1] 是登录成功后创建的主页面。
    QStackedWidget *pages = nullptr; QLineEdit *username = nullptr; QLineEdit *password = nullptr;
    QListWidget *navigation = nullptr;
    QStackedWidget *mainContent = nullptr;
    QLabel *dashboardValues[4] = {nullptr, nullptr, nullptr, nullptr};
    QLabel *dashboardCaptions[4] = {nullptr, nullptr, nullptr, nullptr};
    QListWidget *dashboardLatest = nullptr;
    QLabel *dashboardCategoryEmpty = nullptr;
    QLabel *dashboardLatestEmpty = nullptr;
    QListWidget *dashboardCategories = nullptr;
    QToolButton *profileButton = nullptr;
    QToolButton *notificationButton = nullptr;
    Library::Team4::TrendChart *dashboardTrend = nullptr;
    bool sidebarCollapsed = false;
    QTableWidget *readerTable = nullptr;
    QTableWidget *workerTable = nullptr;
    QLabel *readerEmptyHint = nullptr;
    QLabel *workerEmptyHint = nullptr;
    Library::Team1::BooksPage *catalogPage = nullptr;
    Library::Team1::BookDetailPage *detailPage = nullptr;
    Library::Team1::BookPage *bookManagementPage = nullptr;
    Library::Team1::KindPage *kindPage = nullptr;
    QList<QWidget *> mainPages;
    QLineEdit *readerSearch = nullptr;
    QLineEdit *readerNameEdit = nullptr; QLineEdit *readerTypeEdit = nullptr;
    QLineEdit *readerPhoneEdit = nullptr; QLineEdit *readerUsernameEdit = nullptr;
    QLineEdit *readerPasswordEdit = nullptr; QLineEdit *workerSearch = nullptr;
    QLineEdit *workerNoEdit = nullptr; QLineEdit *workerNameEdit = nullptr;
    QLineEdit *workerPhoneEdit = nullptr; QLineEdit *workerUsernameEdit = nullptr;
    QLineEdit *workerPasswordEdit = nullptr; QComboBox *workerRoleEdit = nullptr;
    Library::Team2::BorrowPage *borrowPage = nullptr;
    // 这些列表是界面运行期间的工作数据；每次修改后由 saveData() 持久化。
    QList<Book> books; QList<Reader> readers; QList<Loan> loans;
    QList<Reservation> reservations;
    QList<Library::Kind> kinds;
    QList<Library::Worker> workers;
    int nextBookId = 1000; int nextReaderId = 1; int nextWorkerId = 10000;
    bool dataLoaded = false;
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
