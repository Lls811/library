#include "include/team4_statistics/informationservice.h"

#include <QSettings>
#include <QTime>

namespace {
constexpr auto kLibraryName = "libraryName";
constexpr auto kOpeningTime = "openingTime";
constexpr auto kClosingTime = "closingTime";
constexpr auto kLoanDays = "loanDays";
constexpr auto kMaxRenewals = "maxRenewals";
constexpr auto kFinePerDay = "overdueFineCentsPerDay";
}

namespace Library::Team4 {

InformationService::InformationService()
{
    load();
}

void InformationService::load()
{
    // QSettings 会按 Windows 用户配置目录保存，改完重启仍然有效。
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    current.libraryName = settings.value(kLibraryName, current.libraryName).toString();
    current.openingTime = settings.value(kOpeningTime, current.openingTime).toString();
    current.closingTime = settings.value(kClosingTime, current.closingTime).toString();
    current.loanDays = settings.value(kLoanDays, current.loanDays).toInt();
    current.maxRenewals = settings.value(kMaxRenewals, current.maxRenewals).toInt();
    current.overdueFineCentsPerDay = settings.value(kFinePerDay, current.overdueFineCentsPerDay).toInt();
}

void InformationService::save() const
{
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    settings.setValue(kLibraryName, current.libraryName);
    settings.setValue(kOpeningTime, current.openingTime);
    settings.setValue(kClosingTime, current.closingTime);
    settings.setValue(kLoanDays, current.loanDays);
    settings.setValue(kMaxRenewals, current.maxRenewals);
    settings.setValue(kFinePerDay, current.overdueFineCentsPerDay);
    settings.sync();
}

SystemInformation InformationService::information() const
{
    return current;
}

OperationResult InformationService::updateInformation(const SystemInformation &information)
{
    // 在写入前做一次校验，避免把非法规则保存下来。
    if (information.libraryName.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("馆名不能为空"));
    }

    const auto opening = QTime::fromString(information.openingTime, QStringLiteral("HH:mm"));
    const auto closing = QTime::fromString(information.closingTime, QStringLiteral("HH:mm"));
    if (!opening.isValid() || !closing.isValid()) {
        return OperationResult::failure(QStringLiteral("开馆/闭馆时间格式应为 HH:mm"));
    }
    if (opening >= closing) {
        return OperationResult::failure(QStringLiteral("开馆时间必须早于闭馆时间"));
    }
    if (information.loanDays < 1 || information.loanDays > 365) {
        return OperationResult::failure(QStringLiteral("借阅期限应在 1~365 天之间"));
    }
    if (information.maxRenewals < 0 || information.maxRenewals > 10) {
        return OperationResult::failure(QStringLiteral("续借次数应在 0~10 次之间"));
    }
    if (information.overdueFineCentsPerDay < 0) {
        return OperationResult::failure(QStringLiteral("逾期罚金不能为负数"));
    }

    current = information;
    current.libraryName = current.libraryName.trimmed();
    save();
    return OperationResult::success(QStringLiteral("系统设置已保存"));
}

} // namespace Library::Team4
