#include "include/team4_statistics/informationservice.h"

#include "include/database/librarydatabase.h"

#include <QSettings>
#include <QTime>

namespace {
constexpr auto kLibraryName = "libraryName";
constexpr auto kOpeningTime = "openingTime";
constexpr auto kClosingTime = "closingTime";
constexpr auto kLoanDays = "loanDays";
constexpr auto kMaxRenewals = "maxRenewals";
constexpr auto kFinePerDay = "overdueFineCentsPerDay";
constexpr auto kDatabaseMigrationKey = "systemSettingsMigratedToDatabase";
}

namespace Library::Team4 {

InformationService::InformationService()
{
    load();
}

void InformationService::load()
{
    // Load legacy local values so they can be migrated when the database is attached.
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    hasLegacyValues = settings.contains(kLibraryName) || settings.contains(kOpeningTime)
                      || settings.contains(kClosingTime) || settings.contains(kLoanDays)
                      || settings.contains(kMaxRenewals) || settings.contains(kFinePerDay);
    current.libraryName = settings.value(kLibraryName, current.libraryName).toString();
    current.openingTime = settings.value(kOpeningTime, current.openingTime).toString();
    current.closingTime = settings.value(kClosingTime, current.closingTime).toString();
    current.loanDays = settings.value(kLoanDays, current.loanDays).toInt();
    current.maxRenewals = settings.value(kMaxRenewals, current.maxRenewals).toInt();
    current.overdueFineCentsPerDay = settings.value(kFinePerDay, current.overdueFineCentsPerDay).toInt();
}

bool InformationService::save()
{
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    settings.setValue(kLibraryName, current.libraryName);
    settings.setValue(kOpeningTime, current.openingTime);
    settings.setValue(kClosingTime, current.closingTime);
    settings.setValue(kLoanDays, current.loanDays);
    settings.setValue(kMaxRenewals, current.maxRenewals);
    settings.setValue(kFinePerDay, current.overdueFineCentsPerDay);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        persistenceError = QStringLiteral("无法保存本机系统设置。");
        return false;
    }
    return true;
}

OperationResult InformationService::attachDatabase(LibraryDatabase *database)
{
    if (!database || !database->isReady()) {
        return OperationResult::failure(QStringLiteral("数据库未就绪，无法加载系统设置。"));
    }
    this->database = database;

    SystemInformation stored = current;
    bool found = false;
    if (!database->loadSystemInformation(stored, found)) {
        persistenceError = database->lastError();
        return OperationResult::failure(persistenceError);
    }
    QSettings settings(QStringLiteral("BooksManagementSystem"), QStringLiteral("Library"));
    const bool migrated = settings.value(kDatabaseMigrationKey, false).toBool();
    const SystemInformation defaults;
    const bool databaseHasDefaults =
        stored.libraryName == defaults.libraryName
        && stored.openingTime == defaults.openingTime
        && stored.closingTime == defaults.closingTime
        && stored.loanDays == defaults.loanDays
        && stored.maxRenewals == defaults.maxRenewals
        && stored.overdueFineCentsPerDay == defaults.overdueFineCentsPerDay;
    const bool legacyDiffersFromDefaults =
        current.libraryName != defaults.libraryName
        || current.openingTime != defaults.openingTime
        || current.closingTime != defaults.closingTime
        || current.loanDays != defaults.loanDays
        || current.maxRenewals != defaults.maxRenewals
        || current.overdueFineCentsPerDay != defaults.overdueFineCentsPerDay;
    if (found && !( !migrated && hasLegacyValues && databaseHasDefaults
                    && legacyDiffersFromDefaults)) {
        current = stored;
    } else if (!database->saveSystemInformation(current)) {
        persistenceError = database->lastError();
        return OperationResult::failure(persistenceError);
    }

    settings.setValue(kDatabaseMigrationKey, true);
    settings.remove(kLibraryName);
    settings.remove(kOpeningTime);
    settings.remove(kClosingTime);
    settings.remove(kLoanDays);
    settings.remove(kMaxRenewals);
    settings.remove(kFinePerDay);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        persistenceError = QStringLiteral("系统设置已迁入数据库，但无法清理本机旧设置。");
        return OperationResult::failure(persistenceError);
    }
    hasLegacyValues = false;
    return OperationResult::success();
}

OperationResult InformationService::reload()
{
    if (!database) {
        load();
        return OperationResult::success();
    }
    SystemInformation stored = current;
    bool found = false;
    if (!database->loadSystemInformation(stored, found)) {
        persistenceError = database->lastError();
        return OperationResult::failure(persistenceError);
    }
    if (!found) {
        return OperationResult::failure(QStringLiteral("数据库中尚未初始化系统设置。"));
    }
    current = stored;
    return OperationResult::success();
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

    auto updated = information;
    updated.libraryName = updated.libraryName.trimmed();
    if (database) {
        if (!database->saveSystemInformation(updated)) {
            persistenceError = database->lastError();
            return OperationResult::failure(persistenceError);
        }
    } else {
        const auto previous = current;
        current = updated;
        if (!save()) {
            current = previous;
            return OperationResult::failure(persistenceError);
        }
    }
    current = updated;
    return OperationResult::success(QStringLiteral("系统设置已保存"));
}

} // namespace Library::Team4
