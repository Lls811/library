#ifndef LIBRARY_DATABASE_LIBRARYDATABASE_H
#define LIBRARY_DATABASE_LIBRARYDATABASE_H

// 数据库访问层：由队长和数据库负责人共同维护。
// 页面和业务模块不能直接编写 SQL，统一通过本类或 Repository 访问数据库。

#include "../common/library_api.h"
#include <QList> //Qt 的 QList 容器，用于保存多个对象。
#include <QString>

class QSqlDatabase; //前向声明，减少头文件依赖，加快编译速度。

struct DataRevisions
{
    qint64 core = 0;
    qint64 settings = 0;
    qint64 notices = 0;
    qint64 audit = 0;
};

class LibraryDatabase  //统一管理图书馆系统的数据访问
{
public:
    LibraryDatabase();   //声明构造函数，通常用于初始化数据库相关成员。
    ~LibraryDatabase();

    bool open();
    bool isReady() const { return ready; }  //判断数据库是否准备好
    QString lastError() const { return errorMessage; } //获取最近一次错误信息
    bool load(QList<Book> &books, QList<Reader> &readers, QList<Loan> &loans,
              QList<Reservation> &reservations,
              QList<Library::Kind> &kinds, int &nextBookId, int &nextReaderId);
    bool loadDataRevisions(DataRevisions &revisions);
    qint64 coreRevision() const { return coreRevisionValue; }
    bool lastSaveWasConflict() const { return revisionConflict; }
    bool save(const QList<Book> &books, const QList<Reader> &readers,
              const QList<Loan> &loans, const QList<Reservation> &reservations,
              const QList<Library::Kind> &kinds);
    bool saveAll(const QList<Book> &books, const QList<Reader> &readers,
                 const QList<Loan> &loans, const QList<Reservation> &reservations,
                 const QList<Library::Kind> &kinds,
                 const QList<Library::Worker> &workers);
    Library::OperationResult borrowBook(int readerId, int bookId, const QDate &borrowDate,
                                        int loanDays, Loan &createdLoan);
    Library::OperationResult returnBook(int readerId, int bookId, const QDate &returnDate,
                                        Loan &returnedLoan, int &promotedReservations);
    Library::OperationResult renewBook(int readerId, int bookId, const QDate &today,
                                       int loanDays, int maxRenewals,
                                       Loan &renewedLoan);
    Library::OperationResult reserveBook(int readerId, int bookId, const QDate &createdDate,
                                          Reservation &createdReservation);
    Library::OperationResult cancelReservation(int reservationId, const QDate &today,
                                                int &promotedReservations);
    Library::OperationResult saveReaderAccount(const Reader &reader, bool isNew = false,
                                               const Reader *expected = nullptr);
    Library::OperationResult saveWorkerAccount(const Library::Worker &worker,
                                               bool isNew = false,
                                               const Library::Worker *expected = nullptr);
    Library::OperationResult recordReaderLogin(int readerId, const QDateTime &dateTime);
    Library::OperationResult recordWorkerLogin(int workerId, const QDate &date);
    Library::OperationResult saveBookRecord(const Book &book, bool isNew,
                                            const Book *expected = nullptr);
    Library::OperationResult removeBookRecord(const Book &expected);
    Library::OperationResult setBookArchived(int bookId, bool archived);
    Library::OperationResult saveKindRecord(const Library::Kind &kind,
                                            const QString &oldName = {},
                                            const Library::Kind *expected = nullptr);
    Library::OperationResult setKindEnabled(int kindId, bool enabled);
    Library::OperationResult removeKindRecord(const Library::Kind &expected);
    bool loadUserAccounts(QList<Reader> &readers, QList<Library::Worker> &workers,
                          int &nextWorkerId);
    bool saveUserAccounts(const QList<Reader> &readers,
                          const QList<Library::Worker> &workers);
    bool loadSystemInformation(Library::SystemInformation &information, bool &found);
    bool saveSystemInformation(const Library::SystemInformation &information);
    bool loadNotices(QList<Library::NoticeRecord> &notices);
    bool importNotices(const QList<Library::NoticeRecord> &notices);
    bool insertNotice(Library::NoticeRecord &notice);
    bool updateNotice(const Library::NoticeRecord &notice);
    bool removeNotice(int noticeId);
    bool setNoticePublished(int noticeId, bool published);
    bool loadAuditRecords(QList<Library::AuditRecord> &records);
    bool importAuditRecords(const QList<Library::AuditRecord> &records);
    bool appendAuditRecord(const Library::AuditRecord &record, qint64 &id);
    bool removeAuditRecord(qint64 id);
    bool clearAuditRecords();

private:
    bool createSchema(); //声明创建数据库结构的函数
    bool checkCoreRevision();
    bool lockCoreRevision();
    bool incrementRevision(const QString &domain);
    bool saveBusinessData(const QList<Book> &books, const QList<Reader> &readers,
                         const QList<Loan> &loans, const QList<Reservation> &reservations,
                         const QList<Library::Kind> &kinds);
    bool saveUserAccountsData(const QList<Reader> &readers,
                              const QList<Library::Worker> &workers);
    bool execute(const QString &sql); //声明执行 SQL 语句的辅助函数
    void setError(const QString &message); //声明设置错误信息的辅助函数

    QSqlDatabase *database = nullptr; //定义一个指向 QSqlDatabase 的指针
    QString connectionName;
    bool ready = false;
    bool revisionConflict = false;
    qint64 coreRevisionValue = 0;
    QString errorMessage; //保存最近一次错误信息
};

#endif // LIBRARY_DATABASE_LIBRARYDATABASE_H
