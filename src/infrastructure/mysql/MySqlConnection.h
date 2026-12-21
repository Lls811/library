#ifndef LIBRARY_DATABASE_MYSQLCONNECTION_H
#define LIBRARY_DATABASE_MYSQLCONNECTION_H

#include <QString>

class QSqlDatabase;

class MySqlConnection
{
public:
    MySqlConnection() = default;
    ~MySqlConnection();

    MySqlConnection(const MySqlConnection &) = delete;
    MySqlConnection &operator=(const MySqlConnection &) = delete;

    bool open();
    void close();
    bool isOpen() const;
    QSqlDatabase *database() const { return connection; }
    QString lastError() const { return errorMessage; }

private:
    QSqlDatabase *connection = nullptr;
    QString connectionName;
    QString errorMessage;
};

#endif // LIBRARY_DATABASE_MYSQLCONNECTION_H
