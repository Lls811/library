#include "infrastructure/repositories/MySqlUserRepository.h"

#include "infrastructure/mysql/DatabaseTransaction.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QTime>
#include <QVariant>

namespace Library::Infrastructure {
namespace {

constexpr int kLoginTimeHour = 12;

QString roleCode(WorkerRole role)
{
    return role == WorkerRole::Administrator ? QStringLiteral("administrator")
                                             : QStringLiteral("librarian");
}

WorkerRole roleFromCode(const QString &code)
{
    if (code == QLatin1String("administrator")) return WorkerRole::Administrator;
    return WorkerRole::Librarian;
}

bool sameLoginDate(const QDateTime &stored, const QDate &expected)
{
    return stored.date() == expected;
}

} // namespace

MySqlUserRepository::MySqlUserRepository(MySqlConnection &connection)
    : MySqlRepositoryBase(connection)
{
}

OperationResult MySqlUserRepository::usernameExists(const QString &username, int exceptId,
                                                    bool &exists) const
{
    exists = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral("SELECT 1 FROM users WHERE LOWER(username)=LOWER(?) AND id<>? LIMIT 1"));
    query.addBindValue(username.trimmed());
    query.addBindValue(exceptId);
    if (!query.exec()) return failure(query.lastError().text());
    exists = query.next();
    return OperationResult::success();
}

OperationResult MySqlUserRepository::findById(int id, Reader &reader, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral(
        "SELECT r.id,r.name,r.type,r.phone,u.username,u.password_salt,u.password_hash,"
        "u.enabled,u.blacklisted,u.last_login FROM readers r LEFT JOIN users u ON u.id=r.id "
        "WHERE r.id=?"));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (!query.next()) return OperationResult::success();
    reader.id = query.value(0).toInt();
    reader.name = query.value(1).toString();
    reader.type = query.value(2).toString();
    reader.phone = query.value(3).toString();
    reader.username = query.value(4).toString();
    reader.passwordSalt = query.value(5).toByteArray();
    reader.passwordHash = query.value(6).toByteArray();
    reader.enabled = query.value(7).isNull() ? true : query.value(7).toBool();
    reader.blacklisted = query.value(8).toBool();
    reader.lastLogin = query.value(9).toDateTime();
    found = true;
    return OperationResult::success();
}

OperationResult MySqlUserRepository::search(const QString &keyword, const PageRequest &page,
                                            PageResult<Reader> &result) const
{
    if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    if (const auto ready = checkReady(); !ready.ok) return ready;
    const auto pattern = QStringLiteral("%%%1%%").arg(keyword.trimmed());
    const QString where = keyword.trimmed().isEmpty() ? QString()
        : QStringLiteral("WHERE CAST(r.id AS CHAR) LIKE ? OR r.name LIKE ? OR r.type LIKE ? "
                         "OR r.phone LIKE ? OR u.username LIKE ?");
    auto bindFilter = [&](QSqlQuery &query) {
        if (keyword.trimmed().isEmpty()) return;
        for (int i = 0; i < 5; ++i) query.addBindValue(pattern);
    };
    QSqlQuery count(*db());
    count.prepare(QStringLiteral("SELECT COUNT(*) FROM readers r LEFT JOIN users u ON u.id=r.id %1").arg(where));
    bindFilter(count);
    if (!count.exec() || !count.next()) return failure(count.lastError().text());
    result = {};
    result.request = page;
    result.totalItems = count.value(0).toInt();
    // 列表必须带上账号状态字段：读者管理表格、借阅页读者下拉框和跨客户端同步
    // 都依赖这一份快照判断启用/黑名单，缺失时会把黑名单读者当成正常读者。
    QSqlQuery query(*db());
    query.prepare(QStringLiteral(
        "SELECT r.id,r.name,r.type,r.phone,u.username,u.password_salt,u.password_hash,"
        "u.enabled,u.blacklisted,u.last_login FROM readers r LEFT JOIN users u ON u.id=r.id "
        "%1 ORDER BY r.id LIMIT ? OFFSET ?").arg(where));
    bindFilter(query);
    query.addBindValue(page.pageSize);
    query.addBindValue(page.offset());
    if (!query.exec()) return failure(query.lastError().text());
    while (query.next()) {
        Reader reader;
        reader.id = query.value(0).toInt();
        reader.name = query.value(1).toString();
        reader.type = query.value(2).toString();
        reader.phone = query.value(3).toString();
        reader.username = query.value(4).toString();
        reader.passwordSalt = query.value(5).toByteArray();
        reader.passwordHash = query.value(6).toByteArray();
        reader.enabled = query.value(7).isNull() ? true : query.value(7).toBool();
        reader.blacklisted = query.value(8).toBool();
        reader.lastLogin = query.value(9).toDateTime();
        result.items.append(reader);
    }
    return OperationResult::success();
}

OperationResult MySqlUserRepository::save(const Reader &reader, bool isNew, const Reader *expected)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    if (!isNew && !expected) return failure(QStringLiteral("更新读者时必须提供原始记录。"), ErrorCode::Validation);
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    if (!isNew) {
        QSqlQuery current(*db());
        current.prepare(QStringLiteral(
            "SELECT r.name,r.type,r.phone,u.username,u.password_salt,u.password_hash,u.enabled,"
            "u.blacklisted,u.last_login FROM readers r JOIN users u ON u.id=r.id "
            "WHERE r.id=? FOR UPDATE"));
        current.addBindValue(reader.id);
        if (!current.exec()) return failure(current.lastError().text());
        if (!current.next()) return failure(QStringLiteral("读者不存在，请刷新后重试。"), ErrorCode::NotFound);
        const auto storedLogin = current.value(8).toDateTime();
        const bool sameLogin = storedLogin.isValid() == expected->lastLogin.isValid()
            && (!storedLogin.isValid() || storedLogin.toSecsSinceEpoch() == expected->lastLogin.toSecsSinceEpoch());
        const bool unchanged = current.value(0).toString() == expected->name
            && current.value(1).toString() == expected->type
            && current.value(2).toString() == expected->phone
            && current.value(3).toString() == expected->username
            && current.value(4).toByteArray() == expected->passwordSalt
            && current.value(5).toByteArray() == expected->passwordHash
            && current.value(6).toBool() == expected->enabled
            && current.value(7).toBool() == expected->blacklisted && sameLogin;
        if (!unchanged) return failure(QStringLiteral("读者记录已被其他客户端修改，请刷新后重试。"), ErrorCode::Conflict);
    }
    QSqlQuery identity(*db());
    identity.prepare(isNew
        ? QStringLiteral("SELECT 1 FROM readers WHERE id=? UNION ALL SELECT 1 FROM workers WHERE user_id=? UNION ALL SELECT 1 FROM users WHERE id=?")
        : QStringLiteral("SELECT 1 FROM readers WHERE id=?"));
    identity.addBindValue(reader.id);
    if (isNew) { identity.addBindValue(reader.id); identity.addBindValue(reader.id); }
    if (!identity.exec()) return failure(identity.lastError().text());
    if (isNew && identity.next()) return failure(QStringLiteral("用户编号已被占用。"), ErrorCode::Conflict);
    if (!isNew && !identity.next()) return failure(QStringLiteral("读者不存在，请刷新后重试。"), ErrorCode::NotFound);
    identity.finish();

    QSqlQuery user(*db());
    user.prepare(QStringLiteral(
        "INSERT INTO users(id,username,password_salt,password_hash,enabled,blacklisted,last_login) "
        "VALUES(?,?,?,?,?,?,?) ON DUPLICATE KEY UPDATE username=VALUES(username),"
        "password_salt=VALUES(password_salt),password_hash=VALUES(password_hash),"
        "enabled=VALUES(enabled),blacklisted=VALUES(blacklisted),last_login=VALUES(last_login)"));
    for (const auto &value : {QVariant(reader.id), QVariant(reader.username), QVariant(reader.passwordSalt),
                              QVariant(reader.passwordHash), QVariant(reader.enabled),
                              QVariant(reader.blacklisted),
                              reader.lastLogin.isValid() ? QVariant(reader.lastLogin) : QVariant()}) {
        user.addBindValue(value);
    }
    if (!user.exec()) return failure(user.lastError().text());
    QSqlQuery profile(*db());
    profile.prepare(isNew ? QStringLiteral("INSERT INTO readers(id,name,type,phone) VALUES(?,?,?,?)")
                          : QStringLiteral("UPDATE readers SET name=?,type=?,phone=? WHERE id=?"));
    if (isNew) profile.addBindValue(reader.id);
    profile.addBindValue(reader.name);
    profile.addBindValue(reader.type);
    profile.addBindValue(reader.phone);
    if (!isNew) profile.addBindValue(reader.id);
    if (!profile.exec()) return failure(profile.lastError().text());
    QSqlQuery clearRole(*db());
    clearRole.prepare(QStringLiteral("DELETE FROM user_roles WHERE user_id=?"));
    clearRole.addBindValue(reader.id);
    if (!clearRole.exec()) return failure(clearRole.lastError().text());
    QSqlQuery assignRole(*db());
    assignRole.prepare(QStringLiteral("INSERT INTO user_roles(user_id,role_code) VALUES(?,?)"));
    assignRole.addBindValue(reader.id);
    assignRole.addBindValue(QStringLiteral("reader"));
    if (!assignRole.exec()) return failure(assignRole.lastError().text());
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlUserRepository::setEnabled(int id, bool enabled)
{
    Reader reader;
    bool found = false;
    if (const auto loaded = findById(id, reader, found); !loaded.ok) return loaded;
    if (!found) return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    const auto expected = reader;
    reader.enabled = enabled;
    return save(reader, false, &expected);
}

OperationResult MySqlUserRepository::setBlacklisted(int id, bool blacklisted)
{
    Reader reader;
    bool found = false;
    if (const auto loaded = findById(id, reader, found); !loaded.ok) return loaded;
    if (!found) return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    const auto expected = reader;
    reader.blacklisted = blacklisted;
    return save(reader, false, &expected);
}


OperationResult MySqlUserRepository::recordLogin(int id, const QDateTime &dateTime)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    QSqlQuery update(*db());
    update.prepare(QStringLiteral("UPDATE users SET last_login=? WHERE id=? AND EXISTS "
                                  "(SELECT 1 FROM readers WHERE readers.id=users.id)"));
    update.addBindValue(dateTime);
    update.addBindValue(id);
    if (!update.exec()) return failure(update.lastError().text());
    if (update.numRowsAffected() == 0) {
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM readers WHERE id=?"));
        exists.addBindValue(id);
        if (!exists.exec() || !exists.next()) return failure(QStringLiteral("读者不存在。"), ErrorCode::NotFound);
    }
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlUserRepository::findWorkerById(int id, Worker &worker, bool &found) const
{
    found = false;
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QSqlQuery query(*db());
    query.prepare(QStringLiteral(
        "SELECT u.id,w.employee_no,u.username,u.password_salt,u.password_hash,u.enabled,"
        "u.last_login,ur.role_code,p.name,p.phone,w.is_super_admin FROM workers w JOIN users u ON u.id=w.user_id "
        "JOIN users_profile p ON p.id=u.id LEFT JOIN user_roles ur ON ur.user_id=u.id WHERE u.id=?"));
    query.addBindValue(id);
    if (!query.exec()) return failure(query.lastError().text());
    if (!query.next()) return OperationResult::success();
    worker.id = query.value(0).toInt();
    worker.employeeNo = query.value(1).toString();
    worker.username = query.value(2).toString();
    worker.passwordSalt = query.value(3).toByteArray();
    worker.passwordHash = query.value(4).toByteArray();
    worker.enabled = query.value(5).toBool();
    worker.lastLoginDate = query.value(6).toDateTime().date();
    worker.role = roleFromCode(query.value(7).toString());
    worker.name = query.value(8).toString();
    worker.phone = query.value(9).toString();
    worker.isSuperAdmin = query.value(10).toBool();
    found = true;
    return OperationResult::success();
}

OperationResult MySqlUserRepository::searchWorkers(const QString &keyword, const PageRequest &page,
                                                   PageResult<Worker> &result) const
{
    if (!page.isValid()) return failure(QStringLiteral("分页参数无效。"), ErrorCode::Validation);
    if (const auto ready = checkReady(); !ready.ok) return ready;
    const auto pattern = QStringLiteral("%%%1%%").arg(keyword.trimmed());
    const QString where = keyword.trimmed().isEmpty() ? QString()
        : QStringLiteral("WHERE CAST(u.id AS CHAR) LIKE ? OR w.employee_no LIKE ? OR p.name LIKE ? "
                         "OR p.phone LIKE ? OR u.username LIKE ?");
    auto bindFilter = [&](QSqlQuery &query) {
        if (keyword.trimmed().isEmpty()) return;
        for (int i = 0; i < 5; ++i) query.addBindValue(pattern);
    };
    const QString base = QStringLiteral(
        "FROM workers w JOIN users u ON u.id=w.user_id JOIN users_profile p ON p.id=u.id "
        "LEFT JOIN user_roles ur ON ur.user_id=u.id %1");
    QSqlQuery count(*db());
    count.prepare(QStringLiteral("SELECT COUNT(*) %1").arg(base).arg(where));
    bindFilter(count);
    if (!count.exec() || !count.next()) return failure(count.lastError().text());
    result = {};
    result.request = page;
    result.totalItems = count.value(0).toInt();
    QSqlQuery query(*db());
    query.prepare(QStringLiteral(
        "SELECT u.id,w.employee_no,u.username,u.enabled,u.last_login,ur.role_code,p.name,p.phone,w.is_super_admin %1 "
        "ORDER BY u.id LIMIT ? OFFSET ?").arg(base).arg(where));
    bindFilter(query);
    query.addBindValue(page.pageSize);
    query.addBindValue(page.offset());
    if (!query.exec()) return failure(query.lastError().text());
    while (query.next()) {
        Worker worker;
        worker.id = query.value(0).toInt();
        worker.employeeNo = query.value(1).toString();
        worker.username = query.value(2).toString();
        worker.enabled = query.value(3).toBool();
        worker.lastLoginDate = query.value(4).toDateTime().date();
        worker.role = roleFromCode(query.value(5).toString());
        worker.name = query.value(6).toString();
        worker.phone = query.value(7).toString();
        worker.isSuperAdmin = query.value(8).toBool();
        result.items.append(worker);
    }
    return OperationResult::success();
}

OperationResult MySqlUserRepository::saveWorker(const Worker &worker, bool isNew,
                                                const Worker *expected)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    if (!isNew && !expected) return failure(QStringLiteral("更新馆员时必须提供原始记录。"), ErrorCode::Validation);
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    if (!isNew) {
        QSqlQuery current(*db());
        current.prepare(QStringLiteral(
            "SELECT w.employee_no,u.username,u.password_salt,u.password_hash,u.enabled,u.last_login,"
            "ur.role_code,p.name,p.phone,w.is_super_admin FROM workers w JOIN users u ON u.id=w.user_id "
            "JOIN users_profile p ON p.id=u.id LEFT JOIN user_roles ur ON ur.user_id=u.id "
            "WHERE w.user_id=? FOR UPDATE"));
        current.addBindValue(worker.id);
        if (!current.exec()) return failure(current.lastError().text());
        if (!current.next()) return failure(QStringLiteral("馆员记录已被删除或账号未初始化，请刷新后重试。"), ErrorCode::NotFound);
        const bool unchanged = current.value(0).toString() == expected->employeeNo
            && current.value(1).toString() == expected->username
            && current.value(2).toByteArray() == expected->passwordSalt
            && current.value(3).toByteArray() == expected->passwordHash
            && current.value(4).toBool() == expected->enabled
            && sameLoginDate(current.value(5).toDateTime(), expected->lastLoginDate)
            && current.value(6).toString() == roleCode(expected->role)
            && current.value(7).toString() == expected->name
            && current.value(8).toString() == expected->phone
            && current.value(9).toBool() == expected->isSuperAdmin;
        if (!unchanged) return failure(QStringLiteral("馆员记录已被其他客户端修改，请刷新后重试。"), ErrorCode::Conflict);
    }
    QSqlQuery identity(*db());
    identity.prepare(isNew
        ? QStringLiteral("SELECT 1 FROM readers WHERE id=? UNION ALL SELECT 1 FROM workers WHERE user_id=? UNION ALL SELECT 1 FROM users WHERE id=?")
        : QStringLiteral("SELECT 1 FROM workers WHERE user_id=?"));
    identity.addBindValue(worker.id);
    if (isNew) { identity.addBindValue(worker.id); identity.addBindValue(worker.id); }
    if (!identity.exec()) return failure(identity.lastError().text());
    if (isNew && identity.next()) return failure(QStringLiteral("用户编号已被占用。"), ErrorCode::Conflict);
    if (!isNew && !identity.next()) return failure(QStringLiteral("馆员不存在，请刷新后重试。"), ErrorCode::NotFound);
    identity.finish();

    const QDateTime lastLogin = worker.lastLoginDate.isValid()
        ? QDateTime(worker.lastLoginDate, QTime(kLoginTimeHour, 0)) : QDateTime();
    QSqlQuery user(*db());
    user.prepare(QStringLiteral(
        "INSERT INTO users(id,username,password_salt,password_hash,enabled,blacklisted,last_login) "
        "VALUES(?,?,?,?,?,0,?) ON DUPLICATE KEY UPDATE username=VALUES(username),"
        "password_salt=VALUES(password_salt),password_hash=VALUES(password_hash),enabled=VALUES(enabled),"
        "last_login=VALUES(last_login)"));
    for (const auto &value : {QVariant(worker.id), QVariant(worker.username), QVariant(worker.passwordSalt),
                              QVariant(worker.passwordHash), QVariant(worker.enabled),
                              lastLogin.isValid() ? QVariant(lastLogin) : QVariant()}) {
        user.addBindValue(value);
    }
    if (!user.exec()) return failure(user.lastError().text());
    QSqlQuery profile(*db());
    profile.prepare(QStringLiteral("INSERT INTO users_profile(id,name,phone) VALUES(?,?,?) "
                                   "ON DUPLICATE KEY UPDATE name=VALUES(name),phone=VALUES(phone)"));
    profile.addBindValue(worker.id);
    profile.addBindValue(worker.name);
    profile.addBindValue(worker.phone);
    if (!profile.exec()) return failure(profile.lastError().text());
    QSqlQuery row(*db());
    row.prepare(QStringLiteral("INSERT INTO workers(user_id,employee_no,is_super_admin) VALUES(?,?,?) "
                               "ON DUPLICATE KEY UPDATE employee_no=VALUES(employee_no),"
                               "is_super_admin=VALUES(is_super_admin)"));
    row.addBindValue(worker.id);
    row.addBindValue(worker.employeeNo);
    row.addBindValue(worker.isSuperAdmin);
    if (!row.exec()) return failure(row.lastError().text());
    QSqlQuery clearRole(*db());
    clearRole.prepare(QStringLiteral("DELETE FROM user_roles WHERE user_id=?"));
    clearRole.addBindValue(worker.id);
    if (!clearRole.exec()) return failure(clearRole.lastError().text());
    QSqlQuery role(*db());
    role.prepare(QStringLiteral("INSERT INTO user_roles(user_id,role_code) VALUES(?,?)"));
    role.addBindValue(worker.id);
    role.addBindValue(roleCode(worker.role));
    if (!role.exec()) return failure(role.lastError().text());
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

OperationResult MySqlUserRepository::setWorkerEnabled(int id, bool enabled)
{
    Worker worker;
    bool found = false;
    if (const auto loaded = findWorkerById(id, worker, found); !loaded.ok) return loaded;
    if (!found) return failure(QStringLiteral("馆员不存在。"), ErrorCode::NotFound);
    const auto expected = worker;
    worker.enabled = enabled;
    return saveWorker(worker, false, &expected);
}

OperationResult MySqlUserRepository::recordWorkerLogin(int id, const QDate &date)
{
    if (const auto ready = checkReady(); !ready.ok) return ready;
    QString error;
    DatabaseTransaction transaction(*db());
    if (!transaction.started() || !lockCoreRevision(error)) return failure(error);
    QSqlQuery update(*db());
    update.prepare(QStringLiteral("UPDATE users SET last_login=? WHERE id=? AND EXISTS "
                                  "(SELECT 1 FROM workers WHERE workers.user_id=users.id)"));
    update.addBindValue(QDateTime(date, QTime(kLoginTimeHour, 0)));
    update.addBindValue(id);
    if (!update.exec()) return failure(update.lastError().text());
    if (update.numRowsAffected() == 0) {
        QSqlQuery exists(*db());
        exists.prepare(QStringLiteral("SELECT 1 FROM workers WHERE user_id=?"));
        exists.addBindValue(id);
        if (!exists.exec() || !exists.next()) return failure(QStringLiteral("馆员账号不存在。"), ErrorCode::NotFound);
    }
    if (!incrementRevision(QStringLiteral("core"), error) || !transaction.commit()) {
        return failure(error.isEmpty() ? db()->lastError().text() : error);
    }
    return OperationResult::success();
}

} // namespace Library::Infrastructure
