#include <QtTest>

#include "include/team1_books/bookservice.h"

using namespace Library;
using namespace Library::Team1;

class BookServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void updatePreservesAndPersistsExtendedBookFields()
    {
        QList<Book> books;
        QList<Kind> kinds{{1, QStringLiteral("FIC"), QStringLiteral("文学"), {}, true}};
        BookService service(books, kinds);

        Book book;
        book.title = QStringLiteral("三体");
        book.author = QStringLiteral("刘慈欣");
        book.category = QStringLiteral("文学");
        book.total = 3;
        book.publisher = QStringLiteral("重庆出版社");
        book.isbn = QStringLiteral("978-7-5366");
        book.description = QStringLiteral("科幻小说");
        book.coverPath = QStringLiteral("cover.png");
        book.location = QStringLiteral("A-01");
        book.tags = {QStringLiteral("科幻"), QStringLiteral("经典")};
        QVERIFY(service.addBook(book).ok);

        Book updated = books.first();
        updated.title = QStringLiteral("三体（新版）");
        updated.total = 4;
        updated.description = QStringLiteral("新版简介");
        QVERIFY(service.updateBook(updated).ok);

        QCOMPARE(books.first().title, QStringLiteral("三体（新版）"));
        QCOMPARE(books.first().publisher, QStringLiteral("重庆出版社"));
        QCOMPARE(books.first().isbn, QStringLiteral("978-7-5366"));
        QCOMPARE(books.first().description, QStringLiteral("新版简介"));
        QCOMPARE(books.first().coverPath, QStringLiteral("cover.png"));
        QCOMPARE(books.first().location, QStringLiteral("A-01"));
        QCOMPARE(books.first().tags.size(), 2);
        QCOMPARE(service.searchBooks(QStringLiteral("重庆出版社")).size(), 1);
        QCOMPARE(service.searchBooks(QStringLiteral("978-7-5366")).size(), 1);
    }

    void archiveFiltersBooksAndKeepsThemRestorable()
    {
        QList<Book> books;
        QList<Kind> kinds{{1, QStringLiteral("SCI"), QStringLiteral("科幻"), {}, true}};
        BookService service(books, kinds);

        Book book;
        book.title = QStringLiteral("三体");
        book.category = QStringLiteral("科幻");
        book.total = 2;
        QVERIFY(service.addBook(book).ok);
        const int id = books.first().id;

        QVERIFY(service.archiveBook(id).ok);
        QCOMPARE(service.searchBooks().size(), 0);
        BookQuery archivedQuery;
        archivedQuery.includeArchived = true;
        QCOMPARE(service.searchBooks(archivedQuery).size(), 1);
        QCOMPARE(service.summary().archivedTitles, 1);

        QVERIFY(service.restoreBook(id).ok);
        QCOMPARE(service.searchBooks().size(), 1);
    }

    void categoryRenameUpdatesBooksAndDeleteProtectsArchivedReferences()
    {
        QList<Book> books;
        Book book;
        book.id = 7;
        book.category = QStringLiteral("旧分类");
        book.archived = true;
        books.append(book);

        QList<Kind> kinds{{1, QStringLiteral("OLD"), QStringLiteral("旧分类"), {}, true}};
        KindService service(kinds, books);

        Kind renamed = kinds.first();
        renamed.name = QStringLiteral("新分类");
        QVERIFY(service.saveKind(renamed).ok);
        QCOMPARE(books.first().category, QStringLiteral("新分类"));

        const auto result = service.removeKind(1);
        QVERIFY(!result.ok);
        QCOMPARE(kinds.size(), 1);
    }
};

QTEST_GUILESS_MAIN(BookServiceTest)
#include "book_service_test.moc"
