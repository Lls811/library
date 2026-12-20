#ifndef LIBRARY_TEAM2_BORROWSERVICE_H
#define LIBRARY_TEAM2_BORROWSERVICE_H

// 队员 2：借阅业务。
// 负责借书、还书、续借、预约、逾期判断和库存同步。
// 只通过 IBookService 查询图书，不改动图书模块页面。
//
// 设计说明：
//   1. 运行时通过 LibraryDatabase 在单个事务中校验并提交借还/预约操作，
//      提交成功后再刷新 MainWindow 持有的内存列表。
//   2. 服务层不写 SQL；借阅记录、预约记录都由 database 层统一存取。
//   3. 借阅期限、最多续借次数、逾期罚金从 IInformationService 读取，
//      没有注入时退化为默认值（30 天 / 1 次 / 0 分），保证单元测试不依赖 Qt 设置。
//   4. 预约规则：只有“无可借库存”的图书可以预约；归还时按预约先后把队首置为
//      Ready（待取书），预约上限由库存册数决定，预约被借出后置为 Fulfilled。

#include "../common/library_api.h"

#include <QDate>
#include <QList>
#include <QString>

class LibraryDatabase;

namespace Library::Team2 {

// 借阅规则：来自“系统设置”页，缺省值用于测试和降级。
struct BorrowRules {
    int loanDays = 30;          //借阅期限（天）
    int maxRenewals = 1;        //最多续借次数
    int fineCentsPerDay = 0;    //逾期罚金（分/天）
};

// 借阅记录查询条件。空字段 / 0 表示不限制。
struct BorrowQuery {
    QString keyword;        //读者姓名、读者编号、书名或图书编号的模糊匹配
    int readerId = 0;       //只看某个读者，0 表示全部
    int status = 0;         //0 全部 / 1 借阅中 / 2 已逾期 / 3 已归还
    QDate today;            //可注入的“今天”，无效时取系统日期（测试用）
};

// 页面表格使用的视图：在 Loan 之外附带派生的逾期信息与显示文本。
struct LoanView {
    Loan loan;
    QString readerLabel;    //“编号 - 姓名”
    QString bookLabel;      //“编号 - 书名”
    bool overdue = false;   //是否逾期未还
    int overdueDays = 0;    //逾期天数（已还记录按归还日计算，用于罚金）
    int fineCents = 0;      //逾期罚金（分）

    QString statusText() const; //借阅中 / 已逾期 N 天 / 已归还
    QString fineText() const;   //“12.50 元”，无罚金时显示“—”
};

// 借阅服务：借书、还书、续借、预约、取消预约、借阅记录查询。
class BorrowService : public IBorrowService
{
public:
    // books / loans / reservations / readers 都是 MainWindow 持有的列表，服务直接读写。
    // information 可以为空，为空时使用 BorrowRules 的默认值。
    BorrowService(QList<Book> &books, QList<Loan> &loans,
                  QList<Reservation> &reservations, QList<Reader> &readers,
                  const IInformationService *information = nullptr);

    // ---- IBorrowService 接口 ----
    OperationResult borrowBook(int readerId, int bookId) override;
    OperationResult returnBook(int readerId, int bookId) override;
    OperationResult renewBook(int readerId, int bookId) override;
    QList<Loan> currentLoans(int readerId = 0) const override; //未归还的借阅记录

    // ---- 预约 ----
    OperationResult reserveBook(int readerId, int bookId);
    OperationResult cancelReservation(int reservationId);
    QList<Reservation> reservations(int readerId = 0) const;       //含历史记录
    QList<Reservation> activeReservations(int readerId = 0) const; //排队中 + 待取书

    // ---- 查询 ----
    QList<LoanView> searchLoans(const BorrowQuery &query) const;
    LoanView view(const Loan &loan) const; //单个借阅记录转成表格视图
    int activeLoanCount(int readerId = 0) const;
    int overdueLoanCount(int readerId = 0) const;

    // ---- 规则与逾期判断 ----
    BorrowRules rules() const;
    bool isOverdue(const Loan &loan) const;   //未归还且应还日期早于今天
    int overdueDays(const Loan &loan) const;  //未还按今天算，已还按归还日算
    int fineCents(const Loan &loan) const;
    QDate today() const;
    void setToday(const QDate &date); //测试注入固定日期；无效日期表示恢复系统日期
    void setDatabase(LibraryDatabase *database) { this->database = database; }

    // ---- 查找辅助（页面和队长集成使用）----
    const Loan *findActiveLoan(int readerId, int bookId) const;
    const Reservation *findActiveReservation(int readerId, int bookId) const;
    int nextReservationId() const;
    // 预约在队列中的名次（从 1 开始），只统计同书“排队中”的预约；找不到返回 0。
    int queuePosition(int bookId, int reservationId) const;
    QString readerLabel(int readerId) const;
    QString bookLabel(int bookId) const;

    const QList<Book> &bookList() const { return books; }
    const QList<Reader> &readerList() const { return readers; }
    const QList<Reservation> &reservationList() const { return reservationStore; }

private:
    Book *findBook(int bookId);
    const Book *findBook(int bookId) const;
    Reader *findReader(int readerId);
    OperationResult validateReader(const Reader &reader) const;
    bool hasOtherActiveReservation(int bookId, int readerId) const;
    // 按库存空位把排队中的预约依次晋升为 Ready，返回本次晋升的数量。
    int promoteNextReservation(int bookId);
    LoanView buildView(const Loan &loan, const BorrowRules &rules) const;
    bool reloadAfterDatabaseWrite(QString &warning);

    QList<Book> &books;
    QList<Loan> &loans;
    QList<Reservation> &reservationStore;
    QList<Reader> &readers;
    const IInformationService *information = nullptr;
    LibraryDatabase *database = nullptr;
    QDate fixedToday; //测试注入的日期，无效时使用 QDate::currentDate()
};

} // namespace Library::Team2

#endif // LIBRARY_TEAM2_BORROWSERVICE_H
