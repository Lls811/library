#include "application/SettingsApplicationService.h"

#include <QTime>

namespace Library::Application {

SettingsApplicationService::SettingsApplicationService(ISettingsRepository &repository,
                                                       const IAuthorizationService &authorization)
    : repository(repository), authorization(authorization)
{
    bool found = false;
    SystemInformation stored;
    if (repository.load(stored, found).ok && found) {
        current = stored;
    }
}

OperationResult SettingsApplicationService::reload()
{
    SystemInformation stored;
    bool found = false;
    const auto loaded = repository.load(stored, found);
    if (!loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("数据库中尚未初始化系统设置。"), ErrorCode::NotFound);
    current = stored;
    return OperationResult::success();
}

SystemInformation SettingsApplicationService::information() const
{
    return current;
}

OperationResult SettingsApplicationService::updateInformation(const Session &actor,
                                                             const SystemInformation &information)
{
    if (const auto permitted = requirePermission(authorization.canManageWorkers(actor), actor,
                                                 QStringLiteral("当前账号无权修改系统设置。"));
        !permitted.ok) return permitted;
    if (information.libraryName.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("馆名不能为空。"), ErrorCode::Validation);
    }
    const auto opening = QTime::fromString(information.openingTime, QStringLiteral("HH:mm"));
    const auto closing = QTime::fromString(information.closingTime, QStringLiteral("HH:mm"));
    if (!opening.isValid() || !closing.isValid()) {
        return OperationResult::failure(QStringLiteral("开馆/闭馆时间格式应为 HH:mm"), ErrorCode::Validation);
    }
    if (opening >= closing) {
        return OperationResult::failure(QStringLiteral("开馆时间必须早于闭馆时间"), ErrorCode::Validation);
    }
    if (information.loanDays < 1 || information.loanDays > 365) {
        return OperationResult::failure(QStringLiteral("借阅期限应在 1~365 天之间"), ErrorCode::Validation);
    }
    if (information.maxRenewals < 0 || information.maxRenewals > 10) {
        return OperationResult::failure(QStringLiteral("续借次数应在 0~10 次之间"), ErrorCode::Validation);
    }
    if (information.overdueFineCentsPerDay < 0) {
        return OperationResult::failure(QStringLiteral("逾期罚金不能为负数"), ErrorCode::Validation);
    }
    auto updated = information;
    updated.libraryName = updated.libraryName.trimmed();
    if (const auto saved = repository.save(updated); !saved.ok) return saved;
    current = updated;
    return OperationResult::success(QStringLiteral("系统设置已保存"));
}

} // namespace Library::Application
