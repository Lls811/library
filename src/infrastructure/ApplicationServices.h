#ifndef LIBRARY_INFRASTRUCTURE_APPLICATIONSERVICES_H
#define LIBRARY_INFRASTRUCTURE_APPLICATIONSERVICES_H

#include "application/ApplicationServices.h"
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
#include "common/OperationResult.h"
#include "infrastructure/mysql/MySqlConnection.h"
#include "infrastructure/repositories/MySqlAuthenticationRepository.h"
#include "infrastructure/repositories/MySqlBookRepository.h"
#include "infrastructure/repositories/MySqlLoanRepository.h"
#include "infrastructure/repositories/MySqlSystemRepository.h"
#include "infrastructure/repositories/MySqlUserRepository.h"

namespace Library::Infrastructure {

// Composition root for the desktop client: infrastructure -> repositories -> application services.
class ApplicationServices
{
public:
    ApplicationServices();

    OperationResult initialize();
    Application::ServiceRegistry registry();

    MySqlConnection connection;
    MySqlBookRepository bookRepository;
    MySqlKindRepository kindRepository;
    MySqlLoanRepository loanRepository;
    MySqlReservationRepository reservationRepository;
    MySqlUserRepository userRepository;
    MySqlSettingsRepository settingsRepository;
    MySqlNoticeRepository noticeRepository;
    MySqlAuditRepository auditRepository;
    MySqlStatisticsRepository statisticsRepository;
    MySqlAuthenticationRepository authenticationRepository;

    Application::AuthApplicationService authService;
    Application::BookApplicationService bookService;
    Application::UserApplicationService userService;
    Application::SettingsApplicationService settingsService;
    Application::LoanApplicationService loanService;
    Application::StatisticsApplicationService statisticsService;
    Application::NoticeApplicationService noticeService;
    Application::AuditApplicationService auditService;
    Application::DashboardApplicationService dashboardService;
    Application::NotificationApplicationService notificationService;
};

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_APPLICATIONSERVICES_H
