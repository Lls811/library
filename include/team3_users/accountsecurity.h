#ifndef LIBRARY_TEAM3_USERS_ACCOUNTSECURITY_H
#define LIBRARY_TEAM3_USERS_ACCOUNTSECURITY_H

#include <QByteArray>
#include <QString>

namespace Library::Team3 {

class AccountSecurity
{
public:
    static QByteArray createSalt();
    static QByteArray hashPassword(const QString &password, const QByteArray &salt);
    static bool verifyPassword(const QString &password, const QByteArray &salt,
                               const QByteArray &expectedHash);
    static bool validPassword(const QString &password);
};

}

#endif
