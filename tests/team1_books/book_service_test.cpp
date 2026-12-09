#include "include/team1_books/bookservice.h"

#include <QtTest>

using namespace Library;
using namespace Library::Team1;

namespace {

Kind makeKind(int id, const QString &code, const QString &name,
              const QString &description = {}, bool enabled = true)
{
    Kind kind;
    kind.id = id;
    kind.code = code;
    kind.name = name;
    kind.description = description;
    kind.enabled = enabled;
    return kind;
}

Book makeBook(int id, const QString &title, const QString &author,
              const QString &category, int total, int available)
{
    Book book;
    book.id = id;
    book.title = title;
    book.author = author;
    book.category = category;
    book.total = total;
    book.available = available;
    return book;
}

} // namespace

class BookServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void addsBookWithGeneratedIdAndRejectsInvalidInput();
    void updatesBookWithoutLosingBorrowedCopies();
    void searchesByKeywordKindAndAvailability();
    void archivesRestoresAndDeletesBooksSafely();
    void managesKindsUniquelyAndCascadesRename();
    void summarizesStockOfActiveBooksOnly();
};

void BookServiceTest::addsBookWithGeneratedIdAndRejectsInvalidInput()
{
    QList<Book> books;
    QList<Kind> kinds{makeKind(1, "CS", "计算机"), makeKind(2, "LIT", "文学")};
    BookService service(books, kinds);

    Book book;
    book.title = "  C++ Primer  ";
    book.author = " Stanley Lippman ";
    book.category = "计算机";
    book.total = 3;

    const auto added = service.addBook(book);
    QVERIFY2(added.ok, qPrintable(added.message));
    QCOMPARE(int(books.size()), 1);

    // 编号为空时服务自动分配，首册为 1001；字符串两端空白会被去掉。
    QCOMPARE(books.first().id, 1001);
    QCOMPARE(books.first().title, QStringLiteral("C++ Primer"));
    QCOMPARE(books.first().author, QStringLiteral("Stanley Lippman"));
    QCOMPARE(books.first().total, 3);
    QCOMPARE(books.first().available, 3);
    QVERIFY(!books.first().archived);
    QCOMPARE(service.nextBookId(), 1002);

    // 书名为空、分类不存在、总量为 0 都必须被拒绝。
    QVERIFY(!service.addBook(Book()).ok);

    Book badKind = book;
    badKind.id = 0;
    badKind.title = "未知分类的书";
    badKind.category = "不存在的分类";
    const auto badKindResult = service.addBook(badKind);
    QVERIFY(!badKindResult.ok);
    QVERIFY(badKindResult.message.contains(QStringLiteral("分类")));

    Book zeroTotal = book;
    zeroTotal.id = 0;
    zeroTotal.title = "零册图书";
    zeroTotal.total = 0;
    QVERIFY(!service.addBook(zeroTotal).ok);

    // 显式指定已存在的编号时不能重复插入。
    Book duplicate = book;
    duplicate.id = 1001;
    const auto duplicateResult = service.addBook(duplicate);
    QVERIFY(!duplicateResult.ok);
    QVERIFY(duplicateResult.message.contains(QStringLiteral("1001")));

    QCOMPARE(int(books.size()), 1);
}

void BookServiceTest::updatesBookWithoutLosingBorrowedCopies()
{
    QList<Book> books;
    QList<Kind> kinds{makeKind(1, "CS", "计算机")};
    BookService service(books, kinds);

    Book book;
    book.title = "Effective C++";
    book.author = "Scott Meyers";
    book.category = "计算机";
    book.total = 5;
    QVERIFY(service.addBook(book).ok);

    books.first().available = 2; //模拟已经借出 3 册

    Book edited = books.first();
    edited.title = "Effective C++ (3rd)";
    edited.total = 2;
    const auto rejected = service.updateBook(edited);
    QVERIFY(!rejected.ok);
    QVERIFY(rejected.message.contains(QStringLiteral("3")));

    edited.total = 6;
    const auto accepted = service.updateBook(edited);
    QVERIFY2(accepted.ok, qPrintable(accepted.message));
    QCOMPARE(books.first().title, QStringLiteral("Effective C++ (3rd)"));
    QCOMPARE(books.first().total, 6);
    QCOMPARE(books.first().available, 3); //6 册 - 已借出 3 册

    edited.id = 9999;
    QVERIFY(!service.updateBook(edited).ok);
}

void BookServiceTest::searchesByKeywordKindAndAvailability()
{
    QList<Book> books{makeBook(1001, "软件工程导论", "张海藩", "计算机", 10, 0),
                      makeBook(1002, "C++ Primer", "Stanley Lippman", "计算机", 6, 6),
                      makeBook(1003, "百年孤独", "加西亚·马尔克斯", "文学", 5, 5)};
    QList<Kind> kinds{makeKind(1, "CS", "计算机"), makeKind(2, "LIT", "文学")};
    BookService service(books, kinds);

    // 书名、分类、作者、编号都可以模糊搜索，忽略大小写和两端空白。
    QCOMPARE(int(service.searchBooks(QStringLiteral("primer")).size()), 1);
    QCOMPARE(int(service.searchBooks(QStringLiteral("PRIMER")).size()), 1);
    QCOMPARE(int(service.searchBooks(QStringLiteral("计算机")).size()), 2);
    QCOMPARE(int(service.searchBooks(QStringLiteral("  张海藩 ")).size()), 1);
    QCOMPARE(int(service.searchBooks(QStringLiteral("1003")).size()), 1);
    QCOMPARE(int(service.searchBooks(QStringLiteral("没有这本书")).size()), 0);

    BookQuery byKind;
    byKind.kindName = QStringLiteral("文学");
    QCOMPARE(int(service.searchBooks(byKind).size()), 1);
    QCOMPARE(service.searchBooks(byKind).first().title, QStringLiteral("百年孤独"));

    BookQuery availableOnly;
    availableOnly.kindName = QStringLiteral("计算机");
    availableOnly.onlyAvailable = true;
    QCOMPARE(int(service.searchBooks(availableOnly).size()), 1);
    QCOMPARE(service.searchBooks(availableOnly).first().title, QStringLiteral("C++ Primer"));

    BookQuery keywordAndKind;
    keywordAndKind.keyword = QStringLiteral("C++");
    keywordAndKind.kindName = QStringLiteral("文学");
    QCOMPARE(int(service.searchBooks(keywordAndKind).size()), 0);

    QCOMPARE(int(service.categoryOptions().size()), 2);
}

void BookServiceTest::archivesRestoresAndDeletesBooksSafely()
{
    QList<Book> books;
    QList<Kind> kinds{makeKind(1, "CS", "计算机")};
    BookService service(books, kinds);

    Book book;
    book.title = "代码大全";
    book.author = "Steve McConnell";
    book.category = "计算机";
    book.total = 2;
    QVERIFY(service.addBook(book).ok);
    const int id = books.first().id;

    // 下架后普通查询看不到，但“显示已下架”可以查到。
    QVERIFY(service.archiveBook(id).ok);
    QVERIFY(books.first().archived);
    QCOMPARE(int(service.searchBooks(QString()).size()), 0);

    BookQuery includeArchived;
    includeArchived.includeArchived = true;
    QCOMPARE(int(service.searchBooks(includeArchived).size()), 1);

    // 还有副本在借时既不能再次下架覆盖状态，也不能删除。
    QVERIFY(service.restoreBook(id).ok);
    QVERIFY(!books.first().archived);

    books.first().available = 1; //1 册在借
    QVERIFY(!service.archiveBook(id).ok);
    const auto rejected = service.removeBook(id);
    QVERIFY(!rejected.ok);
    QVERIFY(rejected.message.contains(QStringLiteral("在借")));
    QCOMPARE(int(books.size()), 1);

    books.first().available = 2;
    QVERIFY(service.removeBook(id).ok);
    QCOMPARE(int(books.size()), 0);
    QVERIFY(!service.removeBook(id).ok);
}

void BookServiceTest::managesKindsUniquelyAndCascadesRename()
{
    QList<Book> books{makeBook(1001, "C++ Primer", "Lippman", "计算机", 3, 3)};
    QList<Kind> kinds{makeKind(1, "CS", "计算机", "计算机类图书"), makeKind(2, "LIT", "文学")};
    KindService service(kinds, books);

    // 编码和名称都不区分大小写唯一。
    Kind duplicateCode;
    duplicateCode.code = "cs";
    duplicateCode.name = "计算科学";
    QVERIFY(!service.saveKind(duplicateCode).ok);

    Kind duplicateName;
    duplicateName.code = "CSX";
    duplicateName.name = "计算机";
    QVERIFY(!service.saveKind(duplicateName).ok);

    Kind newKind;
    newKind.code = "HIS";
    newKind.name = "历史";
    newKind.description = "历史类图书";
    const auto created = service.saveKind(newKind);
    QVERIFY2(created.ok, qPrintable(created.message));
    QCOMPARE(int(kinds.size()), 3);
    QCOMPARE(kinds.last().id, 3);
    QCOMPARE(service.bookCount(QStringLiteral("计算机")), 1);

    // 改名后图书的 category 同步更新，不会出现“找不到分类”。
    Kind renamed = *service.findKind(1);
    renamed.name = "计算机科学";
    QVERIFY(service.saveKind(renamed).ok);
    QCOMPARE(books.first().category, QStringLiteral("计算机科学"));
    QCOMPARE(service.bookCount(QStringLiteral("计算机科学")), 1);

    // 停用分类：仍能在列表中看到（enabledOnly=false），但 listKinds(true) 不再返回。
    QVERIFY(service.disableKind(1).ok);
    QCOMPARE(int(service.listKinds(true).size()), 2);
    QVERIFY(!service.disableKind(9999).ok);
    QVERIFY(!service.enableKind(9999).ok);

    // 停用分类不能用于新增图书。
    BookService bookService(books, kinds);
    Book book;
    book.title = "新书";
    book.category = "计算机科学";
    book.total = 1;
    QVERIFY(!bookService.addBook(book).ok);

    // 分类下还有图书时不能删除；空分类可以删除。
    const auto blocked = service.removeKind(1);
    QVERIFY(!blocked.ok);
    QVERIFY(service.removeKind(2).ok);
    QCOMPARE(int(kinds.size()), 2);
}

void BookServiceTest::summarizesStockOfActiveBooksOnly()
{
    QList<Book> books{makeBook(1001, "图书 A", "作者 A", "计算机", 3, 1),
                      makeBook(1002, "图书 B", "作者 B", "文学", 2, 2),
                      makeBook(1003, "图书 C", "作者 C", "艺术", 4, 4)};
    books[2].archived = true;
    QList<Kind> kinds{makeKind(1, "CS", "计算机"), makeKind(2, "LIT", "文学")};
    BookService service(books, kinds);

    const auto summary = service.summary();
    QCOMPARE(summary.titles, 2);
    QCOMPARE(summary.totalCopies, 5);
    QCOMPARE(summary.availableCopies, 3);
    QCOMPARE(summary.archivedTitles, 1);
    QCOMPARE(summary.borrowedCopies(), 2);
}

QTEST_GUILESS_MAIN(BookServiceTest)
#include "book_service_test.moc"
