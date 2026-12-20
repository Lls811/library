#include "include/team1_books/bookservice.h"

#include "include/database/librarydatabase.h"

#include <algorithm>

namespace Library::Team1 {
namespace {

// 分类按名称关联图书（books.category 保存分类名称），比较时忽略大小写。
const Kind *findKindByNameIn(const QList<Kind> &kinds, const QString &name)
{
    const auto target = name.trimmed();
    if (target.isEmpty()) {
        return nullptr;
    }
    for (const auto &kind : kinds) {
        if (kind.name.compare(target, Qt::CaseInsensitive) == 0) {
            return &kind;
        }
    }
    return nullptr;
}

int indexOfBook(const QList<Book> &books, int bookId)
{
    for (int i = 0; i < int(books.size()); ++i) {
        if (books.at(i).id == bookId) {
            return i;
        }
    }
    return -1;
}

} // namespace

BookService::BookService(QList<Book> &bookList, QList<Kind> &kindList)
    : books(bookList), kinds(kindList)
{
}

QList<Book> BookService::searchBooks(const QString &keyword) const
{
    BookQuery query;
    query.keyword = keyword;
    return searchBooks(query);
}

QList<Book> BookService::searchBooks(const BookQuery &query) const
{
    const auto keyword = query.keyword.trimmed();
    const auto kindName = query.kindName.trimmed();

    QList<Book> result;
    for (const auto &book : books) {
        if (!query.includeArchived && book.archived) {
            continue;
        }
        if (!kindName.isEmpty()
            && book.category.compare(kindName, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (query.onlyAvailable && book.available <= 0) {
            continue;
        }
        if (!keyword.isEmpty()) {
            // 编号、书名、作者、分类一起做不区分大小写的模糊匹配。
            const auto searchable = QStringList{QString::number(book.id), book.title,
                                                book.author, book.category, book.publisher,
                                                book.isbn}
                                        .join(' ');
            if (!searchable.contains(keyword, Qt::CaseInsensitive)) {
                continue;
            }
        }
        result.append(book);
    }
    return result;
}

OperationResult BookService::addBook(const Book &book)
{
    Book candidate = book;
    if (candidate.id <= 0) {
        candidate.id = nextBookId();
    } else if (findBook(candidate.id) != nullptr) {
        return OperationResult::failure(
            QStringLiteral("图书编号 %1 已存在，请换一个编号。").arg(candidate.id));
    }

    const auto checked = validate(candidate, true);
    if (!checked.ok) {
        return checked;
    }

    candidate.title = candidate.title.trimmed();
    candidate.author = candidate.author.trimmed();
    candidate.category = candidate.category.trimmed();
    candidate.available = candidate.total;
    candidate.archived = false;
    if (database) {
        const auto saved = database->saveBookRecord(candidate, true);
        if (!saved.ok) {
            return saved;
        }
    }
    books.append(candidate);
    return OperationResult::success(
        QStringLiteral("图书《%1》已新增，编号 %2。").arg(candidate.title).arg(candidate.id));
}

OperationResult BookService::updateBook(const Book &book)
{
    const int index = indexOfBook(books, book.id);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("图书不存在，无法编辑。"));
    }

    const Book existing = books.at(index);
    const int borrowed = existing.total - existing.available; //已借出册数

    const auto checked = validate(book, false);
    if (!checked.ok) {
        return checked;
    }
    if (book.total < borrowed) {
        return OperationResult::failure(
            QStringLiteral("总量不能小于已借出的 %1 册。").arg(borrowed));
    }

    Book updated = book;
    updated.title = book.title.trimmed();
    updated.author = book.author.trimmed();
    updated.category = book.category.trimmed();
    updated.total = book.total;
    updated.available = book.total - borrowed;
    updated.archived = existing.archived;
    if (database) {
        const auto saved = database->saveBookRecord(updated, false, &existing);
        if (!saved.ok) {
            return saved;
        }
    }
    books[index] = updated;
    return OperationResult::success(QStringLiteral("图书《%1》已保存。").arg(updated.title));
}

OperationResult BookService::removeBook(int bookId)
{
    const int index = indexOfBook(books, bookId);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("图书不存在，无法删除。"));
    }

    const Book &book = books.at(index);
    const int borrowed = book.total - book.available;
    if (borrowed > 0) {
        return OperationResult::failure(
            QStringLiteral("图书《%1》仍有 %2 册在借，不能删除；可以先执行下架。")
                .arg(book.title)
                .arg(borrowed));
    }

    const auto title = book.title;
    if (database) {
        const auto removed = database->removeBookRecord(book);
        if (!removed.ok) {
            return removed;
        }
    }
    books.removeAt(index);
    return OperationResult::success(QStringLiteral("图书《%1》已删除。").arg(title));
}

OperationResult BookService::archiveBook(int bookId)
{
    const int index = indexOfBook(books, bookId);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("图书不存在，无法下架。"));
    }
    if (books.at(index).archived) {
        return OperationResult::success(QStringLiteral("图书已经处于下架状态。"));
    }

    // 先把书名和已借册数拷贝出来：修改 books 时 Qt5 的隐式共享会重新分配内存，
    // 之前取得的元素引用会失效。
    const auto title = books.at(index).title;
    const int borrowed = books.at(index).total - books.at(index).available;
    if (borrowed > 0) {
        return OperationResult::failure(
            QStringLiteral("图书《%1》仍有 %2 册在借，归还后才能下架。")
                .arg(title)
                .arg(borrowed));
    }

    if (database) {
        const auto saved = database->setBookArchived(bookId, true);
        if (!saved.ok) {
            return saved;
        }
    }
    books[index].archived = true;
    return OperationResult::success(QStringLiteral("图书《%1》已下架。").arg(title));
}

OperationResult BookService::restoreBook(int bookId)
{
    const int index = indexOfBook(books, bookId);
    if (index < 0) {
        return OperationResult::failure(QStringLiteral("图书不存在，无法恢复上架。"));
    }
    if (!books.at(index).archived) {
        return OperationResult::success(QStringLiteral("图书当前处于在架状态。"));
    }

    if (database) {
        const auto saved = database->setBookArchived(bookId, false);
        if (!saved.ok) {
            return saved;
        }
    }
    books[index].archived = false;
    return OperationResult::success(
        QStringLiteral("图书《%1》已恢复上架。").arg(books.at(index).title));
}

const Book *BookService::findBook(int bookId) const
{
    const int index = indexOfBook(books, bookId);
    return index < 0 ? nullptr : &books.at(index);
}

Book *BookService::findBook(int bookId)
{
    const int index = indexOfBook(books, bookId);
    return index < 0 ? nullptr : &books[index];
}

StockSummary BookService::summary() const
{
    StockSummary result;
    for (const auto &book : books) {
        if (book.archived) {
            ++result.archivedTitles;
            continue;
        }
        ++result.titles;
        result.totalCopies += book.total;
        result.availableCopies += book.available;
    }
    return result;
}

int BookService::nextBookId() const
{
    int maxId = 1000;
    for (const auto &book : books) {
        maxId = qMax(maxId, book.id);
    }
    return maxId + 1;
}

QStringList BookService::categoryOptions() const
{
    QStringList result;
    for (const auto &book : books) {
        const auto category = book.category.trimmed();
        if (category.isEmpty()) {
            continue;
        }
        bool exists = false;
        for (const auto &item : result) {
            if (item.compare(category, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            result.append(category);
        }
    }
    return result;
}

OperationResult BookService::validate(const Book &book, bool isNew) const
{
    if (book.title.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("书名不能为空。"));
    }
    if (book.total <= 0) {
        return OperationResult::failure(QStringLiteral("图书总量至少为 1 册。"));
    }

    const auto category = book.category.trimmed();
    if (category.isEmpty()) {
        return OperationResult::failure(QStringLiteral("请选择图书分类。"));
    }

    // kinds 为空时（例如尚未导入分类数据）允许使用自由文本分类，避免整个模块无法录入。
    if (!kinds.isEmpty()) {
        const Kind *kind = findKindByNameIn(kinds, category);
        if (kind == nullptr) {
            return OperationResult::failure(
                QStringLiteral("分类“%1”不存在，请先在分类管理中创建。").arg(category));
        }
        if (isNew && !kind->enabled) {
            return OperationResult::failure(
                QStringLiteral("分类“%1”已停用，不能新增图书。").arg(kind->name));
        }
    }
    return OperationResult::success();
}

} // namespace Library::Team1
