#include "include/team3_users/userservice.h"

#include "include/team3_users/accountsecurity.h"
#include "include/database/librarydatabase.h"

namespace Library::Team3 {
namespace {

bool usernameAvailable(const QString &username, int exceptId,
                       const QList<Reader> &readers, const QList<Worker> &workers)
{
    for (const auto &reader : readers) {
        if (reader.id != exceptId
            && reader.username.compare(username, Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    for (const auto &worker : workers) {
        if (worker.id != exceptId
            && worker.username.compare(username, Qt::CaseInsensitive) == 0) {
            return false;
        }
    }
    return true;
}

}

UserService::UserService(QList<Reader> &readerList, const QList<Worker> &workerList)
    : readers(readerList), workers(workerList)
{
}

OperationResult UserService::persist(const Reader &reader, bool isNew,
                                     const Reader *expected)
{
    return database ? database->saveReaderAccount(reader, isNew, expected)
                    : OperationResult::success();
}

QList<Reader> UserService::searchReaders(const QString &keyword) const
{
    if (keyword.trimmed().isEmpty()) {
        return readers;
    }

    QList<Reader> result;
    for (const auto &reader : readers) {
        const auto text = QStringList{QString::number(reader.id), reader.name, reader.type,
                                      reader.phone, reader.username}.join(' ');
        if (text.contains(keyword.trimmed(), Qt::CaseInsensitive)) {
            result.append(reader);
        }
    }
    return result;
}

OperationResult UserService::saveReader(const Reader &reader)
{
    if (reader.name.trimmed().isEmpty() || reader.username.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("姓名和登录账号不能为空。"));
    }
    if (!usernameAvailable(reader.username.trimmed(), reader.id, readers, workers)) {
        return OperationResult::failure(QStringLiteral("登录账号已被使用。"));
    }

    for (auto &existing : readers) {
        if (existing.id == reader.id) {
            auto updated = reader;
            updated.name = updated.name.trimmed();
            updated.username = updated.username.trimmed();
            updated.passwordSalt = existing.passwordSalt;
            updated.passwordHash = existing.passwordHash;
            const auto saved = persist(updated, false, &existing);
            if (!saved.ok) {
                return saved;
            }
            existing = updated;
            return OperationResult::success(QStringLiteral("读者信息已更新。"));
        }
    }
    return OperationResult::failure(QStringLiteral("读者不存在。"));
}

OperationResult UserService::createReader(Reader reader, const QString &password)
{
    if (reader.id <= 0 || reader.name.trimmed().isEmpty()
        || reader.username.trimmed().isEmpty()) {
        return OperationResult::failure(QStringLiteral("读者编号、姓名和登录账号不能为空。"));
    }
    if (!AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("初始密码至少需要 5 个字符。"));
    }
    if (!usernameAvailable(reader.username.trimmed(), reader.id, readers, workers)) {
        return OperationResult::failure(QStringLiteral("登录账号已被使用。"));
    }
    for (const auto &worker : workers) {
        if (worker.id == reader.id) {
            return OperationResult::failure(QStringLiteral("用户编号已被占用。"));
        }
    }
    for (const auto &existing : readers) {
        if (existing.id == reader.id) {
            return OperationResult::failure(QStringLiteral("读者编号已存在。"));
        }
    }

    reader.name = reader.name.trimmed();
    reader.username = reader.username.trimmed();
    reader.passwordSalt = AccountSecurity::createSalt();
    reader.passwordHash = AccountSecurity::hashPassword(password, reader.passwordSalt);
    const auto saved = persist(reader, true);
    if (!saved.ok) {
        return saved;
    }
    readers.append(reader);
    return OperationResult::success(QStringLiteral("读者账号已创建。"));
}

OperationResult UserService::setReaderEnabled(int readerId, bool enabled)
{
    for (auto &reader : readers) {
        if (reader.id == readerId) {
            auto updated = reader;
            updated.enabled = enabled;
            const auto saved = persist(updated, false, &reader);
            if (!saved.ok) {
                return saved;
            }
            reader = updated;
            return OperationResult::success(enabled ? QStringLiteral("读者账号已启用。")
                                                    : QStringLiteral("读者账号已停用。"));
        }
    }
    return OperationResult::failure(QStringLiteral("读者不存在。"));
}

OperationResult UserService::setReaderBlacklisted(int readerId, bool blacklisted)
{
    for (auto &reader : readers) {
        if (reader.id == readerId) {
            auto updated = reader;
            updated.blacklisted = blacklisted;
            const auto saved = persist(updated, false, &reader);
            if (!saved.ok) {
                return saved;
            }
            reader = updated;
            return OperationResult::success(blacklisted ? QStringLiteral("读者已加入黑名单。")
                                                        : QStringLiteral("读者已移出黑名单。"));
        }
    }
    return OperationResult::failure(QStringLiteral("读者不存在。"));
}

OperationResult UserService::changeReaderPassword(int readerId, const QString &password)
{
    if (!AccountSecurity::validPassword(password)) {
        return OperationResult::failure(QStringLiteral("密码至少需要 5 个字符。"));
    }
    for (auto &reader : readers) {
        if (reader.id == readerId) {
            auto updated = reader;
            updated.passwordSalt = AccountSecurity::createSalt();
            updated.passwordHash = AccountSecurity::hashPassword(password, updated.passwordSalt);
            const auto saved = persist(updated, false, &reader);
            if (!saved.ok) {
                return saved;
            }
            reader = updated;
            return OperationResult::success(QStringLiteral("读者密码已修改。"));
        }
    }
    return OperationResult::failure(QStringLiteral("读者不存在。"));
}

OperationResult UserService::recordReaderLogin(int readerId, const QDateTime &dateTime)
{
    for (auto &reader : readers) {
        if (reader.id == readerId) {
            auto updated = reader;
            updated.lastLogin = dateTime;
            if (database) {
                const auto saved = database->recordReaderLogin(readerId, dateTime);
                if (!saved.ok) {
                    return saved;
                }
            }
            reader = updated;
            return OperationResult::success();
        }
    }
    return OperationResult::failure(QStringLiteral("读者不存在。"));
}

}
