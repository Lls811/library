#ifndef LIBRARY_APPLICATION_DASHBOARDAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_DASHBOARDAPPLICATIONSERVICE_H

#include "application/dto/DashboardSnapshot.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Session.h"

namespace Library::Application {

class DashboardApplicationService
{
public:
    explicit DashboardApplicationService(IStatisticsRepository &repository);

    OperationResult load(const Session &actor, DashboardSnapshot &snapshot) const;

private:
    IStatisticsRepository &repository;
};

} // namespace Library::Application

#endif // LIBRARY_APPLICATION_DASHBOARDAPPLICATIONSERVICE_H
