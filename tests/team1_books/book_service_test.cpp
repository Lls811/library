#include <QtTest>

#include "application/AuthApplicationService.h"
#include "application/BookApplicationService.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Application;

namespace {

Session librarianSession()
{
    Session session;
    session.authenticated = true;
    session.userId = 10000;
    session.username = QStringLiteral("admin");
    session.displayName = QStringLiteral("管理员");
    session.role = WorkerRole::Librarian;
    return session;
}

} // namespace

class BookApplicationServiceTest : public QObject
{
    Q_OBJECT
private slots:
    void extendedFieldsSurviveUpdate()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        store.kinds.append({1, QStringLiteral("FIC"), QStringLiteral("文学"), {}, true});
        BookApplicationService service(store, store, auth);
        const Session librarian = librarianSession();
        Book book;
        book.title = QStringLiteral("三体");
        book.author = QStringLiteral("刘慈欣");
        book.category = QStringLiteral("文学");
        book.total = 3;
        book.publisher = QStringLiteral("重庆出版社");
        book.isbn = QStringLiteral("978-7-5366");
        book.description = QStringLiteral("科幻小说");
        book.tags = {QStringLiteral("科幻"), QStringLiteral("经典")};
        QVERIFY(service.addBook(librarian, book).ok);
        const auto id = store.books.first().id;
        auto updated = *service.findBook(id);
        updated.title = QStringLiteral("三体（新版）");
        updated.total = 4;
        QVERIFY(service.updateBook(librarian, updated).ok);
        const auto saved = *service.findBook(id);
        QCOMPARE(saved.title, QStringLiteral("三体（新版）"));
        QCOMPARE(saved.isbn, QStringLiteral("978-7-5366"));
        QCOMPARE(saved.tags.size(), 2);
        BookQuery query;
        query.keyword = QStringLiteral("三体");
        QCOMPARE(service.searchAllBooks(query).size(), 1);
    }

    void archiveAndPaginationRemainConsistent()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        BookApplicationService service(store, store, auth);
        const Session librarian = librarianSession();
        for (int i = 0; i < 5; ++i) {
            Book book;
            book.id = 10 + i;
            book.title = QStringLiteral("Book %1").arg(i);
            book.category = QStringLiteral("CS");
            book.total = 2;
            book.available = 2;
            store.books.append(book);
        }
        BookQuery query;
        PageRequest page{2, 2};
        const auto result = service.searchBooks(query, page);
        QVERIFY(result.ok);
        QCOMPARE(result.totalItems, 5);
        QCOMPARE(result.items.size(), 2);
        QCOMPARE(result.items.first().id, 12);
        QCOMPARE(result.totalPages(), 3);
        QVERIFY(service.archiveBook(librarian, 10).ok);
        query.includeArchived = true;
        QCOMPARE(service.searchBooks(query, PageRequest{1, 100}).totalItems, 5);
        QCOMPARE(service.summary().items.first().archivedTitles, 1);
        QVERIFY(service.restoreBook(librarian, 10).ok);
        QCOMPARE(service.summary().items.first().archivedTitles, 0);
    }

    void categoryRenameUpdatesBooksAndProtectsReferences()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        store.kinds.append({1, QStringLiteral("OLD"), QStringLiteral("旧分类"), {}, true});
        Book book;
        book.id = 7;
        book.title = QStringLiteral("Book");
        book.category = QStringLiteral("旧分类");
        store.books.append(book);
        BookApplicationService books(store, store, auth);
        const Session librarian = librarianSession();
        Kind renamed = store.kinds.first();
        renamed.name = QStringLiteral("新分类");
        QVERIFY(books.saveKind(librarian, renamed).ok);
        QCOMPARE(store.books.first().category, QStringLiteral("新分类"));
        const auto result = books.removeKind(librarian, 1);
        QVERIFY(!result.ok);
        QCOMPARE(result.code, ErrorCode::Conflict);
    }

    void kindManagementRejectsNonLibrarianWithClearReason()
    {
        // 应用层回归：分类操作与图书操作共用 manage_books 权限，但管理员账号
        // 失败时必须明确说"分类/馆员"，否则无法判断为什么新增分类没有生效。
        InMemoryStore store;
        AuthApplicationService auth(store);
        store.kinds.append({1, QStringLiteral("LEGACY-1"), QStringLiteral("计算机"), {}, true});
        BookApplicationService service(store, store, auth);
        Session admin = librarianSession();
        admin.role = WorkerRole::Administrator;
        admin.isSuperAdmin = true;
        Kind candidate;
        candidate.code = QStringLiteral("ART");
        candidate.name = QStringLiteral("艺术");

        const auto rejected = service.saveKind(admin, candidate);
        QVERIFY(!rejected.ok);
        QCOMPARE(rejected.code, ErrorCode::Forbidden);
        QVERIFY2(rejected.message.contains(QStringLiteral("分类"))
                     && rejected.message.contains(QStringLiteral("馆员")),
                 qPrintable(rejected.message));
        QCOMPARE(store.kinds.size(), 1);
        const auto created = service.saveKind(librarianSession(), candidate);
        QVERIFY2(created.ok, qPrintable(created.message));
        QCOMPARE(store.kinds.size(), 2);
    }
};

QTEST_GUILESS_MAIN(BookApplicationServiceTest)
#include "book_service_test.moc"
