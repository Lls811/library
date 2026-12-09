#include "include/team3_users/accountsecurity.h"

#include <QCryptographicHash>
#include <QRandomGenerator>

namespace Library::Team3 {
namespace {

QByteArray hmacSha256(QByteArray key, const QByteArray &message)
{
    constexpr int blockSize = 64;
    if (key.size() > blockSize) {
        key = QCryptographicHash::hash(key, QCryptographicHash::Sha256);
    }
    if (key.size() < blockSize) {
        key.append(QByteArray(blockSize - key.size(), char(0)));
    }

    QByteArray innerPad(blockSize, char(0x36));
    QByteArray outerPad(blockSize, char(0x5c));
    for (int i = 0; i < blockSize; ++i) {
        innerPad[i] = char(static_cast<unsigned char>(innerPad.at(i))
                           ^ static_cast<unsigned char>(key.at(i)));
        outerPad[i] = char(static_cast<unsigned char>(outerPad.at(i))
                           ^ static_cast<unsigned char>(key.at(i)));
    }

    const auto inner = QCryptographicHash::hash(innerPad + message,
                                                 QCryptographicHash::Sha256);
    return QCryptographicHash::hash(outerPad + inner, QCryptographicHash::Sha256);
}

QByteArray deriveKey(const QString &password, const QByteArray &salt)
{
    constexpr int iterations = 120000;
    const auto key = password.toUtf8();
    QByteArray blockIndex(4, char(0));
    blockIndex[3] = 1;
    auto block = hmacSha256(key, salt + blockIndex);
    auto result = block;

    for (int i = 1; i < iterations; ++i) {
        block = hmacSha256(key, block);
        for (int byte = 0; byte < result.size(); ++byte) {
            result[byte] = char(static_cast<unsigned char>(result.at(byte))
                                ^ static_cast<unsigned char>(block.at(byte)));
        }
    }
    return result;
}

}

QByteArray AccountSecurity::createSalt()
{
    QByteArray salt;
    for (int i = 0; i < 4; ++i) {
        const quint32 value = QRandomGenerator::system()->generate();
        salt.append(reinterpret_cast<const char *>(&value), sizeof(value));
    }
    return salt;
}

QByteArray AccountSecurity::hashPassword(const QString &password, const QByteArray &salt)
{
    return deriveKey(password, salt);
}

bool AccountSecurity::verifyPassword(const QString &password, const QByteArray &salt,
                                    const QByteArray &expectedHash)
{
    const auto actualHash = hashPassword(password, salt);
    if (actualHash.size() != expectedHash.size()) {
        return false;
    }

    unsigned char difference = 0;
    for (int i = 0; i < actualHash.size(); ++i) {
        difference |= static_cast<unsigned char>(actualHash.at(i))
                      ^ static_cast<unsigned char>(expectedHash.at(i));
    }
    return difference == 0;
}

bool AccountSecurity::validPassword(const QString &password)
{
    return password.size() >= 5;
}

}
