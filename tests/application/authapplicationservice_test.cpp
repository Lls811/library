#include <QtTest>

#include "application/AuthApplicationService.h"
#include "domain/AccountSecurity.h"

using namespace Library;
using namespace Library::Application;

class FakeAuthenticationRepository final : public IAuthenticationRepository
{
public:
    AuthenticationAccount account;
    OperationResult lookupResult = OperationResult::success();
    OperationResult loginResult = OperationResult::success();
    int readerLoginCount = 0;
    int workerLoginCount = 0;

    OperationResult findAccount(const QString &, AuthenticationAccount &found) const override
    {
        if (lookupResult.ok) {
            found = account;
        }
        return lookupResult;
    }

    OperationResult recordLogin(int, bool workerAccount, const QDateTime &) override
    {
        if (workerAccount) ++workerLoginCount; else ++readerLoginCount;
        return loginResult;
    }
};

class AuthApplicationServiceTest : public QObject
{
    Q_OBJECT

private slots:
    void readerLoginBuildsSessionAndRecordsLogin()
    {
        FakeAuthenticationRepository repository;
        auto &reader = repository.account.reader;
        reader.id = 42;
        reader.username = QStringLiteral("reader");
        reader.name = QStringLiteral("Reader Name");
        reader.passwordSalt = Domain::AccountSecurity::createSalt();
        reader.passwordHash =
            Domain::AccountSecurity::hashPassword(QStringLiteral("secret"), reader.passwordSalt);

        AuthApplicationService service(repository);
        Session session;
        const auto result = service.authenticate(QStringLiteral(" reader "),
                                                 QStringLiteral("secret"), session);

        QVERIFY(result.ok);
        QVERIFY(session.authenticated);
        QCOMPARE(session.userId, 42);
        QCOMPARE(session.role, WorkerRole::Reader);
        QCOMPARE(repository.readerLoginCount, 1);
        QVERIFY(!service.canManageBooks(session));
    }

    void failedLoginNeverLeavesAuthenticatedSession()
    {
        FakeAuthenticationRepository repository;
        repository.account.reader.username = QStringLiteral("reader");
        repository.account.reader.passwordSalt =
            Domain::AccountSecurity::createSalt();
        repository.account.reader.passwordHash =
            Domain::AccountSecurity::hashPassword(QStringLiteral("secret"),
                                                  repository.account.reader.passwordSalt);

        AuthApplicationService service(repository);
        Session session;
        session.authenticated = true;
        const auto result = service.authenticate(QStringLiteral("reader"),
                                                 QStringLiteral("wrong"), session);

        QVERIFY(!result.ok);
        QCOMPARE(result.code, ErrorCode::Unauthenticated);
        QVERIFY(!session.authenticated);
        QCOMPARE(repository.readerLoginCount, 0);
    }

    void workerPermissionsComeFromApplicationService()
    {
        FakeAuthenticationRepository repository;
        repository.account.workerAccount = true;
        auto &worker = repository.account.worker;
        worker.id = 17;
        worker.username = QStringLiteral("admin");
        worker.role = WorkerRole::Administrator;
        worker.passwordSalt = Domain::AccountSecurity::createSalt();
        worker.passwordHash =
            Domain::AccountSecurity::hashPassword(QStringLiteral("secret"), worker.passwordSalt);

        AuthApplicationService service(repository);
        Session session;
        const auto result =
            service.authenticate(QStringLiteral("admin"), QStringLiteral("secret"), session);

        QVERIFY(result.ok);
        QCOMPARE(repository.workerLoginCount, 1);
        QVERIFY(service.canManageBooks(session));
        QVERIFY(service.canManageReaders(session));
        QVERIFY(service.canManageWorkers(session));
        QVERIFY(service.canViewStatistics(session));
    }

    void disabledReaderIsForbidden()
    {
        FakeAuthenticationRepository repository;
        repository.account.reader.username = QStringLiteral("reader");
        repository.account.reader.enabled = false;

        AuthApplicationService service(repository);
        Session session;
        const auto result =
            service.authenticate(QStringLiteral("reader"), QStringLiteral("secret"), session);

        QVERIFY(!result.ok);
        QCOMPARE(result.code, ErrorCode::Forbidden);
        QCOMPARE(repository.readerLoginCount, 0);
    }
};

QTEST_APPLESS_MAIN(AuthApplicationServiceTest)
#include "authapplicationservice_test.moc"
