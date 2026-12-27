#ifndef LIBRARY_APPLICATION_STATISTICSAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_STATISTICSAPPLICATIONSERVICE_H

#include "application/Authorization.h"
#include "application/contracts/PresentationContracts.h"
#include "application/contracts/ServiceContracts.h"
#include "application/dto/Statistics.h"
#include "application/ports/Repositories.h"
#include "common/QueryResult.h"
#include "common/Session.h"
#include "domain/Book.h"
#include "domain/Loan.h"
#include "domain/User.h"

#include <QDate>
#include <QList>
#include <QPair>

namespace Library::Application {

class StatisticsApplicationService final : public IStatisticsService,
                                           public IStatisticsFacade
{
public:
    StatisticsApplicationService(IStatisticsRepository &repository,
                                 const IAuthorizationService &authorization);

    QueryResult<Statistics> summary(const Session &actor) const override;
    QueryResult<QPair<QDate, int>> dailyBorrows(const Session &actor, int days) const;
    QueryResult<QPair<QString, int>> topBooks(const Session &actor, int limit) const;
    QueryResult<QPair<QString, int>> topCategories(const Session &actor, int limit) const;

private:
    OperationResult requireViewer(const Session &actor) const;
    IStatisticsRepository &repository;
    const IAuthorizationService &authorization;
};

} // namespace Library::Application
#endif // LIBRARY_APPLICATION_STATISTICSAPPLICATIONSERVICE_H
