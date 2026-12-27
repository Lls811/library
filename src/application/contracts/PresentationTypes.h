#ifndef LIBRARY_APPLICATION_CONTRACTS_PRESENTATIONTYPES_H
#define LIBRARY_APPLICATION_CONTRACTS_PRESENTATIONTYPES_H

// 表现层服务契约使用的查询条件与读模型。
// 这些 DTO 原先定义在 *ApplicationService.h 中；抽出后契约头文件与具体服务头文件
// 都可以独立包含，不会形成 "契约头 -> 服务头 -> 契约头" 的循环依赖。

#include "application/dto/AuditRecord.h"
#include "application/dto/NoticeRecord.h"
#include "common/Pagination.h"
#include "domain/Book.h"
#include "domain/Loan.h"
#include "domain/User.h"

#include <QDate>
#include <QList>
#include <QString>

namespace Library::Application {

struct BookQuery {
    QString keyword;
    QString kindName;
    bool onlyAvailable = false;
    bool includeArchived = false;
};

struct StockSummary {
    int titles = 0;
    int totalCopies = 0;
    int availableCopies = 0;
    int archivedTitles = 0;
    int borrowedCopies() const { return totalCopies - availableCopies; }
};

struct BorrowRules {
    int loanDays = 30;
    int maxRenewals = 1;
    int fineCentsPerDay = 0;
};

struct BorrowQuery {
    // status 语义：0 全部、1 借阅中（不含逾期）、2 已逾期、3 已归还、
    // 4 即将到期（7 天内）、5 当前借阅（未归还，含逾期）。
    static constexpr int CurrentLoans = 5;

    QString keyword;
    int readerId = 0;
    int status = 0;
    QDate today;
};

struct LoanView {
    Loan loan;
    QString readerLabel;
    QString bookLabel;
    bool overdue = false;
    int overdueDays = 0;
    int fineCents = 0;
    QString statusText() const;
    QString fineText() const;
};

struct LoanOverview {
    int activeLoans = 0;
    int dueSoonLoans = 0;
    int overdueLoans = 0;
    int availableCopies = 0;
};

struct WorkerQuery {
    QString keyword;
    bool filterByRole = false;
    WorkerRole role = WorkerRole::Librarian;
    int status = 0; // 0 全部，1 启用，2 停用
};

struct WorkerSummary {
    int total = 0;
    int enabled = 0;
    int librarians = 0;
    int administrators = 0;
    int superAdministrators = 0;
};

using AuditEntry = Library::AuditRecord;
using Notice = Library::NoticeRecord;

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_CONTRACTS_PRESENTATIONTYPES_H
