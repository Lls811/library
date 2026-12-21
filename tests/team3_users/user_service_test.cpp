#include <QtTest>

#include "application/AuthApplicationService.h"
#include "application/BookApplicationService.h"
#include "application/LoanApplicationService.h"
#include "application/UserApplicationService.h"
#include "domain/AccountSecurity.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Application;

namespace {

Session librarianSession()
{
    Session session;
    session.authenticated = true;
    session.userId = 10001;
    session.username = QStringLiteral("librarian");
    session.displayName = QStringLiteral("馆员");
    session.role = WorkerRole::Librarian;
    return session;
}

Session superAdminSession()
{
    Session session;
    session.authenticated = true;
    session.userId = 10000;
    session.username = QStringLiteral("admin");
    session.displayName = QStringLiteral("系统管理员");
    session.role = WorkerRole::Administrator;
    session.isSuperAdmin = true;
    return session;
}

Session regularAdminSession()
{
    Session session;
    session.authenticated = true;
    session.userId = 10002;
    session.username = QStringLiteral("admin2");
    session.displayName = QStringLiteral("普通管理员");
    session.role = WorkerRole::Administrator;
    session.isSuperAdmin = false;
    return session;
}

Worker makeWorker(int id, const QString &username, WorkerRole role, bool superAdmin = false)
{
    Worker worker;
    worker.id = id;
    worker.employeeNo = QStringLiteral("E-%1").arg(id);
    worker.name = username;
    worker.username = username;
    worker.role = role;
    worker.isSuperAdmin = superAdmin;
    return worker;
}

} // namespace

class UserServiceTest : public QObject
{
    Q_OBJECT
private slots:
    void hashingVectorRemainsStable()
    {
        QCOMPARE(Domain::AccountSecurity::hashPassword(
                     "password", QByteArray::fromHex("000102030405060708090a0b0c0d0e0f")).toHex(),
                 QByteArray("0a300026cc0ba55a240b894dd629b07d0fc4e091922bc91b7d711b092183a4f0"));
    }

    void readersUseRepositoryAndRejectDuplicates()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        UserApplicationService service(store, store, auth);
        const Session librarian = librarianSession();
        Reader reader; reader.name = "Alice"; reader.username = "alice";
        QVERIFY(service.createReader(librarian, reader, "reader-pass").ok);
        QCOMPARE(store.readers.size(), 1);
        QVERIFY(!store.readers.first().passwordHash.isEmpty());
        const int id = store.readers.first().id;
        Reader duplicate; duplicate.name = "Bob"; duplicate.username = "ALICE";
        auto result = service.createReader(librarian, duplicate, "other-pass");
        QVERIFY(!result.ok);
        QCOMPARE(result.code, ErrorCode::Conflict);
        QVERIFY(service.allReaders("alice").size() == 1);
        QVERIFY(service.setReaderBlacklisted(librarian, id, true).ok);
        QVERIFY(store.readers.first().blacklisted);
        QVERIFY(service.changeReaderPassword(librarian, id, "new-pass").ok);
        QVERIFY(Domain::AccountSecurity::verifyPassword(
            "new-pass", store.readers.first().passwordSalt, store.readers.first().passwordHash));

        Reader adminAttempt;
        adminAttempt.name = "Admin Attempt";
        adminAttempt.username = "admin-attempt";
        QCOMPARE(service.createReader(superAdminSession(), adminAttempt, "reader-pass").code,
                 ErrorCode::Forbidden);
    }

    void workersKeepRoleAndCredentials()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        UserApplicationService service(store, store, auth);
        const Session superAdmin = superAdminSession();
        Worker worker = makeWorker(10001, "librarian", WorkerRole::Librarian);
        worker.employeeNo = QStringLiteral("L-001");
        auto result = service.createWorker(superAdmin, worker, "staff-pass");
        QVERIFY2(result.ok, qPrintable(result.message));
        WorkerQuery query;
        query.keyword = "L-001";
        QCOMPARE(service.searchWorkers(query, PageRequest{1, 20}).size(), 1);
        auto updated = *service.findWorker(10001);
        updated.role = WorkerRole::Administrator;
        QVERIFY(service.saveWorker(superAdmin, updated).ok);
        QCOMPARE(store.workers.first().role, WorkerRole::Administrator);
        QVERIFY(!store.workers.first().isSuperAdmin);
        QVERIFY(service.changeWorkerPassword(superAdmin, 10001, "new-pass").ok);
        QVERIFY(Domain::AccountSecurity::verifyPassword(
            "new-pass", store.workers.first().passwordSalt, store.workers.first().passwordHash));
        QVERIFY(service.setWorkerEnabled(superAdmin, 10001, false).ok);
        QVERIFY(!store.workers.first().enabled);
        QVERIFY(service.recordWorkerLogin(10001, QDate(2026, 12, 7)).ok);
        QCOMPARE(store.workers.first().lastLoginDate, QDate(2026, 12, 7));
    }

    void regularAdministratorsCannotManageAdministratorsOrBooks()
    {
        InMemoryStore store;
        store.workers.append(makeWorker(10000, "admin", WorkerRole::Administrator, true));
        store.workers.append(makeWorker(10001, "librarian", WorkerRole::Librarian));
        AuthApplicationService auth(store);
        UserApplicationService users(store, store, auth);
        BookApplicationService books(store, store, auth);
        LoanApplicationService loans(store, store, store, store, auth);
        const Session superAdmin = superAdminSession();
        const Session regularAdmin = regularAdminSession();
        const Session librarian = librarianSession();

        // 普通管理员只能管理馆员，不能新增/修改管理员，也不能管理图书与借阅。
        Worker newAdmin = makeWorker(10002, "admin2", WorkerRole::Administrator);
        QCOMPARE(users.createWorker(regularAdmin, newAdmin, "secret").code, ErrorCode::Forbidden);
        auto librarianRow = *users.findWorker(10001);
        librarianRow.name = QStringLiteral("馆员新名称");
        QVERIFY(users.saveWorker(regularAdmin, librarianRow).ok);
        QCOMPARE(store.workers.at(1).name, QStringLiteral("馆员新名称"));
        auto adminRow = *users.findWorker(10000);
        adminRow.name = QStringLiteral("普通管理员不可修改");
        QCOMPARE(users.saveWorker(regularAdmin, adminRow).code, ErrorCode::Forbidden);
        QCOMPARE(users.setWorkerEnabled(regularAdmin, 10000, false).code, ErrorCode::Forbidden);
        QCOMPARE(users.changeWorkerPassword(regularAdmin, 10000, "hacked").code, ErrorCode::Forbidden);

        store.books.append({10, QStringLiteral("三体"), QStringLiteral("刘慈欣"),
                            QStringLiteral("科幻"), 2, 2});
        Book book = makeBookForTest();
        QCOMPARE(books.addBook(regularAdmin, book).code, ErrorCode::Forbidden);
        QCOMPARE(books.removeBook(regularAdmin, 10).code, ErrorCode::Forbidden);
        QCOMPARE(loans.borrowBook(regularAdmin, 1, 10).code, ErrorCode::Forbidden);
        QCOMPARE(loans.searchLoans(regularAdmin, {}).code, ErrorCode::Forbidden);

        // 超级管理员可以管理管理员，但普通管理员角色不会自动获得超级管理员标记。
        QVERIFY(users.createWorker(superAdmin, newAdmin, "secret").ok);
        QVERIFY(!users.findWorker(10002)->isSuperAdmin);
        auto createdAdmin = *users.findWorker(10002);
        createdAdmin.name = QStringLiteral("管理员二号");
        createdAdmin.phone = QStringLiteral("13900000000");
        QVERIFY(users.saveWorker(superAdmin, createdAdmin).ok);
        QCOMPARE(users.findWorker(10002)->name, QStringLiteral("管理员二号"));
        QCOMPARE(users.findWorker(10002)->phone, QStringLiteral("13900000000"));
        QCOMPARE(store.workers.last().name, QStringLiteral("管理员二号"));

        // 初始超级管理员不能降级或停用，普通管理员不可修改超级管理员。
        auto superRow = *users.findWorker(10000);
        auto demoted = superRow;
        demoted.role = WorkerRole::Librarian;
        QCOMPARE(users.saveWorker(superAdmin, demoted).code, ErrorCode::Validation);
        QCOMPARE(users.setWorkerEnabled(superAdmin, 10000, false).code, ErrorCode::Validation);
        QCOMPARE(users.saveWorker(regularAdmin, superRow).code, ErrorCode::Forbidden);

        // 馆员可查看图书/读者，但不能管理馆员账号。
        QVERIFY(books.searchBooks({}, PageRequest{}).ok);
        QCOMPARE(users.createWorker(librarian, makeWorker(10003, "x", WorkerRole::Librarian),
                                    "secret").code, ErrorCode::Forbidden);
    }

private:
    static Book makeBookForTest()
    {
        Book book;
        book.id = 11;
        book.title = QStringLiteral("测试图书");
        book.author = QStringLiteral("作者");
        book.category = QStringLiteral("CS");
        book.total = 1;
        return book;
    }
};

QTEST_GUILESS_MAIN(UserServiceTest)
#include "user_service_test.moc"
