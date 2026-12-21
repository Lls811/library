#ifndef LIBRARY_DATABASE_MIGRATIONMANAGER_H
#define LIBRARY_DATABASE_MIGRATIONMANAGER_H

class QSqlDatabase;
class QString;

class MigrationManager
{
public:
    bool migrate(QSqlDatabase &database, QString &errorMessage) const;
};

#endif // LIBRARY_DATABASE_MIGRATIONMANAGER_H
