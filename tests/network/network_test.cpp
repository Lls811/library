#include "infrastructure/remote/RemoteServiceRegistry.h"
#include "presentation/mainwindow/mainwindow.h"

#include <QJsonDocument>
#include <QLineEdit>
#include <QListWidget>
#include <QTest>

using namespace Library;
using namespace Library::Network;
using Infrastructure::RemoteServiceRegistry;

class NetworkTest : public QObject {
    Q_OBJECT
private slots:
    void endpoints()
    {
        QVERIFY(RemoteServiceRegistry::validEndpoint("https://library.example.com"));
        QVERIFY(RemoteServiceRegistry::validEndpoint("http://127.0.0.1:8080"));
        QVERIFY(RemoteServiceRegistry::validEndpoint("http://192.168.0.10:8080"));
        QVERIFY(RemoteServiceRegistry::validEndpoint("http://library.local:8080"));
        QVERIFY(!RemoteServiceRegistry::validEndpoint("http://user:password@server"));
        QVERIFY(!RemoteServiceRegistry::validEndpoint("http://server?token=x"));
        QVERIFY(!RemoteServiceRegistry::validEndpoint("http://server#fragment"));
        QVERIFY(!RemoteServiceRegistry::validEndpoint("https://user:password@server"));
        QVERIFY(!RemoteServiceRegistry::validEndpoint("file:///database.ini"));
    }

    void codec()
    {
        Worker worker;
        worker.passwordHash = "secret";
        worker.passwordSalt = "salt";
        worker.name = "馆员";
        auto json = encode(worker).toObject();
        QVERIFY(!json.contains("passwordHash"));
        QVERIFY(!json.contains("passwordSalt"));
        Worker copy;
        QVERIFY(decode(json, copy));
        QCOMPARE(copy.name, worker.name);
        json["enabled"] = "true";
        QVERIFY(!decode(json, copy));
        Book book;
        book.coverData = QByteArray("a\0b", 3);
        book.publishedAt = QDate(2024, 2, 29);
        book.tags << "文学" << "历史";
        const auto data = listReply(QueryResult<Book>::success({book}, {1, 10}, 11));
        const auto result = readList<Book>(Reply::parse(QJsonDocument(data.json()).toJson(), 200));
        QVERIFY(result.ok);
        QCOMPARE(result.totalItems, 11);
        QCOMPARE(result.items.first().coverData, book.coverData);
        QCOMPARE(result.items.first().publishedAt, book.publishedAt);
        QCOMPARE(result.items.first().tags, book.tags);
        QVERIFY(!readList<Book>(Reply::parse("{}", 200)).ok);
        auto error = Reply(OperationResult::failure("SQL details", ErrorCode::Persistence));
        QCOMPARE(error.status(), 500);
        QVERIFY(!QJsonDocument(error.json()).toJson().contains("SQL details"));
    }

    void remoteUi()
    {
        const auto url = qEnvironmentVariable("LIBRARY_DISPOSABLE_TEST_URL");
        if (url.isEmpty()) QSKIP("Explicit disposable database required");
        QVERIFY(url.startsWith("http://127.0.0.2:") || url.startsWith("http://127.0.0.1:"));
        Q_INIT_RESOURCE(style);
        RemoteServiceRegistry client(url);
        MainWindow window(client.registry(), OperationResult::success(), {}, {});
        window.show();
        auto *login = window.findChild<LoginPage *>();
        QVERIFY(login);
        const auto edits = login->findChildren<QLineEdit *>();
        QCOMPARE(edits.size(), 2);
        edits[0]->setText("reader");
        edits[1]->setText("123456");
        emit login->loginRequested();
        QTRY_VERIFY_WITH_TIMEOUT(client.loggedIn() && !login->isVisible(), 15000);
        auto *nav = window.findChild<QListWidget *>("sideNav");
        QVERIFY(nav && nav->item(7)->isHidden() && !nav->item(1)->isHidden());
        nav->setCurrentRow(2);
        auto *catalog = window.findChild<Presentation::BooksPage *>();
        QVERIFY(catalog);
        QTRY_COMPARE_WITH_TIMEOUT(catalog->findChild<QListWidget *>()->count(), 3, 10000);
        auto *loans = window.findChild<Presentation::BorrowPage *>();
        QVERIFY(loans);
        RemoteServiceRegistry observer(url);
        Session actor;
        QVERIFY(observer.authenticate("staff", "staff-pass", actor).ok);
        const auto listing = observer.searchBooks({"C++"}, {1, 5});
        QVERIFY2(listing.ok, qPrintable(listing.message));
        QCOMPARE(listing.items.size(), 1);
        QCOMPARE(observer.searchBooks({"百年"}, {1, 5}).items.size(), 1);
        const auto before = observer.findBook(1003);
        QVERIFY(before);
        auto borrowed = loans->borrow(2, 1003);
        QVERIFY2(borrowed.ok, qPrintable(borrowed.message));
        const auto after = observer.findBook(1003);
        QVERIFY(after);
        QCOMPARE(after->available, before->available - 1);
        QVERIFY(client.returnBook({}, 2, 1003).ok);
        QVERIFY(client.allWorkers().code == ErrorCode::Forbidden);
        QVERIFY(observer.searchReaders("", {1, 10}).ok);
        QVERIFY(observer.dailyBorrows(actor, 7).ok);
        QVERIFY(observer.topBooks(actor, 5).ok);
        QVERIFY(observer.queryKinds(false).ok);
        client.logout();
        QVERIFY(!client.loggedIn());
        observer.logout();
    }
};

QTEST_MAIN(NetworkTest)
#include "network_test.moc"
