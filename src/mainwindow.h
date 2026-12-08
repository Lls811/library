#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "include/common/applicationcontext.h"
#include "include/common/domain.h"
#include "include/database/librarydatabase.h"
#include "include/team3_users/userservice.h"
#include "include/team3_users/workerservice.h"
#include "include/team4_statistics/auditpage.h"
#include "include/team4_statistics/informationservice.h"
#include "include/team4_statistics/noticespage.h"
#include "include/team4_statistics/statisticsservice.h"

class QComboBox;
class QLineEdit;
class QStackedWidget;
class QTabWidget;
class QTableWidget;
class QLabel;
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
    void refreshBooks(); void addBook(); void editBook(); void deleteBook();
    // 读者管理：维护借阅人基础资料。
    void refreshReaders(); void addReader(); void editReader();
    void toggleReaderEnabled(); void toggleReaderBlacklist(); void changeReaderPassword();
    // 馆员管理：维护馆员账号、角色和状态。
    void refreshWorkers(); void addWorker(); void editWorker();
    void toggleWorkerEnabled(); void changeWorkerPassword();
    // 借还管理：变更借阅状态并同步库存。
    void refreshLoans(); void borrowBook(); void returnBook();

private:
    void seedData(); void seedAccounts(); void loadData(); void saveData();
    void buildLoginPage(); void buildMainPage();
    QWidget *booksPage(); QWidget *readersPage(); QWidget *workersPage(); QWidget *loansPage();
    void error(const QString &message);
    void audit(const QString &action, const QString &detail = {});
    Book *selectedBook(); Reader *selectedReader(); Library::Worker *selectedWorker();
    Loan *selectedLoan();
    QString bookTitle(int id) const; QString readerName(int id) const;

    // pages[0] 是登录页，pages[1] 是登录成功后创建的主页面。
    QStackedWidget *pages = nullptr; QLineEdit *username = nullptr; QLineEdit *password = nullptr;
    QTabWidget *mainTabs = nullptr;
    QLabel *userLabel = nullptr; QTableWidget *bookTable = nullptr; QTableWidget *readerTable = nullptr; QTableWidget *loanTable = nullptr;
    QTableWidget *workerTable = nullptr;
    QLineEdit *bookSearch = nullptr; QLineEdit *readerSearch = nullptr;
    QLineEdit *readerNameEdit = nullptr; QLineEdit *readerTypeEdit = nullptr;
    QLineEdit *readerPhoneEdit = nullptr; QLineEdit *readerUsernameEdit = nullptr;
    QLineEdit *readerPasswordEdit = nullptr; QLineEdit *workerSearch = nullptr;
    QLineEdit *workerNoEdit = nullptr; QLineEdit *workerNameEdit = nullptr;
    QLineEdit *workerPhoneEdit = nullptr; QLineEdit *workerUsernameEdit = nullptr;
    QLineEdit *workerPasswordEdit = nullptr; QComboBox *workerRoleEdit = nullptr;
    QLineEdit *borrowReader = nullptr; QLineEdit *borrowBookEdit = nullptr;
    QList<QWidget *> bookWriteControls;
    // 这些列表是界面运行期间的工作数据；每次修改后由 saveData() 持久化。
    QList<Book> books; QList<Reader> readers; QList<Loan> loans;
    QList<Library::Worker> workers;
    int nextBookId = 1004; int nextReaderId = 4; int nextWorkerId = 10000;
    Library::Team3::UserService userService;
    Library::Team3::WorkerService workerService;
    Library::Team4::StatisticsService statisticsService;
    Library::Team4::InformationService informationService;
    Library::Team4::NoticeService noticeService;
    Library::Team4::AuditLogService auditLogService;
    ApplicationContext appContext;
    LibraryDatabase database;
};

#endif
