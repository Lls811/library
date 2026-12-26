#include "infrastructure/mysql/MySqlConnection.h"

#include "infrastructure/config/ConnectionSettings.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QUuid>

namespace {
constexpr auto kDefaultDatabaseName = "library_mvp";

QString newConnectionName()
{
    return QStringLiteral("library_mvp_%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
}

} // namespace

MySqlConnection::~MySqlConnection()
{
    close();
}

bool MySqlConnection::open()
{
    using Library::Infrastructure::ConnectionConfig;
    namespace Cs = Library::Infrastructure::ConnectionSettings;

    // LIBRARY_DB_SOURCE=env 允许高级用户临时用环境变量覆盖已保存的配置。
    const bool forceEnvironment = qEnvironmentVariable("LIBRARY_DB_SOURCE") == QStringLiteral("env");
    if (!forceEnvironment) {
        const ConnectionConfig saved = Cs::load();
        if (saved.isComplete()) {
            return open(saved);
        }
    }

    // 兼容旧部署方式与 mysql_connection_test：无保存配置时回退环境变量。
    const auto username = qEnvironmentVariable("LIBRARY_DB_USER");
    const auto password = qEnvironmentVariable("LIBRARY_DB_PASSWORD");
    if (username.isEmpty() || password.isEmpty()) {
        errorMessage = QStringLiteral(
            "尚未配置数据库连接。请在首次运行向导中填写，或设置 LIBRARY_DB_USER 与 "
            "LIBRARY_DB_PASSWORD 环境变量。");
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
    return openImpl(host, port, databaseName, username, password);
}

bool MySqlConnection::open(const Library::Infrastructure::ConnectionConfig &config)
{
    if (!config.isComplete()) {
        errorMessage = QStringLiteral("数据库连接参数不完整，请重新配置。");
        return false;
    }
    return openImpl(config.host, config.port, config.database, config.user, config.password);
}

bool MySqlConnection::openImpl(const QString &host, int port, const QString &databaseName,
                               const QString &username, const QString &password)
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
    if (port < 1 || port > 65535) {
        errorMessage = QStringLiteral("端口必须是 1 到 65535 之间的数值。");
        return false;
    }

    connectionName = newConnectionName();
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

bool MySqlConnection::testConnection(const Library::Infrastructure::ConnectionConfig &config,
                                     QString *errorMessage)
{
    using Library::Infrastructure::ConnectionConfig;
    const auto fail = [errorMessage](const QString &text) {
        if (errorMessage) *errorMessage = text;
        return false;
    };
    ConnectionConfig cfg = config;
    cfg.normalise();
    if (!cfg.isComplete()) {
        return fail(QStringLiteral("连接参数不完整：请填写主机、端口、数据库名、用户名和密码。"));
    }
    if (!QSqlDatabase::isDriverAvailable("QMYSQL")) {
        return fail(QStringLiteral("Qt QMYSQL 驱动不可用，请检查 Qt MySQL SQL 插件。"));
    }

    const QString name = newConnectionName();
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QMYSQL", name);
        db.setHostName(cfg.host);
        db.setPort(cfg.port);
        db.setDatabaseName(cfg.database);
        db.setUserName(cfg.user);
        db.setPassword(cfg.password);
        if (!db.open()) {
            const QString text = QStringLiteral("无法连接 MySQL（%1）：%2")
                                     .arg(cfg.endpoint(), db.lastError().text());
            db.close();
            QSqlDatabase::removeDatabase(name);
            return fail(text);
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    if (errorMessage) errorMessage->clear();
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
