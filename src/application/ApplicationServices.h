#ifndef LIBRARY_APPLICATION_SERVICES_H
#define LIBRARY_APPLICATION_SERVICES_H

#include "application/AuditApplicationService.h"
#include "application/AuthApplicationService.h"
#include "application/BookApplicationService.h"
#include "application/DashboardApplicationService.h"
#include "application/LoanApplicationService.h"
#include "application/NoticeApplicationService.h"
#include "application/NotificationApplicationService.h"
#include "application/SettingsApplicationService.h"
#include "application/StatisticsApplicationService.h"
#include "application/UserApplicationService.h"

namespace Library::Application {

// 表现层可依赖的应用服务集合。由基础设施组合根装配后注入，主窗口不再持有具体仓储或连接。
struct ServiceRegistry {
    AuthApplicationService &authService;
    BookApplicationService &bookService;
    LoanApplicationService &loanService;
    UserApplicationService &userService;
    StatisticsApplicationService &statisticsService;
    SettingsApplicationService &settingsService;
    NoticeApplicationService &noticeService;
    AuditApplicationService &auditService;
    DashboardApplicationService &dashboardService;
    NotificationApplicationService &notificationService;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_SERVICES_H
