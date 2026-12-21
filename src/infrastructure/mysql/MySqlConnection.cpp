#include "infrastructure/mysql/MySqlConnection.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QUuid>

namespace {
constexpr auto kDefaultDatabaseName = "library_mvp";
}

MySqlConnection::~MySqlConnection()
{
    close();
}

bool MySqlConnection::open()
{
    if (isOpen()) {
        return true;
    }
    close();
    errorMessage.clear();

    if (!QSqlDatabase::isDriverAvailable("QMYSQL")) {
        errorMessage = QStringLiteral("Qt QMYSQL 驱动不可用，请检查 Qt MySQL SQL 插件。");
        return false;
    }

    const auto username = qEnvironmentVariable("LIBRARY_DB_USER");
    const auto password = qEnvironmentVariable("LIBRARY_DB_PASSWORD");
    if (username.isEmpty() || password.isEmpty()) {
        errorMessage = QStringLiteral("请设置 LIBRARY_DB_USER 和 LIBRARY_DB_PASSWORD 环境变量。");
        return false;
    }

    const auto host = qEnvironmentVariable("LIBRARY_DB_HOST", "127.0.0.1");
    bool portIsValid = false;
    const int port = qEnvironmentVariable("LIBRARY_DB_PORT", "3306").toInt(&portIsValid);
    if (!portIsValid || port < 1 || port > 65535) {
        errorMessage = QStringLiteral("LIBRARY_DB_PORT 必须是 1 到 65535 之间的端口号。");
        return false;
    }

    const auto databaseName = qEnvironmentVariable("LIBRARY_DB_NAME", kDefaultDatabaseName);
    connectionName = QStringLiteral("library_mvp_%1")
                         .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    connection = new QSqlDatabase(QSqlDatabase::addDatabase("QMYSQL", connectionName));
    connection->setHostName(host);
    connection->setPort(port);
    connection->setDatabaseName(databaseName);
    connection->setUserName(username);
    connection->setPassword(password);
    if (!connection->open()) {
        errorMessage = QStringLiteral("无法连接 MySQL（%1:%2/%3）：%4")
                           .arg(host).arg(port).arg(databaseName, connection->lastError().text());
        close();
        return false;
    }
    return true;
}

void MySqlConnection::close()
{
    if (!connection) {
        return;
    }
    connection->close();
    delete connection;
    connection = nullptr;
    QSqlDatabase::removeDatabase(connectionName);
    connectionName.clear();
}

bool MySqlConnection::isOpen() const
{
    return connection && connection->isOpen();
}
