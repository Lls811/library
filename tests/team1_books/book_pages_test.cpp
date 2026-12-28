#include <QtTest>

#include "presentation/pages/bookdetailpage.h"
#include "presentation/pages/bookspage.h"
#include "presentation/widgets/bookcover.h"

#include <QComboBox>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QTemporaryDir>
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

    void newEmptyKindAppearsInCatalogFilter()
    {
        Book book{1, QStringLiteral("三体"), QStringLiteral("刘慈欣"), QStringLiteral("科幻"), 4, 2};
        Library::Presentation::BooksPage page({book});
        auto *filter = page.findChild<QComboBox *>(QStringLiteral("categoryFilter"));
        QVERIFY(filter);
        QCOMPARE(filter->count(), 2); // 全部分类 + 科幻

        // 新增但暂无图书的分类也必须出现在筛选器里，否则读者端看不出分类已生效。
        page.setCategories({QStringLiteral("科幻"), QStringLiteral("艺术")});
        QVERIFY(filter->findText(QStringLiteral("艺术")) >= 0);
        QCOMPARE(filter->count(), 3);
        auto *list = page.findChild<QListWidget *>(QStringLiteral("bookCatalog"));
        QCOMPARE(list->count(), 1); // 空分类不影响当前目录内容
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

    void detailActionsMatchRolePermissions()
    {
        Book book{5, QStringLiteral("软件工程"), QStringLiteral("张海藩"),
                  QStringLiteral("计算机"), 3, 2};
        Library::Presentation::BookDetailPage page({book});
        QVERIFY(page.showBook(5));

        auto *borrow = page.findChild<QPushButton *>(QStringLiteral("primaryButton"));
        auto *reserve = page.findChild<QPushButton *>(QStringLiteral("reserveButton"));
        auto *history = page.findChild<QPushButton *>(QStringLiteral("loanHistoryButton"));
        auto *edit = page.findChild<QPushButton *>(QStringLiteral("editBookButton"));
        QVERIFY(borrow && reserve && history && edit);
        QCOMPARE(history->text(), QStringLiteral("查看书本借阅情况"));
        QCOMPARE(edit->text(), QStringLiteral("编辑图书"));

        // 读者：办理借阅可用，馆员操作按钮不出现。
        QVERIFY(!borrow->isHidden());
        QVERIFY(borrow->isEnabled());
        QVERIFY(history->isHidden());
        QVERIFY(edit->isHidden());

        // 馆员：不出现办理借阅/预约，改为查看借阅情况与编辑图书并发出跳转信号。
        page.setActionRole(Library::WorkerRole::Librarian);
        QVERIFY(borrow->isHidden());
        QVERIFY(reserve->isHidden());
        QVERIFY(!history->isHidden());
        QVERIFY(!edit->isHidden());
        QSignalSpy historySpy(&page, &Library::Presentation::BookDetailPage::loanHistoryRequested);
        QSignalSpy editSpy(&page, &Library::Presentation::BookDetailPage::editBookRequested);
        history->click();
        edit->click();
        QCOMPARE(historySpy.count(), 1);
        QCOMPARE(historySpy.takeFirst().at(0).toInt(), 5);
        QCOMPARE(editSpy.count(), 1);
        QCOMPARE(editSpy.takeFirst().at(0).toInt(), 5);

        // 管理员：无图书管理/借阅管理权限，不显示业务操作按钮。
        page.setActionRole(Library::WorkerRole::Administrator);
        QVERIFY(borrow->isHidden());
        QVERIFY(reserve->isHidden());
        QVERIFY(history->isHidden());
        QVERIFY(edit->isHidden());
    }

    void coverBytesFromDatabaseRenderInBookDetails()
    {
        QImage image(40, 60, QImage::Format_RGB32);
        image.fill(Qt::red);

        // 模拟图片文件入库：写入字节后再从图书记录的 coverData 渲染。
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("cover.png"));
        QVERIFY(image.save(path));
        QString error;
        const auto stored = Library::Presentation::BookCover::fromFile(path, &error);
        QVERIFY2(!stored.isEmpty(), qPrintable(error));

        Book book{1, QStringLiteral("带封面的书"), QStringLiteral("作者"),
                  QStringLiteral("文学"), 1, 1};
        book.coverData = stored;
        book.coverPath = QStringLiteral("cover.png"); // 仅文件名，不依赖本地绝对路径
        const QPixmap cover = Library::Presentation::BookCover::pixmap(book, QSize(60, 90), {});
        QVERIFY(!cover.isNull());
        const QColor pixel = cover.toImage().pixelColor(20, 30);
        QVERIFY(pixel.red() > 240);  // 编码后仍保持红色封面
        QVERIFY(pixel.green() < 40);
        QVERIFY(pixel.blue() < 40);

        Library::Presentation::BookDetailPage page({book});
        QVERIFY(page.showBook(1));
        auto *label = page.findChild<QLabel *>(QStringLiteral("bookCoverLarge"));
        QVERIFY(label);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        QVERIFY(!label->pixmap().isNull());
#else
        QVERIFY(label->pixmap() && !label->pixmap()->isNull());
#endif
    }

    void coverFilterOnlyAdvertisesDecodableFormats()
    {
        const auto readable = QImageReader::supportedImageFormats();
        const auto formats = Library::Presentation::BookCover::supportedFormats();
        QVERIFY(formats.contains(QStringLiteral("png")));
        for (const auto &format : formats) {
            // 过滤器里出现的每个扩展名，本机都必须有对应解码器。
            QVERIFY2(readable.contains(format.toLatin1()), qPrintable(format));
            QVERIFY(Library::Presentation::BookCover::fileFilter()
                        .contains(QStringLiteral("*.") + format));
        }
        if (!readable.contains(QByteArrayLiteral("webp"))) {
            // 缺少 qwebp 插件时不能把 WEBP 列为「支持的格式」。
            QVERIFY(!formats.contains(QStringLiteral("webp")));
            QVERIFY(!Library::Presentation::BookCover::fileFilter()
                         .contains(QStringLiteral("*.webp")));
        }
        QVERIFY(Library::Presentation::BookCover::formatsText().contains(QStringLiteral("PNG")));
    }

    void unsupportedCoverFormatReportsRealFormatList()
    {
        if (QImageReader::supportedImageFormats().contains(QByteArrayLiteral("webp"))) {
            QSKIP("该环境带 WEBP 解码插件，无法复现不受支持格式。");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("cover.webp"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("RIFF\0\0\0\0WEBPVP8 ", 16);
        file.close();

        QString error;
        const auto bytes = Library::Presentation::BookCover::fromFile(path, &error);
        QVERIFY(bytes.isEmpty());
        QVERIFY2(error.contains(QStringLiteral("WEBP")), qPrintable(error));
        QVERIFY2(error.contains(Library::Presentation::BookCover::formatsText()),
                 qPrintable(error));
    }

    void coverUploadsFromEveryAdvertisedFormatRender()
    {
        const auto writers = QImageWriter::supportedImageFormats();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        int checked = 0;
        for (const char *format : {"PNG", "JPEG", "BMP"}) {
            if (!writers.contains(QByteArray(format)) && !writers.contains(QByteArray(format).toLower())) {
                continue;
            }
            QImage source(40, 60, QImage::Format_RGB32);
            source.fill(Qt::red);
            const QString path = dir.filePath(QStringLiteral("cover_%1.%2")
                                                  .arg(checked).arg(QString(format).toLower()));
            QVERIFY2(source.save(path, format), format);

            QString error;
            const auto stored = Library::Presentation::BookCover::fromFile(path, &error);
            QVERIFY2(!stored.isEmpty(), qPrintable(error));
            // 入库字节必须能被当前 Qt 解码，保证「上传成功即可显示」。
            QVERIFY(!QImage::fromData(stored).isNull());

            Book book{checked + 10, QStringLiteral("封面格式测试"), QStringLiteral("作者"),
                      QStringLiteral("文学"), 1, 1};
            book.coverData = stored;
            book.coverPath = QFileInfo(path).fileName();
            const QPixmap cover = Library::Presentation::BookCover::pixmap(book, QSize(60, 90), {});
            QVERIFY(!cover.isNull());
            const QColor pixel = cover.toImage().pixelColor(20, 30);
            QVERIFY(pixel.red() > 200);
            QVERIFY(pixel.green() < 60);
            QVERIFY(pixel.blue() < 60);
            ++checked;
        }
        QVERIFY(checked >= 1);
    }

    void transparentPngCoverKeepsWhiteBackground()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage source(40, 60, QImage::Format_ARGB32);
        source.fill(Qt::transparent);
        const QString path = dir.filePath(QStringLiteral("alpha.png"));
        QVERIFY(source.save(path, "PNG"));

        QString error;
        const auto stored = Library::Presentation::BookCover::fromFile(path, &error);
        QVERIFY2(!stored.isEmpty(), qPrintable(error));
        const QImage decoded = QImage::fromData(stored).convertToFormat(QImage::Format_RGB32);
        QVERIFY(!decoded.isNull());
        const QColor pixel = decoded.pixelColor(20, 30);
        QVERIFY(pixel.red() > 240);
        QVERIFY(pixel.green() > 240);
        QVERIFY(pixel.blue() > 240);
    }
};

QTEST_MAIN(BookPagesTest)
#include "book_pages_test.moc"
