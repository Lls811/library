#ifndef LIBRARY_APPLICATION_REPOSITORIES_H
#define LIBRARY_APPLICATION_REPOSITORIES_H

#include "application/dto/AuditRecord.h"
#include "application/dto/NoticeRecord.h"
#include "application/dto/Statistics.h"
#include "application/dto/SystemInformation.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "domain/Book.h"
#include "domain/Loan.h"
#include "domain/User.h"

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>

namespace Library::Application {

class IBookRepository
{
public:
    virtual ~IBookRepository() = default;
    virtual OperationResult list(QList<Book> &books) const = 0;
    virtual OperationResult listMetadata(QList<Book> &books) const { return list(books); }
    virtual OperationResult findById(int id, Book &book, bool &found) const = 0;
    virtual OperationResult save(const Book &book, bool isNew,
                                 const Book *expected = nullptr) = 0;
    virtual OperationResult remove(const Book &expected) = 0;
    virtual OperationResult setArchived(int id, bool archived) = 0;
};

class IKindRepository
{
public:
    virtual ~IKindRepository() = default;
    virtual OperationResult list(QList<Kind> &kinds) const = 0;
    virtual OperationResult findById(int id, Kind &kind, bool &found) const = 0;
    virtual OperationResult findByName(const QString &name, Kind &kind,
                                       bool &found) const = 0;
    virtual OperationResult save(const Kind &kind, const QString &oldName,
                                 const Kind *expected = nullptr) = 0;
    virtual OperationResult setEnabled(int id, bool enabled) = 0;
    virtual OperationResult remove(const Kind &expected) = 0;
    virtual OperationResult bookCount(const QString &kindName, bool includeArchived,
                                      int &count) const = 0;
};

class IReaderRepository
{
public:
    virtual ~IReaderRepository() = default;
    virtual OperationResult findById(int id, Reader &reader, bool &found) const = 0;
    virtual OperationResult search(const QString &keyword, const PageRequest &page,
                                   PageResult<Reader> &result) const = 0;
    virtual OperationResult save(const Reader &reader, bool isNew,
                                 const Reader *expected = nullptr) = 0;
    virtual OperationResult setEnabled(int id, bool enabled) = 0;
    virtual OperationResult setBlacklisted(int id, bool blacklisted) = 0;
    virtual OperationResult recordLogin(int id, const QDateTime &dateTime) = 0;
};

class ILoanRepository
{
public:
    virtual ~ILoanRepository() = default;
    virtual OperationResult list(int readerId, const PageRequest &page,
                                 PageResult<Loan> &result) const = 0;
    virtual OperationResult borrow(int readerId, int bookId, const QDate &date,
                                   int loanDays, Loan &created) = 0;
    virtual OperationResult returnBook(int readerId, int bookId, const QDate &date,
                                       Loan &returned, int &promotedReservations) = 0;
    virtual OperationResult renew(int readerId, int bookId, const QDate &date,
                                  int loanDays, int maxRenewals, Loan &renewed) = 0;
};

class IReservationRepository
{
public:
    virtual ~IReservationRepository() = default;
    virtual OperationResult list(int readerId, const PageRequest &page,
                                 PageResult<Reservation> &result) const = 0;
    virtual OperationResult findById(int id, Reservation &reservation, bool &found) const = 0;
    virtual OperationResult reserve(int readerId, int bookId, const QDate &date,
                                    Reservation &created) = 0;
    virtual OperationResult cancel(int reservationId, const QDate &date,
                                   int &promotedReservations) = 0;
};

class IUserRepository
{
public:
    virtual ~IUserRepository() = default;
    virtual OperationResult findWorkerById(int id, Worker &worker, bool &found) const = 0;
    virtual OperationResult searchWorkers(const QString &keyword, const PageRequest &page,
                                          PageResult<Worker> &result) const = 0;
    virtual OperationResult usernameExists(const QString &username, int exceptId,
                                           bool &exists) const = 0;
    virtual OperationResult saveWorker(const Worker &worker, bool isNew,
                                       const Worker *expected = nullptr) = 0;
    virtual OperationResult setWorkerEnabled(int id, bool enabled) = 0;
    virtual OperationResult recordWorkerLogin(int id, const QDate &date) = 0;
};

struct AuthenticationAccount {
    bool workerAccount = false;
    Reader reader;
    Worker worker;
};

class IAuthenticationRepository
{
public:
    virtual ~IAuthenticationRepository() = default;
    virtual OperationResult findAccount(const QString &username,
                                        AuthenticationAccount &account) const = 0;
    virtual OperationResult recordLogin(int id, bool workerAccount,
                                        const QDateTime &dateTime) = 0;
};

class ISettingsRepository
{
public:
    virtual ~ISettingsRepository() = default;
    virtual OperationResult load(SystemInformation &information, bool &found) const = 0;
    virtual OperationResult save(const SystemInformation &information) = 0;
};

class INoticeRepository
{
public:
    virtual ~INoticeRepository() = default;
    virtual OperationResult list(const PageRequest &page, PageResult<NoticeRecord> &result) const = 0;
    virtual OperationResult insert(NoticeRecord &notice) = 0;
    virtual OperationResult update(const NoticeRecord &notice) = 0;
    virtual OperationResult remove(int id) = 0;
    virtual OperationResult setPublished(int id, bool published) = 0;
};

class IAuditRepository
{
public:
    virtual ~IAuditRepository() = default;
    virtual OperationResult list(const PageRequest &page, PageResult<AuditRecord> &result) const = 0;
    virtual OperationResult append(const AuditRecord &record, qint64 &id) = 0;
    virtual OperationResult clear() = 0;
};

class IStatisticsRepository
{
public:
    virtual ~IStatisticsRepository() = default;
    virtual OperationResult loadBooks(QList<Book> &books) const = 0;
    virtual OperationResult loadRecommendedCovers(QList<Book> &) const { return OperationResult::success(); }
    virtual OperationResult loadLoans(QList<Loan> &loans) const = 0;
    virtual OperationResult loadReaders(QList<Reader> &readers) const = 0;
    virtual OperationResult loadWorkers(QList<Worker> &workers) const = 0;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_REPOSITORIES_H
