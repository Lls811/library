#ifndef LIBRARY_TEAM2_BORROWPAGE_H
#define LIBRARY_TEAM2_BORROWPAGE_H

// 队员 2：读者“我的图书馆”页与馆员借阅管理页。
// 页面只负责界面展示和用户交互，业务校验全部交给 BorrowService。
// 队长在 mainwindow.cpp 中按角色将 BorrowPage 接入导航，
// 并在 login() 成功后调用 setSession() 决定读者视图/馆员视图。

#include "borrowservice.h"

#include <QList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTabWidget;

namespace Library::Team2 {

class BorrowPage : public QWidget
{
    Q_OBJECT

public:
    explicit BorrowPage(BorrowService &service, QWidget *parent = nullptr);

    // 登录后调用：读者只能看本人记录、只能为自己借书/预约。
    void setSession(const Library::Session &session);

    // 供详情页“借阅”入口复用：成功时发出 loansChanged，失败时原样返回结果。
    OperationResult borrow(int readerId, int bookId);
    OperationResult reserve(int readerId, int bookId);
    void showLoans(int status = 0);

public slots:
    void refresh();

signals:
    void loansChanged();                       //借阅记录变化，队长需要 saveData()
    void reservationsChanged();                //预约变化，队长需要 saveData()
    void statusMessage(const QString &message); //成功提示，显示在状态栏
    void auditRequested(const QString &action, const QString &detail); //操作日志

private slots:
    void refreshLoanTable();
    void refreshReservationTable();
    void borrowSelected();
    void returnSelected();
    void renewSelected();
    void reserveSelected();
    void cancelSelected();
    void updateActionState();

private:
    void buildUi();
    void applySession();
    void populateLoanEditors();
    void populateReservationEditors();
    void refreshHistoryTable();
    void updateReaderSummary();
    bool selectedLoan(Loan &loan) const;
    bool selectedReservation(Reservation &reservation) const;
    void handleResult(const OperationResult &result, const QString &failureTitle);
    int currentReaderId() const { return session.userId; }
    bool readerMode() const { return session.role == Library::WorkerRole::Reader; }

    BorrowService &service;
    Library::Session session;

    QLineEdit *searchEdit = nullptr;
    QComboBox *statusFilter = nullptr;
    QComboBox *readerCombo = nullptr;
    QComboBox *bookCombo = nullptr;
    QComboBox *reserveReaderCombo = nullptr;
    QComboBox *reserveBookCombo = nullptr;
    QLabel *readerSelectorLabel = nullptr;
    QLabel *bookSelectorLabel = nullptr;
    QLabel *reserveReaderSelectorLabel = nullptr;
    QLabel *reserveBookSelectorLabel = nullptr;
    QLabel *summaryLabel = nullptr;
    QLabel *reservationHint = nullptr;
    QLabel *pageTitle = nullptr;
    QLabel *pageSubtitle = nullptr;
    QLabel *historySummary = nullptr;
    QLabel *readerSummaryValues[4] = {nullptr, nullptr, nullptr, nullptr};
    QPushButton *borrowButton = nullptr;
    QPushButton *returnButton = nullptr;
    QPushButton *renewButton = nullptr;
    QPushButton *reserveButton = nullptr;
    QPushButton *cancelButton = nullptr;
    QTableWidget *loanTable = nullptr;
    QTableWidget *reservationTable = nullptr;
    QTableWidget *historyTable = nullptr;
    QWidget *readerSummaryPanel = nullptr;
    QTabWidget *tabs = nullptr;

    // 表格行到领域对象的映射：行号与这里的下标一一对应。
    QList<LoanView> loanRows;
    QList<Reservation> reservationRows;
};

} // namespace Library::Team2

#endif // LIBRARY_TEAM2_BORROWPAGE_H
