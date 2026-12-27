#include <QtTest>

#include "application/ApplicationServices.h"
#include "infrastructure/ApplicationServices.h"
#include "infrastructure/remote/RemoteServiceRegistry.h"

#include <type_traits>
#include <utility>

using Library::Application::ServiceRegistry;
using Library::Infrastructure::ApplicationServices;
using Library::Infrastructure::RemoteServiceRegistry;

// 契约抽象化的静态约束：注册表只暴露接口，具体服务类实现对应接口。
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().authService),
                             Library::Application::IAuthFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().bookService),
                             Library::Application::IBookFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().loanService),
                             Library::Application::ILoanFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().userService),
                             Library::Application::IUserFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().statisticsService),
                             Library::Application::IStatisticsFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().settingsService),
                             Library::Application::ISettingsFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().noticeService),
                             Library::Application::INoticeFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().auditService),
                             Library::Application::IAuditFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().dashboardService),
                             Library::Application::IDashboardFacade &>);
static_assert(std::is_same_v<decltype(std::declval<ServiceRegistry>().notificationService),
                             Library::Application::INotificationFacade &>);

static_assert(std::is_base_of_v<Library::Application::IAuthFacade,
                                Library::Application::AuthApplicationService>);
static_assert(std::is_base_of_v<Library::Application::IBookFacade,
                                Library::Application::BookApplicationService>);
static_assert(std::is_base_of_v<Library::Application::ILoanFacade,
                                Library::Application::LoanApplicationService>);
static_assert(std::is_base_of_v<Library::Application::IUserFacade,
                                Library::Application::UserApplicationService>);
static_assert(std::is_base_of_v<Library::Application::IStatisticsFacade,
                                Library::Application::StatisticsApplicationService>);
static_assert(std::is_base_of_v<Library::Application::ISettingsFacade,
                                Library::Application::SettingsApplicationService>);
static_assert(std::is_base_of_v<Library::Application::INoticeFacade,
                                Library::Application::NoticeApplicationService>);
static_assert(std::is_base_of_v<Library::Application::IAuditFacade,
                                Library::Application::AuditApplicationService>);
static_assert(std::is_base_of_v<Library::Application::IDashboardFacade,
                                Library::Application::DashboardApplicationService>);
static_assert(std::is_base_of_v<Library::Application::INotificationFacade,
                                Library::Application::NotificationApplicationService>);

class PresentationContractsTest : public QObject
{
    Q_OBJECT

private slots:
    void localRegistryBindsConcreteServices()
    {
        ApplicationServices container;
        const ServiceRegistry registry = container.registry();
        // 多重继承下接口子对象与具体对象地址可能不同，统一转成接口指针再比较。
        QCOMPARE(&registry.authService,
                 static_cast<Library::Application::IAuthFacade *>(&container.authService));
        QCOMPARE(&registry.bookService,
                 static_cast<Library::Application::IBookFacade *>(&container.bookService));
        QCOMPARE(&registry.loanService,
                 static_cast<Library::Application::ILoanFacade *>(&container.loanService));
        QCOMPARE(&registry.notificationService,
                 static_cast<Library::Application::INotificationFacade *>(
                     &container.notificationService));
    }

    void remoteRegistryProvidesTheSameContract()
    {
        RemoteServiceRegistry remote(QStringLiteral("http://127.0.0.1:8080"));
        const ServiceRegistry registry = remote.registry();
        QCOMPARE(remote.baseUrl(), QStringLiteral("http://127.0.0.1:8080"));
        QCOMPARE(&registry.authService,
                 static_cast<Library::Application::IAuthFacade *>(&remote));
        QCOMPARE(&registry.dashboardService,
                 static_cast<Library::Application::IDashboardFacade *>(&remote));
    }

    void remoteCallsFailExplicitly()
    {
        RemoteServiceRegistry remote;
        const ServiceRegistry registry = remote.registry();
        Library::Session actor;

        const auto login = registry.authService.authenticate(QStringLiteral("u"),
                                                             QStringLiteral("p"), actor);
        QVERIFY(!login.ok);
        QCOMPARE(login.code, Library::ErrorCode::Unavailable);
        QVERIFY(!actor.authenticated);

        const auto books = registry.bookService.searchAllBooks();
        QVERIFY(!books.ok);
        QCOMPARE(books.code, Library::ErrorCode::Unavailable);
        QVERIFY(books.items.isEmpty());

        const auto loans = registry.loanService.currentLoans(actor);
        QVERIFY(!loans.ok);
        QCOMPARE(loans.code, Library::ErrorCode::Unavailable);

        const auto workers = registry.userService.allWorkers();
        QVERIFY(!workers.ok);
        QCOMPARE(workers.code, Library::ErrorCode::Unavailable);

        Library::DashboardSnapshot dashboard;
        const auto dashboardResult = registry.dashboardService.load(actor, dashboard);
        QVERIFY(!dashboardResult.ok);
        QCOMPARE(dashboardResult.code, Library::ErrorCode::Unavailable);

        Library::NotificationSnapshot notifications;
        const auto notificationResult =
            registry.notificationService.load(actor, notifications);
        QVERIFY(!notificationResult.ok);
        QCOMPARE(notificationResult.code, Library::ErrorCode::Unavailable);

        QVERIFY(!registry.bookService.addBook(actor, Book{}).ok);
        QVERIFY(!registry.auditService.record(actor, QStringLiteral("action")).ok);
        QVERIFY(!registry.settingsService.reload().ok);
        QVERIFY(!registry.noticeService.all().ok);
        QVERIFY(!registry.statisticsService.summary(actor).ok);
        QVERIFY(!registry.authService.canManageBooks(actor));
        QVERIFY(!registry.userService.canManageWorkers(actor));
        QCOMPARE(registry.bookService.bookCount(QStringLiteral("文学")), 0);
        QVERIFY(!registry.bookService.findBook(1).has_value());
        QVERIFY(registry.bookService.categoryOptions().isEmpty());
    }
};

QTEST_APPLESS_MAIN(PresentationContractsTest)
#include "presentation_contracts_test.moc"
