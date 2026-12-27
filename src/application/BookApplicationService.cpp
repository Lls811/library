#include "application/BookApplicationService.h"

#include <algorithm>

namespace Library::Application {

BookApplicationService::BookApplicationService(IBookRepository &books,
                                                IKindRepository &kinds,
                                                const IAuthorizationService &authorization)
    : books(books), kinds(kinds), authorization(authorization)
{
}

OperationResult BookApplicationService::requireBookManager(const Session &actor) const
{
    return requirePermission(authorization.canManageBooks(actor), actor,
                             QStringLiteral("当前账号无权管理图书。"));
}

OperationResult BookApplicationService::requireKindManager(const Session &actor) const
{
    // 分类操作与图书操作共用 manage_books 权限，但失败原因要说清是"分类"，
    // 否则管理员账号看到"无权管理图书"无法判断为什么分类保存不了。
    return requirePermission(authorization.canManageBooks(actor), actor,
                             QStringLiteral("当前账号无权管理分类，请使用馆员账号登录。"));
}

QueryResult<Book> BookApplicationService::filteredBooks(const BookQuery &query) const
{
    QList<Book> all;
    const auto listed = books.list(all);
    if (!listed.ok) return QueryResult<Book>::failure(listed);
    QList<Book> matches;
    const auto keyword = query.keyword.trimmed();
    const auto kindName = query.kindName.trimmed();
    for (const auto &book : all) {
        if (!query.includeArchived && book.archived) continue;
        if (!kindName.isEmpty() && book.category.compare(kindName, Qt::CaseInsensitive) != 0) continue;
        if (query.onlyAvailable && book.available <= 0) continue;
        if (!keyword.isEmpty()) {
            const auto searchable = QStringList{QString::number(book.id), book.title, book.author,
                                                book.category, book.publisher, book.isbn}
                                        .join(' ');
            if (!searchable.contains(keyword, Qt::CaseInsensitive)) continue;
        }
        matches.append(book);
    }
    return QueryResult<Book>::success(matches, PageRequest{1, PageRequest::MaximumPageSize},
                                      matches.size());
}

QueryResult<Book> BookApplicationService::searchBooks(const BookQuery &query,
                                                      const PageRequest &page) const
{
    if (!page.isValid()) {
        return QueryResult<Book>::failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    }
    auto filtered = filteredBooks(query);
    if (!filtered.ok) return filtered;
    const int total = filtered.totalItems;
    const int begin = int(page.offset());
    QList<Book> pageItems;
    if (begin < total) pageItems = filtered.items.mid(begin, page.pageSize);
    return QueryResult<Book>::success(pageItems, page, total);
}

QueryResult<Book> BookApplicationService::searchAllBooks(const BookQuery &query) const
{
    return filteredBooks(query);
}

OperationResult BookApplicationService::addBook(const Session &actor, const Book &book)
{
    if (const auto permitted = requireBookManager(actor); !permitted.ok) return permitted;
    Book candidate = book;
    if (candidate.id <= 0) {
        candidate.id = nextBookId();
    } else {
        Book found;
        bool exists = false;
        const auto lookup = books.findById(candidate.id, found, exists);
        if (!lookup.ok) return lookup;
        if (exists) {
            return OperationResult::failure(QStringLiteral("图书编号 %1 已存在，请换一个编号。").arg(candidate.id),
                                            ErrorCode::Conflict);
        }
    }
    if (const auto checked = validate(candidate, true); !checked.ok) return checked;
    candidate.title = candidate.title.trimmed();
    candidate.author = candidate.author.trimmed();
    candidate.category = candidate.category.trimmed();
    candidate.available = candidate.total;
    candidate.archived = false;
    if (const auto saved = books.save(candidate, true); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("图书《%1》已新增，编号 %2。").arg(candidate.title).arg(candidate.id));
}

OperationResult BookApplicationService::updateBook(const Session &actor, const Book &book)
{
    if (const auto permitted = requireBookManager(actor); !permitted.ok) return permitted;
    Book existing;
    bool found = false;
    const auto lookup = books.findById(book.id, existing, found);
    if (!lookup.ok) return lookup;
    if (!found) return OperationResult::failure(QStringLiteral("图书不存在，无法编辑。"), ErrorCode::NotFound);
    const int borrowed = existing.total - existing.available;
    if (const auto checked = validate(book, false); !checked.ok) return checked;
    if (book.total < borrowed) {
        return OperationResult::failure(QStringLiteral("总量不能小于已借出的 %1 册。").arg(borrowed), ErrorCode::Validation);
    }
    Book updated = book;
    updated.title = book.title.trimmed();
    updated.author = book.author.trimmed();
    updated.category = book.category.trimmed();
    updated.available = book.total - borrowed;
    updated.archived = existing.archived;
    if (const auto saved = books.save(updated, false, &existing); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("图书《%1》已保存。").arg(updated.title));
}

OperationResult BookApplicationService::removeBook(const Session &actor, int bookId)
{
    if (const auto permitted = requireBookManager(actor); !permitted.ok) return permitted;
    Book book;
    bool found = false;
    const auto lookup = books.findById(bookId, book, found);
    if (!lookup.ok) return lookup;
    if (!found) return OperationResult::failure(QStringLiteral("图书不存在，无法删除。"), ErrorCode::NotFound);
    const int borrowed = book.total - book.available;
    if (borrowed > 0) {
        return OperationResult::failure(QStringLiteral("图书《%1》仍有 %2 册在借，不能删除；可以先执行下架。").arg(book.title).arg(borrowed), ErrorCode::Conflict);
    }
    const auto title = book.title;
    if (const auto removed = books.remove(book); !removed.ok) return removed;
    return OperationResult::success(QStringLiteral("图书《%1》已删除。").arg(title));
}

OperationResult BookApplicationService::archiveBook(const Session &actor, int bookId)
{
    if (const auto permitted = requireBookManager(actor); !permitted.ok) return permitted;
    Book book;
    bool found = false;
    if (const auto lookup = books.findById(bookId, book, found); !lookup.ok) return lookup;
    if (!found) return OperationResult::failure(QStringLiteral("图书不存在，无法下架。"), ErrorCode::NotFound);
    if (book.archived) return OperationResult::success(QStringLiteral("图书已经处于下架状态。"));
    const int borrowed = book.total - book.available;
    if (borrowed > 0) {
        return OperationResult::failure(QStringLiteral("图书《%1》仍有 %2 册在借，归还后才能下架。").arg(book.title).arg(borrowed), ErrorCode::Conflict);
    }
    if (const auto saved = books.setArchived(bookId, true); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("图书《%1》已下架。").arg(book.title));
}

OperationResult BookApplicationService::restoreBook(const Session &actor, int bookId)
{
    if (const auto permitted = requireBookManager(actor); !permitted.ok) return permitted;
    Book book;
    bool found = false;
    if (const auto lookup = books.findById(bookId, book, found); !lookup.ok) return lookup;
    if (!found) return OperationResult::failure(QStringLiteral("图书不存在，无法恢复上架。"), ErrorCode::NotFound);
    if (!book.archived) return OperationResult::success(QStringLiteral("图书当前处于在架状态。"));
    if (const auto saved = books.setArchived(bookId, false); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("图书《%1》已恢复上架。").arg(book.title));
}

std::optional<Book> BookApplicationService::findBook(int bookId) const
{
    Book book;
    bool found = false;
    if (!books.findById(bookId, book, found).ok || !found) return std::nullopt;
    return book;
}

QueryResult<StockSummary> BookApplicationService::summary() const
{
    QList<Book> all;
    const auto listed = books.listMetadata(all);
    if (!listed.ok) return QueryResult<StockSummary>::failure(listed);
    StockSummary result;
    for (const auto &book : all) {
        if (book.archived) { ++result.archivedTitles; continue; }
        ++result.titles;
        result.totalCopies += book.total;
        result.availableCopies += book.available;
    }
    return QueryResult<StockSummary>::success(QList<StockSummary>{result},
                                              PageRequest{1, PageRequest::MaximumPageSize}, 1);
}

int BookApplicationService::nextBookId() const
{
    int maxId = 1000;
    QList<Book> all;
    if (books.listMetadata(all).ok) {
        for (const auto &book : all) maxId = qMax(maxId, book.id);
    }
    return maxId + 1;
}

QStringList BookApplicationService::categoryOptions() const
{
    QStringList result;
    QList<Book> all;
    if (!books.listMetadata(all).ok) return result;
    for (const auto &book : all) {
        const auto category = book.category.trimmed();
        if (category.isEmpty()) continue;
        if (std::none_of(result.cbegin(), result.cend(), [&category](const QString &item) {
                return item.compare(category, Qt::CaseInsensitive) == 0;
            })) {
            result.append(category);
        }
    }
    return result;
}

OperationResult BookApplicationService::validate(const Book &book, bool isNew) const
{
    if (book.title.trimmed().isEmpty()) return OperationResult::failure(QStringLiteral("书名不能为空。"), ErrorCode::Validation);
    if (book.total <= 0) return OperationResult::failure(QStringLiteral("图书总量至少为 1 册。"), ErrorCode::Validation);
    const auto category = book.category.trimmed();
    if (category.isEmpty()) return OperationResult::failure(QStringLiteral("请选择图书分类。"), ErrorCode::Validation);
    QList<Kind> all;
    if (!kinds.list(all).ok) return OperationResult::failure(QStringLiteral("分类数据读取失败，请稍后重试。"), ErrorCode::Unavailable);
    if (all.isEmpty()) return OperationResult::success();
    const auto found = std::find_if(all.cbegin(), all.cend(), [&category](const Kind &kind) {
        return kind.name.compare(category, Qt::CaseInsensitive) == 0;
    });
    if (found == all.cend()) {
        return OperationResult::failure(QStringLiteral("分类“%1”不存在，请先在分类管理中创建。").arg(category), ErrorCode::Validation);
    }
    if (isNew && !found->enabled) {
        return OperationResult::failure(QStringLiteral("分类“%1”已停用，不能新增图书。").arg(found->name), ErrorCode::Validation);
    }
    return OperationResult::success();
}

QueryResult<Kind> BookApplicationService::queryKinds(bool enabledOnly) const
{
    QList<Kind> all;
    const auto listed = kinds.list(all);
    if (!listed.ok) return QueryResult<Kind>::failure(listed);
    if (enabledOnly) {
        all.erase(std::remove_if(all.begin(), all.end(), [](const Kind &kind) {
                      return !kind.enabled;
                  }),
                  all.end());
    }
    return QueryResult<Kind>::success(all, PageRequest{1, PageRequest::MaximumPageSize},
                                      all.size());
}

OperationResult BookApplicationService::saveKind(const Session &actor, const Kind &kind)
{
    if (const auto permitted = requireKindManager(actor); !permitted.ok) return permitted;
    Kind candidate = kind;
    candidate.code = candidate.code.trimmed();
    candidate.name = candidate.name.trimmed();
    candidate.description = candidate.description.trimmed();
    // QString 默认构造是 null（不是空串），直接绑定会写入 NULL 并被 NOT NULL 约束拒绝。
    if (candidate.description.isNull()) candidate.description = QStringLiteral("");
    if (candidate.code.isEmpty()) return OperationResult::failure(QStringLiteral("分类编码不能为空。"), ErrorCode::Validation);
    if (candidate.name.isEmpty()) return OperationResult::failure(QStringLiteral("分类名称不能为空。"), ErrorCode::Validation);
    QList<Kind> all;
    if (!kinds.list(all).ok) return OperationResult::failure(QStringLiteral("分类数据读取失败，请稍后重试。"), ErrorCode::Unavailable);
    const bool isNew = candidate.id <= 0;
    std::optional<Kind> existing;
    if (!isNew) {
        for (const auto &item : all) if (item.id == candidate.id) existing = item;
        if (!existing) return OperationResult::failure(QStringLiteral("分类不存在，无法编辑。"), ErrorCode::NotFound);
    }
    for (const auto &item : all) {
        if (item.id == candidate.id) continue;
        if (item.code.compare(candidate.code, Qt::CaseInsensitive) == 0)
            return OperationResult::failure(QStringLiteral("分类编码“%1”已被使用。").arg(candidate.code), ErrorCode::Conflict);
        if (item.name.compare(candidate.name, Qt::CaseInsensitive) == 0)
            return OperationResult::failure(QStringLiteral("分类名称“%1”已被使用。").arg(candidate.name), ErrorCode::Conflict);
    }
    if (isNew) {
        candidate.id = nextKindId();
        if (const auto saved = kinds.save(candidate, {}); !saved.ok) return saved;
        // 仓储可能在事务内因并发重新分配编号，按名称读回真实编号再反馈给用户。
        if (const auto created = findKindByName(candidate.name)) candidate.id = created->id;
        return OperationResult::success(QStringLiteral("分类“%1”已新增，编号 %2。")
                                            .arg(candidate.name).arg(candidate.id));
    }
    const auto oldName = existing->name;
    if (const auto saved = kinds.save(candidate, oldName, &*existing); !saved.ok) return saved;
    if (oldName != candidate.name) {
        return OperationResult::success(QStringLiteral("分类“%1”已保存，%2 种图书的分类已同步更新。")
                                            .arg(candidate.name).arg(bookCount(candidate.name)));
    }
    return OperationResult::success(QStringLiteral("分类“%1”已保存。").arg(candidate.name));
}

OperationResult BookApplicationService::disableKind(const Session &actor, int kindId)
{
    if (const auto permitted = requireKindManager(actor); !permitted.ok) return permitted;
    const auto existing = findKind(kindId);
    if (!existing) return OperationResult::failure(QStringLiteral("分类不存在，无法停用。"), ErrorCode::NotFound);
    if (!existing->enabled) return OperationResult::success(QStringLiteral("分类已经处于停用状态。"));
    const int affected = bookCount(existing->name);
    if (const auto saved = kinds.setEnabled(kindId, false); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("分类“%1”已停用，该分类下现有 %2 种在架图书（仍可查询和编辑）。")
                                        .arg(existing->name).arg(affected));
}

OperationResult BookApplicationService::enableKind(const Session &actor, int kindId)
{
    if (const auto permitted = requireKindManager(actor); !permitted.ok) return permitted;
    const auto existing = findKind(kindId);
    if (!existing) return OperationResult::failure(QStringLiteral("分类不存在，无法启用。"), ErrorCode::NotFound);
    if (existing->enabled) return OperationResult::success(QStringLiteral("分类已经处于启用状态。"));
    if (const auto saved = kinds.setEnabled(kindId, true); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("分类“%1”已启用。").arg(existing->name));
}

OperationResult BookApplicationService::removeKind(const Session &actor, int kindId)
{
    if (const auto permitted = requireKindManager(actor); !permitted.ok) return permitted;
    const auto existing = findKind(kindId);
    if (!existing) return OperationResult::failure(QStringLiteral("分类不存在，无法删除。"), ErrorCode::NotFound);
    int count = 0;
    if (const auto counted = kinds.bookCount(existing->name, true, count); !counted.ok) return counted;
    if (count > 0) {
        return OperationResult::failure(QStringLiteral("分类“%1”仍被 %2 种图书使用，不能删除；请先修改图书分类。")
                                            .arg(existing->name).arg(count), ErrorCode::Conflict);
    }
    if (const auto removed = kinds.remove(*existing); !removed.ok) return removed;
    return OperationResult::success(QStringLiteral("分类“%1”已删除。").arg(existing->name));
}

std::optional<Kind> BookApplicationService::findKind(int kindId) const
{
    Kind kind; bool found = false;
    if (!kinds.findById(kindId, kind, found).ok || !found) return std::nullopt;
    return kind;
}

std::optional<Kind> BookApplicationService::findKindByName(const QString &name) const
{
    Kind kind; bool found = false;
    if (!kinds.findByName(name, kind, found).ok || !found) return std::nullopt;
    return kind;
}

int BookApplicationService::bookCount(const QString &kindName) const
{
    int count = 0;
    kinds.bookCount(kindName, false, count);
    return count;
}

int BookApplicationService::nextKindId() const
{
    int maxId = 0;
    QList<Kind> all;
    if (kinds.list(all).ok) {
        for (const auto &kind : all) maxId = qMax(maxId, kind.id);
    }
    return maxId + 1;
}

} // namespace Library::Application
