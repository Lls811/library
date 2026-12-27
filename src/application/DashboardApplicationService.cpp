#include "application/DashboardApplicationService.h"

#include "application/Authorization.h"

#include <QHash>
#include <QMap>
#include <algorithm>

namespace Library::Application {

DashboardApplicationService::DashboardApplicationService(IStatisticsRepository &repository)
    : repository(repository)
{
}

OperationResult DashboardApplicationService::load(const Session &actor,
                                                   DashboardSnapshot &snapshot) const
{
    if (const auto permitted = requirePermission(actor.authenticated, actor,
                                                 QStringLiteral("登录状态已失效，请重新登录。"));
        !permitted.ok) return permitted;

    QList<Book> books;
    QList<Loan> loans;
    QList<Reader> readers;
    if (const auto loaded = repository.loadBooks(books); !loaded.ok) return loaded;
    if (const auto loaded = repository.loadLoans(loans); !loaded.ok) return loaded;
    if (const auto loaded = repository.loadReaders(readers); !loaded.ok) return loaded;

    DashboardSnapshot result;
    const QDate today = QDate::currentDate();
    for (const auto &book : books) {
        if (book.archived) continue;
        result.totalCopies += book.total;
        result.availableCopies += book.available;
    }
    for (const auto &loan : loans) {
        if (loan.borrowDate == today) ++result.todayLoans;
    }
    result.registeredReaders = readers.size();

    QMap<QString, int> categoryCounts;
    for (const auto &book : books) {
        if (!book.archived && !book.category.trimmed().isEmpty()) {
            ++categoryCounts[book.category.trimmed()];
        }
    }
    for (auto it = categoryCounts.cbegin(); it != categoryCounts.cend(); ++it) {
        result.popularCategories.append(qMakePair(it.key(), it.value()));
    }
    std::sort(result.popularCategories.begin(), result.popularCategories.end(),
              [](const auto &left, const auto &right) {
        if (left.second != right.second) return left.second > right.second;
        return left.first < right.first;
    });
    if (result.popularCategories.size() > 8) result.popularCategories = result.popularCategories.mid(0, 8);

    QHash<int, int> popularity;
    for (const auto &loan : loans) ++popularity[loan.bookId];
    QList<Book> activeBooks;
    for (const auto &book : books) {
        if (!book.archived) activeBooks.append(book);
    }
    std::sort(activeBooks.begin(), activeBooks.end(), [&popularity](const Book &left, const Book &right) {
        const int leftScore = popularity.value(left.id);
        const int rightScore = popularity.value(right.id);
        if (leftScore != rightScore) return leftScore > rightScore;
        return left.id > right.id;
    });
    if (activeBooks.size() > 8) activeBooks = activeBooks.mid(0, 8);
    if (auto op = repository.loadRecommendedCovers(activeBooks); !op.ok) return op;
    result.recommendedBooks = activeBooks;

    snapshot = result;
    return OperationResult::success();
}

} // namespace Library::Application
