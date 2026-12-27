#ifndef LIBRARY_APPLICATION_SETTINGSAPPLICATIONSERVICE_H
#define LIBRARY_APPLICATION_SETTINGSAPPLICATIONSERVICE_H

#include "application/Authorization.h"
#include "application/contracts/PresentationContracts.h"
#include "application/contracts/ServiceContracts.h"
#include "application/dto/SystemInformation.h"
#include "application/ports/Repositories.h"
#include "common/OperationResult.h"
#include "common/Session.h"

namespace Library::Application {

class SettingsApplicationService final : public IInformationService, public ISettingsFacade
{
public:
    SettingsApplicationService(ISettingsRepository &repository,
                               const IAuthorizationService &authorization);

    OperationResult reload();
    SystemInformation information() const override;
    OperationResult updateInformation(const Session &actor,
                                      const SystemInformation &information) override;

private:
    ISettingsRepository &repository;
    const IAuthorizationService &authorization;
    SystemInformation current;
};

} // namespace Library::Application
#endif // LIBRARY_APPLICATION_SETTINGSAPPLICATIONSERVICE_H
