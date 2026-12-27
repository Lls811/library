#ifndef LIBRARY_APPLICATION_BOOKAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_BOOKAPPLICATIONSERVICE_H

// 图书与分类应用服务：负责图书和分类的查询、校验与维护。

#include "application/Authorization.h"
#include "application/contracts/ServiceContracts.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Pagination.h"
#include "common/QueryResult.h"
#include "common/Session.h"
#include "domain/Book.h"

#include <QStringList>
#include <optional>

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

class BookApplicationService final : public IBookService, public IKindService
{
public:
    BookApplicationService(IBookRepository &books, IKindRepository &kinds,
                           const IAuthorizationService &authorization);

    QueryResult<Book> searchBooks(const BookQuery &query, const PageRequest &page) const;
    QueryResult<Book> searchAllBooks(const BookQuery &query = {}) const;
    OperationResult addBook(const Session &actor, const Book &book) override;
    OperationResult updateBook(const Session &actor, const Book &book) override;
    OperationResult removeBook(const Session &actor, int bookId) override;

    OperationResult archiveBook(const Session &actor, int bookId);
    OperationResult restoreBook(const Session &actor, int bookId);
    std::optional<Book> findBook(int bookId) const;
    QueryResult<StockSummary> summary() const;
    QStringList categoryOptions() const;

    QueryResult<Kind> queryKinds(bool enabledOnly = false) const override;
    OperationResult saveKind(const Session &actor, const Kind &kind) override;
    OperationResult disableKind(const Session &actor, int kindId) override;
    OperationResult enableKind(const Session &actor, int kindId);
    OperationResult removeKind(const Session &actor, int kindId);
    std::optional<Kind> findKind(int kindId) const;
    std::optional<Kind> findKindByName(const QString &name) const;
    int bookCount(const QString &kindName) const;

private:
    QueryResult<Book> filteredBooks(const BookQuery &query) const;
    int nextBookId() const;
    int nextKindId() const;
    OperationResult validate(const Book &book, bool isNew) const;
    OperationResult requireBookManager(const Session &actor) const;
    OperationResult requireKindManager(const Session &actor) const;
    IBookRepository &books;
    IKindRepository &kinds;
    const IAuthorizationService &authorization;
};

} // namespace Library::Application
#endif // LIBRARY_APPLICATION_BOOKAPPLICATIONSERVICE_H
