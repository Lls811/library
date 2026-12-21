#include <QtTest>

#include "presentation/pages/bookdetailpage.h"
#include "presentation/pages/bookspage.h"

#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QLineEdit>
#include <QPushButton>

class BookPagesTest : public QObject
{
    Q_OBJECT

private slots:
    void categoryFilterNarrowsCatalog()
    {
        QList<Book> books{
            {1, QStringLiteral("三体"), QStringLiteral("刘慈欣"), QStringLiteral("科幻"), 4, 2},
            {2, QStringLiteral("百年孤独"), QStringLiteral("马尔克斯"), QStringLiteral("文学"), 3, 3}
        };
        Library::Presentation::BooksPage page(books);
        auto *list = page.findChild<QListWidget *>(QStringLiteral("bookCatalog"));

        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        page.setCategoryFilter(QStringLiteral("文学"));
        QCOMPARE(list->count(), 1);
        QCOMPARE(list->item(0)->data(Qt::UserRole).toInt(), 2);
        books.removeAt(1);
        page.setBooks(books);
        QCOMPARE(list->count(), 1);
        QCOMPARE(list->item(0)->data(Qt::UserRole).toInt(), 1);
    }

    void archivedBooksAreNotShownInCatalogOrDetails()
    {
        Book book{1, QStringLiteral("已下架"), QStringLiteral("作者"),
                  QStringLiteral("文学"), 1, 1};
        book.archived = true;
        QList<Book> books{book};

        Library::Presentation::BooksPage catalog(books);
        auto *list = catalog.findChild<QListWidget *>(QStringLiteral("bookCatalog"));
        auto *emptyState = catalog.findChild<QLabel *>(QStringLiteral("emptyState"));
        auto *clearFilters = catalog.findChild<QPushButton *>(
            QStringLiteral("clearFiltersButton"));
        QVERIFY(list);
        QVERIFY(emptyState);
        QVERIFY(clearFilters);
        QCOMPARE(list->count(), 0);
        QCOMPARE(emptyState->text(), QStringLiteral("当前没有可浏览的图书"));
        QVERIFY(clearFilters->isHidden());

        Library::Presentation::BookDetailPage detail(books);
        QVERIFY(!detail.showBook(1));
    }

    void catalogSearchIncludesPublisherAndIsbn()
    {
        Book book{1, QStringLiteral("示例书"), QStringLiteral("作者"), QStringLiteral("文学"), 1, 1};
        book.publisher = QStringLiteral("测试出版社");
        book.isbn = QStringLiteral("978-7-0000");
        QList<Book> books{book};
        Library::Presentation::BooksPage page(books);
        auto *search = page.findChild<QLineEdit *>();
        auto *list = page.findChild<QListWidget *>(QStringLiteral("bookCatalog"));

        QVERIFY(search);
        QVERIFY(list);
        search->setText(QStringLiteral("978-7-0000"));
        QCOMPARE(list->count(), 1);
        search->setText(QStringLiteral("不存在"));
        QCOMPARE(list->count(), 0);
        QVERIFY(!page.findChild<QLabel *>(QStringLiteral("emptyState"))->isHidden());
        page.setSearchQuery(QStringLiteral("示例书"));
        QCOMPARE(list->count(), 1);
    }

    void availabilityFilterAndClearFiltersGuideCatalogSearch()
    {
        QList<Book> books{
            {1, QStringLiteral("可借书"), QStringLiteral("作者"), QStringLiteral("文学"), 2, 1},
            {2, QStringLiteral("借出书"), QStringLiteral("作者"), QStringLiteral("科幻"), 1, 0}
        };
        Library::Presentation::BooksPage page(books);
        auto *list = page.findChild<QListWidget *>(QStringLiteral("bookCatalog"));
        auto *availability = page.findChild<QComboBox *>(QStringLiteral("availabilityFilter"));
        auto *search = page.findChild<QLineEdit *>();
        auto *clear = page.findChild<QPushButton *>(QStringLiteral("clearFiltersButton"));
        auto *summary = page.findChild<QLabel *>(QStringLiteral("resultSummary"));

        QVERIFY(list);
        QVERIFY(availability);
        QVERIFY(search);
        QVERIFY(clear);
        QVERIFY(summary);
        availability->setCurrentIndex(1);
        QCOMPARE(list->count(), 1);
        QCOMPARE(list->item(0)->data(Qt::UserRole).toInt(), 1);
        QCOMPARE(summary->text(), QStringLiteral("找到 1 本图书"));

        search->setText(QStringLiteral("不存在"));
        QCOMPARE(list->count(), 0);
        QVERIFY(!clear->isHidden());
        clear->click();
        QCOMPARE(list->count(), 2);
        QCOMPARE(availability->currentData().toInt(), 0);
        QVERIFY(search->text().isEmpty());
    }

    void detailDisplaysMetadataAndHandlesUnavailableBooks()
    {
        Book book{7, QStringLiteral("三体"), QStringLiteral("刘慈欣"), QStringLiteral("科幻"), 2, 0};
        book.publisher = QStringLiteral("重庆出版社");
        book.isbn = QStringLiteral("978-7-5366-9293-0");
        book.description = QStringLiteral("科幻小说简介");
        QList<Book> books{book};
        Library::Presentation::BookDetailPage page(books);

        QVERIFY(page.showBook(7));
        auto *title = page.findChild<QLabel *>(QStringLiteral("bookTitle"));
        auto *metadata = page.findChild<QLabel *>(QStringLiteral("bookMetadata"));
        auto *description = page.findChild<QLabel *>(QStringLiteral("bookDescription"));
        auto *borrow = page.findChild<QPushButton *>(QStringLiteral("primaryButton"));
        auto *reserve = page.findChild<QPushButton *>(QStringLiteral("reserveButton"));
        auto *authorBooks = page.findChild<QPushButton *>(QStringLiteral("authorBooksButton"));
        auto *publisherBooks = page.findChild<QPushButton *>(QStringLiteral("publisherBooksButton"));
        QVERIFY(title);
        QVERIFY(metadata);
        QVERIFY(description);
        QVERIFY(borrow);
        QVERIFY(reserve);
        QVERIFY(authorBooks);
        QVERIFY(publisherBooks);
        QCOMPARE(title->text(), QStringLiteral("三体"));
        QVERIFY(metadata->text().contains(QStringLiteral("重庆出版社")));
        QCOMPARE(description->text(), QStringLiteral("科幻小说简介"));
        QVERIFY(!borrow->isEnabled());
        QVERIFY(reserve->isEnabled());
        QVERIFY(!reserve->isHidden());
        QSignalSpy relatedSpy(&page, &Library::Presentation::BookDetailPage::relatedBooksRequested);
        authorBooks->click();
        QCOMPARE(relatedSpy.takeFirst().at(0).toString(), QStringLiteral("刘慈欣"));
        publisherBooks->click();
        QCOMPARE(relatedSpy.takeFirst().at(0).toString(), QStringLiteral("重庆出版社"));
        QVERIFY(!page.showBook(99));
        QCOMPARE(title->text(), QStringLiteral("未找到该图书"));
    }

    void detailBorrowActionRespectsAvailabilityAndPermission()
    {
        QList<Book> books{
            {3, QStringLiteral("有库存"), QStringLiteral("作者"), QStringLiteral("分类"), 2, 1}
        };
        Library::Presentation::BookDetailPage page(books);
        auto *borrow = page.findChild<QPushButton *>(QStringLiteral("primaryButton"));

        QVERIFY(page.showBook(3));
        QVERIFY(borrow->isEnabled());
        page.setBorrowAllowed(false);
        QVERIFY(!borrow->isEnabled());
        auto *reserve = page.findChild<QPushButton *>(QStringLiteral("reserveButton"));
        QVERIFY(reserve);
        QVERIFY(reserve->isHidden());
        page.setBorrowAllowed(true);
        QVERIFY(borrow->isEnabled());
    }
};

QTEST_MAIN(BookPagesTest)
#include "book_pages_test.moc"
