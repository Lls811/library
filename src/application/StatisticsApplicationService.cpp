#include "application/StatisticsApplicationService.h"

#include <QHash>
#include <QMap>
#include <algorithm>

namespace Library::Application {

StatisticsApplicationService::StatisticsApplicationService(
    IStatisticsRepository &repository, const IAuthorizationService &authorization)
    : repository(repository), authorization(authorization)
{
}

OperationResult StatisticsApplicationService::requireViewer(const Session &actor) const
{
    return requirePermission(authorization.canViewStatistics(actor), actor,
                             QStringLiteral("当前账号无权查看统计数据。"));
}

QueryResult<Statistics> StatisticsApplicationService::summary(const Session &actor) const
{
    if (const auto permitted = requireViewer(actor); !permitted.ok) {
        return QueryResult<Statistics>::failure(permitted);
    }
    QList<Book> books;
    QList<Loan> loans;
    QList<Reader> readers;
    QList<Worker> workers;
    if (const auto loaded = repository.loadBooks(books); !loaded.ok) {
        return QueryResult<Statistics>::failure(loaded);
    }
    if (const auto loaded = repository.loadLoans(loans); !loaded.ok) {
        return QueryResult<Statistics>::failure(loaded);
    }
    if (const auto loaded = repository.loadReaders(readers); !loaded.ok) {
        return QueryResult<Statistics>::failure(loaded);
    }
    if (const auto loaded = repository.loadWorkers(workers); !loaded.ok) {
        return QueryResult<Statistics>::failure(loaded);
    }

    Statistics result;
    for (const auto &book : books) {
        if (book.archived) continue;
        ++result.totalTitles;
        result.totalCopies += book.total;
        result.availableCopies += book.available;
    }

    const auto today = QDate::currentDate();
    for (const auto &loan : loans) {
        if (loan.returned) continue;
        ++result.borrowedCopies;
        if (loan.dueDate.isValid() && loan.dueDate < today) ++result.overdueLoans;
    }
    result.registeredReaders = readers.size();
    for (const auto &worker : workers) {
        if (worker.enabled) ++result.activeWorkers;
    }
    return QueryResult<Statistics>::success(QList<Statistics>{result},
                                            PageRequest{1, PageRequest::MaximumPageSize}, 1);
}

QueryResult<QPair<QDate, int>> StatisticsApplicationService::dailyBorrows(const Session &actor,
                                                                           int days) const
{
    if (const auto permitted = requireViewer(actor); !permitted.ok) {
        return QueryResult<QPair<QDate, int>>::failure(permitted);
    }
    if (days < 1) days = 1;

    const auto today = QDate::currentDate();
    const auto firstDay = today.addDays(-(days - 1));
    QList<Loan> loans;
    const auto loaded = repository.loadLoans(loans);
    if (!loaded.ok) return QueryResult<QPair<QDate, int>>::failure(loaded);

    QMap<QDate, int> counter;
    for (const auto &loan : loans) {
        if (!loan.borrowDate.isValid()) continue;
        if (loan.borrowDate < firstDay || loan.borrowDate > today) continue;
        ++counter[loan.borrowDate];
    }

    QList<QPair<QDate, int>> result;
    result.reserve(days);
    for (int offset = 0; offset < days; ++offset) {
        const auto day = firstDay.addDays(offset);
        result.append({day, counter.value(day, 0)});
    }
    return QueryResult<QPair<QDate, int>>::success(
        result, PageRequest{1, PageRequest::MaximumPageSize}, result.size());
}

QueryResult<QPair<QString, int>> StatisticsApplicationService::topBooks(const Session &actor,
                                                                        int limit) const
{
    if (const auto permitted = requireViewer(actor); !permitted.ok) {
        return QueryResult<QPair<QString, int>>::failure(permitted);
    }
    if (limit < 1) {
        return QueryResult<QPair<QString, int>>::success(
            {}, PageRequest{1, PageRequest::MaximumPageSize}, 0);
    }
    QList<Book> books;
    QList<Loan> loans;
    if (const auto loaded = repository.loadBooks(books); !loaded.ok) {
        return QueryResult<QPair<QString, int>>::failure(loaded);
    }
    if (const auto loaded = repository.loadLoans(loans); !loaded.ok) {
        return QueryResult<QPair<QString, int>>::failure(loaded);
    }

    QHash<int, int> borrowCount;
    for (const auto &loan : loans) ++borrowCount[loan.bookId];
    QHash<int, QString> titles;
    for (const auto &book : books) titles.insert(book.id, book.title);

    QList<QPair<QString, int>> result;
    for (auto it = borrowCount.constBegin(); it != borrowCount.constEnd(); ++it) {
        result.append({titles.value(it.key(), QStringLiteral("未知图书 #%1").arg(it.key())),
                       it.value()});
    }
    std::sort(result.begin(), result.end(), [](const auto &left, const auto &right) {
        if (left.second != right.second) return left.second > right.second;
        return left.first < right.first;
    });
    if (result.size() > limit) result = result.mid(0, limit);
    return QueryResult<QPair<QString, int>>::success(
        result, PageRequest{1, PageRequest::MaximumPageSize}, result.size());
}

QueryResult<QPair<QString, int>> StatisticsApplicationService::topCategories(const Session &actor,
                                                                            int limit) const
{
    if (const auto permitted = requireViewer(actor); !permitted.ok) {
        return QueryResult<QPair<QString, int>>::failure(permitted);
    }
    if (limit < 1) {
        return QueryResult<QPair<QString, int>>::success(
            {}, PageRequest{1, PageRequest::MaximumPageSize}, 0);
    }
    QList<Book> books;
    QList<Loan> loans;
    if (const auto loaded = repository.loadBooks(books); !loaded.ok) {
        return QueryResult<QPair<QString, int>>::failure(loaded);
    }
    if (const auto loaded = repository.loadLoans(loans); !loaded.ok) {
        return QueryResult<QPair<QString, int>>::failure(loaded);
    }

    QHash<int, QString> categoryOfBook;
    for (const auto &book : books) categoryOfBook.insert(book.id, book.category.trimmed());
    QHash<QString, int> borrowCount;
    for (const auto &loan : loans) {
        auto category = categoryOfBook.value(loan.bookId);
        if (category.isEmpty()) category = QStringLiteral("未分类");
        ++borrowCount[category];
    }

    QList<QPair<QString, int>> result;
    for (auto it = borrowCount.constBegin(); it != borrowCount.constEnd(); ++it) {
        result.append({it.key(), it.value()});
    }
    std::sort(result.begin(), result.end(), [](const auto &left, const auto &right) {
        if (left.second != right.second) return left.second > right.second;
        return left.first < right.first;
    });
    if (result.size() > limit) result = result.mid(0, limit);
    return QueryResult<QPair<QString, int>>::success(
        result, PageRequest{1, PageRequest::MaximumPageSize}, result.size());
}

} // namespace Library::Application
