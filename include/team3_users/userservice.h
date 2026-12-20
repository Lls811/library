#ifndef LIBRARY_TEAM3_USERS_USERSERVICE_H
#define LIBRARY_TEAM3_USERS_USERSERVICE_H

#include "../common/library_api.h"

class LibraryDatabase;

namespace Library::Team3 {

class UserService final : public IUserService
{
public:
    UserService(QList<Reader> &readers, const QList<Worker> &workers);

    QList<Reader> searchReaders(const QString &keyword = {}) const override;
    OperationResult saveReader(const Reader &reader) override;
    OperationResult setReaderEnabled(int readerId, bool enabled) override;
    OperationResult setReaderBlacklisted(int readerId, bool blacklisted) override;
    OperationResult changeReaderPassword(int readerId, const QString &password) override;
    OperationResult recordReaderLogin(int readerId, const QDateTime &dateTime) override;
    OperationResult createReader(Reader reader, const QString &password);
    void setDatabase(LibraryDatabase *database) { this->database = database; }

private:
    OperationResult persist(const Reader &reader, bool isNew = false,
                            const Reader *expected = nullptr);

    QList<Reader> &readers;
    const QList<Worker> &workers;
    LibraryDatabase *database = nullptr;
};

}

#endif
