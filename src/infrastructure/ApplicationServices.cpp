#include "infrastructure/ApplicationServices.h"

#include "infrastructure/mysql/MigrationManager.h"

#include <QSqlDatabase>

namespace Library::Infrastructure {

ApplicationServices::ApplicationServices()
    : bookRepository(connection),
      kindRepository(connection),
      loanRepository(connection),
      reservationRepository(connection),
      userRepository(connection),
      settingsRepository(connection),
      noticeRepository(connection),
      auditRepository(connection),
      statisticsRepository(connection),
      authenticationRepository(connection),
      authService(authenticationRepository),
      bookService(bookRepository, kindRepository, authService),
      userService(userRepository, userRepository, authService),
      settingsService(settingsRepository, authService),
      loanService(loanRepository, reservationRepository, bookRepository, userRepository,
                  authService, &settingsService),
      statisticsService(statisticsRepository, authService),
      noticeService(noticeRepository, authService),
      auditService(auditRepository, authService),
      dashboardService(statisticsRepository),
      notificationService(loanRepository, noticeRepository, bookRepository)
{
}

Application::ServiceRegistry ApplicationServices::registry()
{
    return {authService, bookService, loanService, userService, statisticsService,
            settingsService, noticeService, auditService, dashboardService,
            notificationService};
}

OperationResult ApplicationServices::initialize()
{
    if (!connection.open()) {
        return OperationResult::failure(connection.lastError(), ErrorCode::Unavailable);
    }
    QString error;
    if (!MigrationManager().migrate(*connection.database(), error)) {
        return OperationResult::failure(error, ErrorCode::Persistence);
    }
    if (const auto reloaded = settingsService.reload();
        !reloaded.ok && reloaded.code != ErrorCode::NotFound) {
        return reloaded;
    }
    return OperationResult::success();
}

} // namespace Library::Infrastructure
