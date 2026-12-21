#include "application/AuthApplicationService.h"

#include "domain/AccountSecurity.h"

#include <QTime>

namespace Library::Application {

AuthApplicationService::AuthApplicationService(IAuthenticationRepository &repository)
    : repository(repository)
{
}

OperationResult AuthApplicationService::authenticate(const QString &username,
                                                       const QString &password,
                                                       Session &session)
{
    session = {};
    const auto normalizedUsername = username.trimmed();
    if (normalizedUsername.isEmpty() || password.isEmpty()) {
        return OperationResult::failure(QStringLiteral("用户名和密码不能为空。"),
                                        ErrorCode::Validation);
    }

    AuthenticationAccount account;
    const auto lookup = repository.findAccount(normalizedUsername, account);
    if (!lookup.ok) {
        if (lookup.code == ErrorCode::NotFound) {
            return OperationResult::failure(
                QStringLiteral("用户名或密码错误，或账号未在数据库中启用。"),
                ErrorCode::Unauthenticated);
        }
        return lookup;
    }

    Session authenticatedSession;
    if (account.workerAccount) {
        const auto &worker = account.worker;
        if (!worker.enabled) {
            return OperationResult::failure(QStringLiteral("该馆员账号已停用。"),
                                            ErrorCode::Forbidden);
        }
        if (!Domain::AccountSecurity::verifyPassword(
                password, worker.passwordSalt, worker.passwordHash)) {
            return OperationResult::failure(
                QStringLiteral("用户名或密码错误，或账号未在数据库中启用。"),
                ErrorCode::Unauthenticated);
        }
        authenticatedSession.userId = worker.id;
        authenticatedSession.username = worker.username;
        authenticatedSession.displayName = worker.name;
        authenticatedSession.client = ClientType::Manager;
        authenticatedSession.role = worker.role;
        authenticatedSession.isSuperAdmin = worker.isSuperAdmin;
        const auto recorded = repository.recordLogin(
            worker.id, true, QDateTime(QDate::currentDate(), QTime(12, 0)));
        if (!recorded.ok) {
            return recorded;
        }
    } else {
        const auto &reader = account.reader;
        if (!reader.enabled || reader.blacklisted) {
            return OperationResult::failure(QStringLiteral("该读者账号已停用或被列入黑名单。"),
                                            ErrorCode::Forbidden);
        }
        if (!Domain::AccountSecurity::verifyPassword(
                password, reader.passwordSalt, reader.passwordHash)) {
            return OperationResult::failure(
                QStringLiteral("用户名或密码错误，或账号未在数据库中启用。"),
                ErrorCode::Unauthenticated);
        }
        authenticatedSession.userId = reader.id;
        authenticatedSession.username = reader.username;
        authenticatedSession.displayName = reader.name;
        authenticatedSession.client = ClientType::User;
        authenticatedSession.role = WorkerRole::Reader;
        const auto recorded = repository.recordLogin(
            reader.id, false, QDateTime::currentDateTime());
        if (!recorded.ok) {
            return recorded;
        }
    }

    authenticatedSession.authenticated = true;
    session = authenticatedSession;
    return OperationResult::success();
}

OperationResult AuthApplicationService::verifyPassword(const Session &session,
                                                        const QString &password) const
{
    if (!session.authenticated || password.isEmpty()) {
        return OperationResult::failure(QStringLiteral("当前会话无效。"),
                                        ErrorCode::Unauthenticated);
    }

    AuthenticationAccount account;
    const auto lookup = repository.findAccount(session.username, account);
    if (!lookup.ok) {
        return lookup;
    }
    if (account.workerAccount) {
        const auto &worker = account.worker;
        if (worker.id != session.userId || !worker.enabled
            || !Domain::AccountSecurity::verifyPassword(
                password, worker.passwordSalt, worker.passwordHash)) {
            return OperationResult::failure(QStringLiteral("当前密码不正确。"),
                                            ErrorCode::Unauthenticated);
        }
    } else {
        const auto &reader = account.reader;
        if (reader.id != session.userId || !reader.enabled || reader.blacklisted
            || !Domain::AccountSecurity::verifyPassword(
                password, reader.passwordSalt, reader.passwordHash)) {
            return OperationResult::failure(QStringLiteral("当前密码不正确。"),
                                            ErrorCode::Unauthenticated);
        }
    }
    return OperationResult::success();
}

bool AuthApplicationService::canManageBooks(const Session &session) const
{
    return session.authenticated && session.role == WorkerRole::Librarian;
}

bool AuthApplicationService::canManageReaders(const Session &session) const
{
    return canManageBooks(session);
}

bool AuthApplicationService::canManageWorkers(const Session &session) const
{
    return session.authenticated && session.role == WorkerRole::Administrator;
}

bool AuthApplicationService::canManageAdministrators(const Session &session) const
{
    return canManageWorkers(session) && session.isSuperAdmin;
}

bool AuthApplicationService::canManageWorker(const Session &session, const Worker &target) const
{
    if (!canManageWorkers(session)) return false;
    if (target.role == WorkerRole::Administrator) return canManageAdministrators(session);
    return true;
}

bool AuthApplicationService::canAssignWorkerRole(const Session &session, WorkerRole role) const
{
    if (!canManageWorkers(session)) return false;
    if (role == WorkerRole::Administrator) return canManageAdministrators(session);
    return role == WorkerRole::Librarian;
}

bool AuthApplicationService::canViewStatistics(const Session &session) const
{
    return session.authenticated
           && (session.role == WorkerRole::Librarian
               || session.role == WorkerRole::Administrator);
}

bool AuthApplicationService::canActForReader(const Session &session, int readerId) const
{
    if (!session.authenticated || readerId <= 0) return false;
    if (session.role == WorkerRole::Reader) return session.userId == readerId;
    return canManageBooks(session);
}

} // namespace Library::Application
