#include "application/UserApplicationService.h"

#include "domain/AccountSecurity.h"

#include <QStringList>

namespace Library::Application {


UserApplicationService::UserApplicationService(IReaderRepository &readers,
                                               IUserRepository &users,
                                               const IAuthorizationService &authorization)
    : readers(readers), users(users), authorization(authorization)
{
}

bool UserApplicationService::canManageWorkers(const Session &actor) const
{
    return authorization.canManageWorkers(actor);
}

bool UserApplicationService::canManageAdministrators(const Session &actor) const
{
    return authorization.canManageAdministrators(actor);
}

bool UserApplicationService::canManageWorker(const Session &actor, const Worker &target) const
{
    return authorization.canManageWorker(actor, target);
}

OperationResult UserApplicationService::requireReaderManager(const Session &actor) const
{
    return requirePermission(authorization.canManageReaders(actor), actor,
                             QStringLiteral("当前账号无权管理读者账号。"));
}

OperationResult UserApplicationService::requireWorkerAdmin(const Session &actor) const
{
    return requirePermission(authorization.canManageWorkers(actor), actor,
                             QStringLiteral("当前账号无权管理人员账号。"));
}

OperationResult UserApplicationService::persist(const Reader &reader, bool isNew, const Reader *expected)
{
    return readers.save(reader, isNew, expected);
}

QueryResult<Reader> UserApplicationService::searchReaders(const QString &keyword,
                                                          const PageRequest &page) const
{
    if (!page.isValid()) {
        return QueryResult<Reader>::failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    }
    PageResult<Reader> result;
    const auto loaded = readers.search(keyword, page, result);
    if (!loaded.ok) return QueryResult<Reader>::failure(loaded);
    return QueryResult<Reader>::success(result.items, page, result.totalItems);
}

QueryResult<Reader> UserApplicationService::allReaders(const QString &keyword) const
{
    return loadAllPages<Reader>([this, &keyword](const PageRequest &request,
                                                PageResult<Reader> &page) {
        return readers.search(keyword, request, page);
    });
}

QueryResult<Reader> UserApplicationService::blacklistedReaders() const
{
    const auto all = allReaders();
    if (!all.ok) return QueryResult<Reader>::failure(all.message, all.code);
    QList<Reader> result;
    for (const auto &reader : all.items) {
        if (reader.blacklisted) result.append(reader);
    }
    return QueryResult<Reader>::success(result,
                                        PageRequest{1, PageRequest::MaximumPageSize},
                                        result.size());
}

OperationResult UserApplicationService::saveReader(const Session &actor, const Reader &reader)
{
    if (const auto permitted = requireReaderManager(actor); !permitted.ok) return permitted;
    if (reader.name.trimmed().isEmpty() || reader.username.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("姓名和登录账号不能为空。"), ErrorCode::Validation);
    }
    Reader existing; bool found = false;
    if (const auto loaded = readers.findById(reader.id, existing, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    bool usernameTaken = false;
    if (const auto checked = users.usernameExists(reader.username.trimmed(), reader.id, usernameTaken); !checked.ok) return checked;
    if (usernameTaken) return OperationResult::failure(QStringLiteral("登录账号已被使用。"), ErrorCode::Conflict);
    auto updated = reader;
    updated.name = updated.name.trimmed();
    updated.username = updated.username.trimmed();
    updated.passwordSalt = existing.passwordSalt;
    updated.passwordHash = existing.passwordHash;
    updated.lastLogin = existing.lastLogin;
    if (const auto saved = persist(updated, false, &existing); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("读者信息已更新。"));
}

OperationResult UserApplicationService::createReader(const Session &actor, Reader reader,
                                                     const QString &password)
{
    if (const auto permitted = requireReaderManager(actor); !permitted.ok) return permitted;
    if (reader.id <= 0) reader.id = nextReaderId();
    if (reader.name.trimmed().isEmpty() || reader.username.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("读者编号、姓名和登录账号不能为空。"), ErrorCode::Validation);
    }
    if (!Domain::AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("初始密码至少需要 5 个字符。"), ErrorCode::Validation);
    }
    bool usernameTaken = false;
    if (const auto checked = users.usernameExists(reader.username.trimmed(), reader.id, usernameTaken); !checked.ok) return checked;
    if (usernameTaken) return OperationResult::failure(QStringLiteral("登录账号已被使用。"), ErrorCode::Conflict);
    Worker worker; bool workerFound = false;
    if (const auto found = users.findWorkerById(reader.id, worker, workerFound); !found.ok) return found;
    if (workerFound) return OperationResult::failure(QStringLiteral("用户编号已被占用。"), ErrorCode::Conflict);
    Reader existing; bool readerFound = false;
    if (const auto found = readers.findById(reader.id, existing, readerFound); !found.ok) return found;
    if (readerFound) return OperationResult::failure(QStringLiteral("读者编号已存在。"), ErrorCode::Conflict);
    reader.name = reader.name.trimmed();
    reader.username = reader.username.trimmed();
    reader.passwordSalt = Domain::AccountSecurity::createSalt();
    reader.passwordHash = Domain::AccountSecurity::hashPassword(password, reader.passwordSalt);
    if (const auto saved = persist(reader, true); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("读者账号已创建。"));
}

OperationResult UserApplicationService::setReaderEnabled(const Session &actor, int readerId,
                                                         bool enabled)
{
    if (const auto permitted = requireReaderManager(actor); !permitted.ok) return permitted;
    Reader reader; bool found = false;
    if (const auto loaded = readers.findById(readerId, reader, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    const auto expected = reader;
    reader.enabled = enabled;
    if (const auto saved = persist(reader, false, &expected); !saved.ok) return saved;
    return OperationResult::success(enabled ? QStringLiteral("读者账号已启用。") : QStringLiteral("读者账号已停用。"));
}

OperationResult UserApplicationService::setReaderBlacklisted(const Session &actor, int readerId,
                                                             bool blacklisted)
{
    if (const auto permitted = requireReaderManager(actor); !permitted.ok) return permitted;
    Reader reader; bool found = false;
    if (const auto loaded = readers.findById(readerId, reader, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    const auto expected = reader;
    reader.blacklisted = blacklisted;
    if (const auto saved = persist(reader, false, &expected); !saved.ok) return saved;
    return OperationResult::success(blacklisted ? QStringLiteral("读者已加入黑名单。") : QStringLiteral("读者已移出黑名单。"));
}

OperationResult UserApplicationService::changeReaderPassword(const Session &actor, int readerId,
                                                             const QString &password)
{
    const bool allowed = authorization.canManageReaders(actor)
                         || (actor.authenticated && actor.role == WorkerRole::Reader
                             && actor.userId == readerId);
    if (const auto permitted = requirePermission(allowed, actor,
                                                 QStringLiteral("当前账号无权修改该读者密码。"));
        !permitted.ok) return permitted;
    if (!Domain::AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("密码至少需要 5 个字符。"), ErrorCode::Validation);
    }
    Reader reader; bool found = false;
    if (const auto loaded = readers.findById(readerId, reader, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    const auto expected = reader;
    reader.passwordSalt = Domain::AccountSecurity::createSalt();
    reader.passwordHash = Domain::AccountSecurity::hashPassword(password, reader.passwordSalt);
    if (const auto saved = persist(reader, false, &expected); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("读者密码已修改。"));
}

std::optional<Reader> UserApplicationService::findReader(int readerId) const
{
    Reader reader; bool found = false;
    if (!readers.findById(readerId, reader, found).ok || !found) return std::nullopt;
    return reader;
}

int UserApplicationService::nextReaderId() const
{
    int next = 1;
    const auto readerList = allReaders();
    if (readerList.ok) {
        for (const auto &reader : readerList.items) next = qMax(next, reader.id + 1);
    }
    const auto workerList = allWorkers();
    if (workerList.ok) {
        for (const auto &worker : workerList.items) next = qMax(next, worker.id + 1);
    }
    return next;
}

OperationResult UserApplicationService::recordReaderLogin(int readerId, const QDateTime &dateTime)
{
    Reader reader; bool found = false;
    if (const auto loaded = readers.findById(readerId, reader, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    return readers.recordLogin(readerId, dateTime);
}



namespace {

bool validStaffRole(WorkerRole role)
{
    return role == WorkerRole::Librarian || role == WorkerRole::Administrator;
}

bool matchesWorker(const Worker &worker, const QString &keyword)
{
    if (keyword.isEmpty()) return true;
    return QStringList{QString::number(worker.id), worker.employeeNo, worker.name,
                       worker.phone, worker.username}
        .join(' ')
        .contains(keyword, Qt::CaseInsensitive);
}

} // namespace

OperationResult UserApplicationService::persist(const Worker &worker, bool isNew, const Worker *expected)
{
    return users.saveWorker(worker, isNew, expected);
}

QueryResult<Worker> UserApplicationService::allWorkers() const
{
    return loadAllPages<Worker>([this](const PageRequest &request, PageResult<Worker> &page) {
        return users.searchWorkers({}, request, page);
    });
}

QueryResult<Worker> UserApplicationService::searchWorkers(const WorkerQuery &query,
                                                          const PageRequest &page) const
{
    if (!page.isValid()) {
        return QueryResult<Worker>::failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    }
    const auto all = allWorkers();
    if (!all.ok) return QueryResult<Worker>::failure(all.message, all.code);

    const QString keyword = query.keyword.trimmed();
    QList<Worker> filtered;
    for (const auto &worker : all.items) {
        if (query.filterByRole && worker.role != query.role) continue;
        if (query.status == 1 && !worker.enabled) continue;
        if (query.status == 2 && worker.enabled) continue;
        if (!matchesWorker(worker, keyword)) continue;
        filtered.append(worker);
    }
    const int total = filtered.size();
    QList<Worker> pageItems;
    const int begin = int(page.offset());
    if (begin < total) pageItems = filtered.mid(begin, page.pageSize);
    return QueryResult<Worker>::success(pageItems, page, total);
}

QueryResult<WorkerSummary> UserApplicationService::workerSummary() const
{
    const auto all = allWorkers();
    if (!all.ok) return QueryResult<WorkerSummary>::failure(all.message, all.code);
    WorkerSummary summary;
    for (const auto &worker : all.items) {
        ++summary.total;
        if (worker.enabled) ++summary.enabled;
        if (worker.role == WorkerRole::Librarian) ++summary.librarians;
        if (worker.role == WorkerRole::Administrator) ++summary.administrators;
        if (worker.isSuperAdmin) ++summary.superAdministrators;
    }
    return QueryResult<WorkerSummary>::success(QList<WorkerSummary>{summary},
                                               PageRequest{1, PageRequest::MaximumPageSize}, 1);
}

OperationResult UserApplicationService::updateWorker(const Worker &existing, Worker updated,
                                                     const QString &successMessage)
{
    const auto saved = persist(updated, false, &existing);
    if (!saved.ok) return saved;
    return OperationResult::success(successMessage);
}

OperationResult UserApplicationService::saveWorker(const Session &actor, const Worker &worker)
{
    if (const auto permitted = requireWorkerAdmin(actor); !permitted.ok) return permitted;
    if (worker.employeeNo.trimmed().isEmpty() || worker.name.trimmed().isEmpty()
        || worker.username.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("工号、姓名和登录账号不能为空。"), ErrorCode::Validation);
    }
    if (!validStaffRole(worker.role)) {
        return OperationResult::failure(QStringLiteral("请选择有效的人员角色。"), ErrorCode::Validation);
    }
    Worker existing; bool found = false;
    if (const auto loaded = users.findWorkerById(worker.id, existing, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("人员不存在。"), ErrorCode::NotFound);
    if (!authorization.canManageWorker(actor, existing)) {
        return OperationResult::failure(QStringLiteral("当前账号无权管理该管理员账号。"), ErrorCode::Forbidden);
    }
    if (!authorization.canAssignWorkerRole(actor, worker.role)) {
        return OperationResult::failure(QStringLiteral("当前账号无权分配该人员角色。"), ErrorCode::Forbidden);
    }
    if (existing.isSuperAdmin && (worker.role != WorkerRole::Administrator || !worker.enabled)) {
        return OperationResult::failure(QStringLiteral("初始超级管理员不能被降级或停用。"), ErrorCode::Validation);
    }
    bool usernameTaken = false;
    if (const auto checked = users.usernameExists(worker.username.trimmed(), worker.id, usernameTaken); !checked.ok) return checked;
    if (usernameTaken) return OperationResult::failure(QStringLiteral("登录账号已被使用。"), ErrorCode::Conflict);
    auto updated = worker;
    updated.employeeNo = updated.employeeNo.trimmed();
    updated.name = updated.name.trimmed();
    updated.phone = updated.phone.trimmed();
    updated.username = updated.username.trimmed();
    updated.passwordSalt = existing.passwordSalt;
    updated.passwordHash = existing.passwordHash;
    updated.lastLoginDate = existing.lastLoginDate;
    updated.isSuperAdmin = existing.isSuperAdmin;
    return updateWorker(existing, updated, QStringLiteral("人员信息已更新。"));
}

OperationResult UserApplicationService::createWorker(const Session &actor, Worker worker,
                                                     const QString &password)
{
    if (const auto permitted = requireWorkerAdmin(actor); !permitted.ok) return permitted;
    if (worker.id <= 0) worker.id = nextWorkerId();
    if (worker.employeeNo.trimmed().isEmpty() || worker.name.trimmed().isEmpty()
        || worker.username.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("人员编号、工号、姓名和登录账号不能为空。"), ErrorCode::Validation);
    }
    if (!validStaffRole(worker.role)) {
        return OperationResult::failure(QStringLiteral("请选择有效的人员角色。"), ErrorCode::Validation);
    }
    if (!authorization.canAssignWorkerRole(actor, worker.role)) {
        return OperationResult::failure(QStringLiteral("当前账号无权创建该角色的人员账号。"), ErrorCode::Forbidden);
    }
    if (!Domain::AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("初始密码至少需要 5 个字符。"), ErrorCode::Validation);
    }
    bool usernameTaken = false;
    if (const auto checked = users.usernameExists(worker.username.trimmed(), worker.id, usernameTaken); !checked.ok) return checked;
    if (usernameTaken) return OperationResult::failure(QStringLiteral("登录账号已被使用。"), ErrorCode::Conflict);
    Worker existing; bool found = false;
    if (const auto loaded = users.findWorkerById(worker.id, existing, found); !loaded.ok) return loaded;
    if (found) return OperationResult::failure(QStringLiteral("用户编号已被占用。"), ErrorCode::Conflict);
    worker.employeeNo = worker.employeeNo.trimmed();
    worker.name = worker.name.trimmed();
    worker.phone = worker.phone.trimmed();
    worker.username = worker.username.trimmed();
    worker.isSuperAdmin = false; // 初始超级管理员标记只能由首次安装迁移写入，普通 CRUD 不得授予。
    worker.passwordSalt = Domain::AccountSecurity::createSalt();
    worker.passwordHash = Domain::AccountSecurity::hashPassword(password, worker.passwordSalt);
    if (const auto saved = persist(worker, true); !saved.ok) return saved;
    return OperationResult::success(QStringLiteral("人员账号已创建。"));
}

OperationResult UserApplicationService::disableWorker(const Session &actor, int workerId)
{
    return setWorkerEnabled(actor, workerId, false);
}

OperationResult UserApplicationService::setWorkerEnabled(const Session &actor, int workerId,
                                                         bool enabled)
{
    if (const auto permitted = requireWorkerAdmin(actor); !permitted.ok) return permitted;
    Worker worker; bool found = false;
    if (const auto loaded = users.findWorkerById(workerId, worker, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("人员不存在。"), ErrorCode::NotFound);
    if (!authorization.canManageWorker(actor, worker)) {
        return OperationResult::failure(QStringLiteral("当前账号无权管理该管理员账号。"), ErrorCode::Forbidden);
    }
    if (!enabled && actor.userId == workerId) {
        return OperationResult::failure(QStringLiteral("不能停用当前登录的账号。"), ErrorCode::Validation);
    }
    if (worker.isSuperAdmin && !enabled) {
        return OperationResult::failure(QStringLiteral("初始超级管理员不能被停用。"), ErrorCode::Validation);
    }
    const auto existing = worker;
    worker.enabled = enabled;
    return updateWorker(existing, worker,
                        enabled ? QStringLiteral("人员账号已启用。") : QStringLiteral("人员账号已停用。"));
}

OperationResult UserApplicationService::changeWorkerPassword(const Session &actor, int workerId,
                                                             const QString &password)
{
    if (!actor.authenticated) {
        return OperationResult::failure(QStringLiteral("请先登录后再修改密码。"),
                                        ErrorCode::Unauthenticated);
    }
    if (!Domain::AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("密码至少需要 5 个字符。"), ErrorCode::Validation);
    }
    Worker worker; bool found = false;
    if (const auto loaded = users.findWorkerById(workerId, worker, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("人员不存在。"), ErrorCode::NotFound);
    const bool selfService = actor.role != WorkerRole::Reader && actor.userId == workerId;
    if (const auto permitted = requirePermission(selfService || authorization.canManageWorker(actor, worker),
                                                 actor, QStringLiteral("当前账号无权修改该人员密码。"));
        !permitted.ok) return permitted;
    const auto existing = worker;
    worker.passwordSalt = Domain::AccountSecurity::createSalt();
    worker.passwordHash = Domain::AccountSecurity::hashPassword(password, worker.passwordSalt);
    return updateWorker(existing, worker, QStringLiteral("人员密码已修改。"));
}

std::optional<Worker> UserApplicationService::findWorker(int workerId) const
{
    Worker worker; bool found = false;
    if (!users.findWorkerById(workerId, worker, found).ok || !found) return std::nullopt;
    return worker;
}

int UserApplicationService::nextWorkerId() const
{
    int next = 10000;
    const auto workers = allWorkers();
    if (workers.ok) {
        for (const auto &worker : workers.items) next = qMax(next, worker.id + 1);
    }
    return next;
}

OperationResult UserApplicationService::recordWorkerLogin(int workerId, const QDate &date)
{
    Worker worker; bool found = false;
    if (const auto loaded = users.findWorkerById(workerId, worker, found); !loaded.ok) return loaded;
    if (!found) return OperationResult::failure(QStringLiteral("人员不存在。"), ErrorCode::NotFound);
    return users.recordWorkerLogin(workerId, date);
}

} // namespace Library::Application
