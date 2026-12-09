#include "include/team4_statistics/statisticsservice.h"

#include <QHash>
#include <QMap>
#include <algorithm>

namespace Library::Team4 {

StatisticsService::StatisticsService(const QList<Book> &books,
                                     const QList<Loan> &loans,
                                     const QList<Reader> &readers,
                                     const QList<Worker> &workers)
    : books(books), loans(loans), readers(readers), workers(workers)
{
}

Statistics StatisticsService::summary() const
{
    Statistics result;

    // 图书：种类数、册数、可借册数。
    for (const auto &book : books) {
        if (book.archived) {
            continue;
        }
        ++result.totalTitles;
        result.totalCopies += book.total;
        result.availableCopies += book.available;
    }

    const auto today = QDate::currentDate();
    for (const auto &loan : loans) {
        if (loan.returned) {
            continue;
        }
        ++result.borrowedCopies;
        // 未归还且已过应还日期才算逾期。
        if (loan.dueDate.isValid() && loan.dueDate < today) {
            ++result.overdueLoans;
        }
    }

    result.registeredReaders = readers.size();
    for (const auto &worker : workers) {
        if (worker.enabled) {
            ++result.activeWorkers;
        }
    }

    return result;
}

QList<QPair<QDate, int>> StatisticsService::dailyBorrows(int days) const
{
    if (days < 1) {
        days = 1;
    }

    const auto today = QDate::currentDate();
    const auto firstDay = today.addDays(-(days - 1));

    QMap<QDate, int> counter;
    for (const auto &loan : loans) {
        if (!loan.borrowDate.isValid()) {
            continue;
        }
        if (loan.borrowDate < firstDay || loan.borrowDate > today) {
            continue;
        }
        ++counter[loan.borrowDate];
    }

    QList<QPair<QDate, int>> result;
    result.reserve(days);
    for (int offset = 0; offset < days; ++offset) {
        const auto day = firstDay.addDays(offset);
        result.append({day, counter.value(day, 0)});
    }
    return result;
}

QList<QPair<QString, int>> StatisticsService::topBooks(int limit) const
{
    if (limit < 1) {
        return {};
    }

    QHash<int, int> borrowCount;
    for (const auto &loan : loans) {
        ++borrowCount[loan.bookId];
    }

    QHash<int, QString> titles;
    for (const auto &book : books) {
        titles.insert(book.id, book.title);
    }

    QList<QPair<QString, int>> result;
    result.reserve(borrowCount.size());
    for (auto it = borrowCount.constBegin(); it != borrowCount.constEnd(); ++it) {
        const auto title = titles.value(it.key(), QStringLiteral("未知图书 #%1").arg(it.key()));
        result.append({title, it.value()});
    }

    std::sort(result.begin(), result.end(), [](const auto &left, const auto &right) {
        if (left.second != right.second) {
            return left.second > right.second;
        }
        return left.first < right.first;
    });

    if (result.size() > limit) {
        result = result.mid(0, limit);
    }
    return result;
}

QList<QPair<QString, int>> StatisticsService::topCategories(int limit) const
{
    if (limit < 1) {
        return {};
    }

    QHash<int, QString> categoryOfBook;
    for (const auto &book : books) {
        categoryOfBook.insert(book.id, book.category.trimmed());
    }

    QHash<QString, int> borrowCount;
    for (const auto &loan : loans) {
        auto category = categoryOfBook.value(loan.bookId);
        if (category.isEmpty()) {
            category = QStringLiteral("未分类");
        }
        ++borrowCount[category];
    }

    QList<QPair<QString, int>> result;
    result.reserve(borrowCount.size());
    for (auto it = borrowCount.constBegin(); it != borrowCount.constEnd(); ++it) {
        result.append({it.key(), it.value()});
    }

    std::sort(result.begin(), result.end(), [](const auto &left, const auto &right) {
        if (left.second != right.second) {
            return left.second > right.second;
        }
        return left.first < right.first;
    });

    if (result.size() > limit) {
        result = result.mid(0, limit);
    }
    return result;
}

} // namespace Library::Team4
