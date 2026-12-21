#ifndef LIBRARY_APPLICATION_CONTRACTS_SERVICECONTRACTS_H
#define LIBRARY_APPLICATION_CONTRACTS_SERVICECONTRACTS_H

#include "application/dto/Statistics.h"
#include "application/dto/SystemInformation.h"
#include "common/OperationResult.h"
#include "common/QueryResult.h"
#include "common/Session.h"
#include "domain/Book.h"
#include "domain/Loan.h"
#include "domain/User.h"

#include <QList>

namespace Library {

// 服务契约统一携带 Session 作为显式操作者；写操作必须在应用服务入口通过授权校验。

class IBookService {
public:
    virtual ~IBookService() = default;
    virtual OperationResult addBook(const Session &actor, const Book &book) = 0;
    virtual OperationResult updateBook(const Session &actor, const Book &book) = 0;
    virtual OperationResult removeBook(const Session &actor, int bookId) = 0;
};

class IKindService {
public:
    virtual ~IKindService() = default;
    virtual QueryResult<Kind> queryKinds(bool enabledOnly = false) const = 0;
    virtual OperationResult saveKind(const Session &actor, const Kind &kind) = 0;
    virtual OperationResult disableKind(const Session &actor, int kindId) = 0;
};

class IBorrowService {
public:
    virtual ~IBorrowService() = default;
    virtual OperationResult borrowBook(const Session &actor, int readerId, int bookId) = 0;
    virtual OperationResult returnBook(const Session &actor, int readerId, int bookId) = 0;
    virtual OperationResult renewBook(const Session &actor, int readerId, int bookId) = 0;
    virtual QueryResult<Loan> currentLoans(const Session &actor, int readerId = 0) const = 0;
};

class IWorkerService {
public:
    virtual ~IWorkerService() = default;
    virtual QueryResult<Worker> allWorkers() const = 0;
    virtual OperationResult saveWorker(const Session &actor, const Worker &worker) = 0;
    virtual OperationResult disableWorker(const Session &actor, int workerId) = 0;
    virtual OperationResult setWorkerEnabled(const Session &actor, int workerId, bool enabled) = 0;
    virtual OperationResult changeWorkerPassword(const Session &actor, int workerId,
                                                 const QString &password) = 0;
    virtual OperationResult recordWorkerLogin(int workerId, const QDate &date) = 0;
};

class IUserService {
public:
    virtual ~IUserService() = default;
    virtual QueryResult<Reader> allReaders(const QString &keyword = {}) const = 0;
    virtual OperationResult saveReader(const Session &actor, const Reader &reader) = 0;
    virtual OperationResult setReaderEnabled(const Session &actor, int readerId, bool enabled) = 0;
    virtual OperationResult setReaderBlacklisted(const Session &actor, int readerId,
                                                bool blacklisted) = 0;
    virtual OperationResult changeReaderPassword(const Session &actor, int readerId,
                                                const QString &password) = 0;
    virtual OperationResult recordReaderLogin(int readerId, const QDateTime &dateTime) = 0;
};

class IInformationService {
public:
    virtual ~IInformationService() = default;
    virtual SystemInformation information() const = 0;
    virtual OperationResult updateInformation(const Session &actor,
                                              const SystemInformation &information) = 0;
};

class IStatisticsService {
public:
    virtual ~IStatisticsService() = default;
    virtual QueryResult<Statistics> summary(const Session &actor) const = 0;
};

} // namespace Library

#endif // LIBRARY_APPLICATION_CONTRACTS_SERVICECONTRACTS_H
