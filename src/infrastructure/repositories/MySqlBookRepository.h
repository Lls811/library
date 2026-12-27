#ifndef LIBRARY_INFRASTRUCTURE_MYSQLBOOKREPOSITORY_H
#define LIBRARY_INFRASTRUCTURE_MYSQLBOOKREPOSITORY_H

#include "application/ports/Repositories.h"
#include "application/contracts/PresentationTypes.h"
#include "common/QueryResult.h"
#include "infrastructure/repositories/MySqlRepositoryBase.h"

namespace Library::Infrastructure {

class MySqlBookRepository final : public Application::IBookRepository,
                                  protected MySqlRepositoryBase
{
public:
    explicit MySqlBookRepository(MySqlConnection &connection);
    QueryResult<Book> catalog(const Application::BookQuery &filter, const PageRequest &page) const;
    OperationResult listMetadata(QList<Book> &books) const override;
    OperationResult list(QList<Book> &books) const override;
    OperationResult findById(int id, Book &book, bool &found) const override;
    OperationResult save(const Book &book, bool isNew, const Book *expected) override;
    OperationResult remove(const Book &expected) override;
    OperationResult setArchived(int id, bool archived) override;
};

class MySqlKindRepository final : public Application::IKindRepository,
                                  protected MySqlRepositoryBase
{
public:
    explicit MySqlKindRepository(MySqlConnection &connection);
    OperationResult list(QList<Kind> &kinds) const override;
    OperationResult findById(int id, Kind &kind, bool &found) const override;
    OperationResult findByName(const QString &name, Kind &kind, bool &found) const override;
    OperationResult save(const Kind &kind, const QString &oldName,
                         const Kind *expected) override;
    OperationResult setEnabled(int id, bool enabled) override;
    OperationResult remove(const Kind &expected) override;
    OperationResult bookCount(const QString &kindName, bool includeArchived, int &count) const override;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_MYSQLBOOKREPOSITORY_H
