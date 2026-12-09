#include "include/team3_users/accountsecurity.h"
#include "include/team3_users/userservice.h"
#include "include/team3_users/workerservice.h"

#include <QtTest>

class UserServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void createsReaderWithHashedPasswordAndRejectsDuplicateUsername();
    void databaseBootstrapAccountHashesMatchApplicationVerifier();
    void searchesAndUpdatesReaderAccountState();
    void managesWorkerRolePasswordAndLastLogin();
    void sessionRolesExposeExpectedPermissions();
};

void UserServiceTest::createsReaderWithHashedPasswordAndRejectsDuplicateUsername()
{
    QCOMPARE(Library::Team3::AccountSecurity::hashPassword(
                 "password", QByteArray::fromHex("000102030405060708090a0b0c0d0e0f")).toHex(),
             QByteArray("0a300026cc0ba55a240b894dd629b07d0fc4e091922bc91b7d711b092183a4f0"));

    QList<Reader> readers;
    QList<Library::Worker> workers;
    Library::Team3::UserService service(readers, workers);

    Reader reader;
    reader.id = 1;
    reader.name = "Alice";
    reader.username = "alice";
    const auto created = service.createReader(reader, "reader-pass");

    QVERIFY(created.ok);
    QCOMPARE(readers.size(), 1);
    QVERIFY(readers.first().passwordHash != QByteArray("reader-pass"));
    const bool passwordVerified = Library::Team3::AccountSecurity::verifyPassword(
        "reader-pass", readers.first().passwordSalt, readers.first().passwordHash);
    QVERIFY(passwordVerified);
    QVERIFY(!Library::Team3::AccountSecurity::verifyPassword(
        "incorrect", readers.first().passwordSalt, readers.first().passwordHash));

    Reader duplicate;
    duplicate.id = 2;
    duplicate.name = "Other";
    duplicate.username = "ALICE";
    QVERIFY(!service.createReader(duplicate, "reader-pass").ok);
    QCOMPARE(readers.size(), 1);
}

void UserServiceTest::databaseBootstrapAccountHashesMatchApplicationVerifier()
{
    const auto adminSalt = QByteArray::fromHex("00112233445566778899aabbccddeeff");
    const auto adminHash = QByteArray::fromHex(
        "bf26bc824cdbc3f49c06a28a400a3425f249c4caa77804920b5fe349a7fa55fc");
    QVERIFY(Library::Team3::AccountSecurity::verifyPassword("admin", adminSalt, adminHash));

    const auto readerSalt = QByteArray::fromHex("ffeeddccbbaa99887766554433221100");
    const auto readerHash = QByteArray::fromHex(
        "7082112d007a8a9cdf026b2e7e0235b28d7e3004056ce07570cfbc935991ac44");
    QVERIFY(Library::Team3::AccountSecurity::verifyPassword("123456", readerSalt, readerHash));
}

void UserServiceTest::searchesAndUpdatesReaderAccountState()
{
    QList<Reader> readers;
    QList<Library::Worker> workers;
    Library::Team3::UserService service(readers, workers);

    Reader reader;
    reader.id = 7;
    reader.name = "Chen Rui";
    reader.type = "student";
    reader.phone = "12345";
    reader.username = "chen";
    QVERIFY(service.createReader(reader, "reader-pass").ok);
    QCOMPARE(service.searchReaders("CHEN").size(), 1);

    QVERIFY(service.setReaderBlacklisted(7, true).ok);
    QVERIFY(readers.first().blacklisted);
    QVERIFY(service.setReaderEnabled(7, false).ok);
    QVERIFY(!readers.first().enabled);
    QVERIFY(!service.changeReaderPassword(7, "shrt").ok);
    QVERIFY(service.changeReaderPassword(7, "new-pass").ok);
    QVERIFY(Library::Team3::AccountSecurity::verifyPassword(
        "new-pass", readers.first().passwordSalt, readers.first().passwordHash));
    const auto loginTime = QDateTime(QDate(2026, 12, 7), QTime(10, 30));
    QVERIFY(service.recordReaderLogin(7, loginTime).ok);
    QCOMPARE(readers.first().lastLogin, loginTime);
}

void UserServiceTest::managesWorkerRolePasswordAndLastLogin()
{
    QList<Reader> readers;
    QList<Library::Worker> workers;
    Library::Team3::WorkerService service(workers, readers);

    Library::Worker worker;
    worker.id = 10001;
    worker.employeeNo = "L-001";
    worker.name = "Librarian";
    worker.username = "staff";
    worker.role = Library::WorkerRole::Librarian;
    QVERIFY(service.createWorker(worker, "staff-pass").ok);
    QCOMPARE(service.searchWorkers("L-001").size(), 1);

    auto updated = workers.first();
    updated.role = Library::WorkerRole::Administrator;
    QVERIFY(service.saveWorker(updated).ok);
    QCOMPARE(workers.first().role, Library::WorkerRole::Administrator);
    QVERIFY(service.changeWorkerPassword(10001, "new-pass").ok);
    const bool passwordVerified = Library::Team3::AccountSecurity::verifyPassword(
        "new-pass", workers.first().passwordSalt, workers.first().passwordHash);
    QVERIFY(passwordVerified);
    QVERIFY(service.setWorkerEnabled(10001, false).ok);
    QVERIFY(!workers.first().enabled);
    QVERIFY(service.recordWorkerLogin(10001, QDate(2026, 12, 7)).ok);
    QCOMPARE(workers.first().lastLoginDate, QDate(2026, 12, 7));
}

void UserServiceTest::sessionRolesExposeExpectedPermissions()
{
    Library::Session reader;
    reader.role = Library::WorkerRole::Reader;
    QVERIFY(!reader.canManageBooks());
    QVERIFY(!reader.canManageReaders());
    QVERIFY(!reader.canManageWorkers());

    Library::Session librarian;
    librarian.role = Library::WorkerRole::Librarian;
    QVERIFY(librarian.canManageBooks());
    QVERIFY(librarian.canManageReaders());
    QVERIFY(!librarian.canManageWorkers());

    Library::Session administrator;
    administrator.role = Library::WorkerRole::Administrator;
    QVERIFY(administrator.canManageBooks());
    QVERIFY(administrator.canManageReaders());
    QVERIFY(administrator.canManageWorkers());
}

QTEST_GUILESS_MAIN(UserServiceTest)
#include "user_service_test.moc"
