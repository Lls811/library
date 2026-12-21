#ifndef LIBRARY_DATABASE_DATABASETRANSACTION_H
#define LIBRARY_DATABASE_DATABASETRANSACTION_H

#include <QSqlDatabase>

class DatabaseTransaction
{
public:
    explicit DatabaseTransaction(QSqlDatabase &database)
        : database(database), active(database.transaction())
    {
    }

    ~DatabaseTransaction()
    {
        if (active) {
            database.rollback();
        }
    }

    bool started() const { return active; }

    bool commit()
    {
        if (!active || !database.commit()) {
            return false;
        }
        active = false;
        return true;
    }

private:
    QSqlDatabase &database;
    bool active = false;
};

#endif // LIBRARY_DATABASE_DATABASETRANSACTION_H
