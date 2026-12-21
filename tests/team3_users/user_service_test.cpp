#include <QtTest>

#include "application/AuthApplicationService.h"
#include "application/UserApplicationService.h"
#include "domain/AccountSecurity.h"
#include "tests/support/inmemorystore.h"

using namespace Library;
using namespace Library::Application;

namespace {

Session adminSession()
{
    Session session;
    session.authenticated = true;
    session.userId = 10000;
    session.username = QStringLiteral("admin");
    session.role = WorkerRole::Administrator;
    return session;
}

} // namespace

class UserServiceTest : public QObject
{
    Q_OBJECT
private slots:
    void hashingVectorRemainsStable()
    {
        QCOMPARE(Domain::AccountSecurity::hashPassword("password", QByteArray::fromHex("000102030405060708090a0b0c0d0e0f")).toHex(),
                 QByteArray("0a300026cc0ba55a240b894dd629b07d0fc4e091922bc91b7d711b092183a4f0"));
    }
    void readersUseRepositoryAndRejectDuplicates()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        UserApplicationService service(store, store, auth);
        const Session admin = adminSession();
        Reader reader; reader.name = "Alice"; reader.username = "alice";
        QVERIFY(service.createReader(admin, reader, "reader-pass").ok);
        QCOMPARE(store.readers.size(), 1);
        QVERIFY(!store.readers.first().passwordHash.isEmpty());
        const int id = store.readers.first().id;
        Reader duplicate; duplicate.name = "Bob"; duplicate.username = "ALICE";
        auto result = service.createReader(admin, duplicate, "other-pass");
        QVERIFY(!result.ok);
        QCOMPARE(result.code, ErrorCode::Conflict);
        QVERIFY(service.allReaders("alice").size() == 1);
        QVERIFY(service.setReaderBlacklisted(admin, id, true).ok);
        QVERIFY(store.readers.first().blacklisted);
        QVERIFY(service.changeReaderPassword(admin, id, "new-pass").ok);
        QVERIFY(Domain::AccountSecurity::verifyPassword("new-pass", store.readers.first().passwordSalt, store.readers.first().passwordHash));
    }
    void workersKeepRoleAndCredentials()
    {
        InMemoryStore store;
        AuthApplicationService auth(store);
        UserApplicationService service(store, store, auth);
        const Session admin = adminSession();
        Worker worker; worker.id = 10001; worker.employeeNo = "L-001"; worker.name = "Librarian";
        worker.username = "librarian"; worker.role = WorkerRole::Librarian;
        auto result = service.createWorker(admin, worker, "staff-pass");
        QVERIFY2(result.ok, qPrintable(result.message));
        QCOMPARE(service.searchWorkers("L-001", PageRequest{1, 20}).size(), 1);
        auto updated = *service.findWorker(10001);
        updated.role = WorkerRole::Administrator;
        QVERIFY(service.saveWorker(admin, updated).ok);
        QCOMPARE(store.workers.first().role, WorkerRole::Administrator);
        QVERIFY(service.changeWorkerPassword(admin, 10001, "new-pass").ok);
        QVERIFY(Domain::AccountSecurity::verifyPassword("new-pass", store.workers.first().passwordSalt, store.workers.first().passwordHash));
        QVERIFY(service.setWorkerEnabled(admin, 10001, false).ok);
        QVERIFY(!store.workers.first().enabled);
        QVERIFY(service.recordWorkerLogin(10001, QDate(2026,12,7)).ok);
        QCOMPARE(store.workers.first().lastLoginDate, QDate(2026,12,7));
    }
};

QTEST_GUILESS_MAIN(UserServiceTest)
#include "user_service_test.moc"
