#ifndef LIBRARY_APPLICATION_SERVICES_H
#define LIBRARY_APPLICATION_SERVICES_H

#include "application/contracts/PresentationContracts.h"

#include <functional>
#include <QObject>

namespace Library::Application {

class IRemoteSession {
public:
    virtual ~IRemoteSession() = default;
    using LoginCallback = std::function<void(OperationResult, Session)>;
    virtual void loginAsync(const QString &username, const QString &password,
                            QObject *context, LoginCallback callback) = 0;
    virtual void logout() = 0;
    virtual OperationResult changeOwnPassword(const QString &current, const QString &password) = 0;
    virtual void catalogAsync(QObject *context, std::function<void(QueryResult<Book>)> callback) = 0;
    virtual void coverAsync(int id, QObject *context, std::function<void(QByteArray)> callback) = 0;
};

// 表现层可依赖的服务契约集合。由组合根装配后注入，主窗口不再持有具体服务类型或仓储。
// 本地装配与网络装配提供同一组接口，因此页面与 MainWindow 无需感知调用发生在进程内还是远端。
struct ServiceRegistry {
    IAuthFacade &authService;
    IBookFacade &bookService;
    ILoanFacade &loanService;
    IUserFacade &userService;
    IStatisticsFacade &statisticsService;
    ISettingsFacade &settingsService;
    INoticeFacade &noticeService;
    IAuditFacade &auditService;
    IDashboardFacade &dashboardService;
    INotificationFacade &notificationService;
    IRemoteSession *remote = nullptr;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_SERVICES_H
