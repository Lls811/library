#ifndef LIBRARY_DOMAIN_ACCOUNTSECURITY_H
#define LIBRARY_DOMAIN_ACCOUNTSECURITY_H

#include <QByteArray>
#include <QString>

namespace Library::Domain {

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
