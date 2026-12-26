#ifndef LIBRARY_DATABASE_MYSQLCONNECTION_H
#define LIBRARY_DATABASE_MYSQLCONNECTION_H

#include <QString>

class QSqlDatabase;

namespace Library::Infrastructure {
struct ConnectionConfig;
}

class MySqlConnection
{
public:
    MySqlConnection() = default;
    ~MySqlConnection();

    MySqlConnection(const MySqlConnection &) = delete;
    MySqlConnection &operator=(const MySqlConnection &) = delete;

    // 优先使用首次运行向导保存的配置；无保存配置时兼容回退到环境变量。
    bool open();
    // 使用显式传入的连接参数打开（不读写配置文件）。
    bool open(const Library::Infrastructure::ConnectionConfig &config);
    // 只做一次连接探测，供向导的「测试连接」使用，不改变本对象状态。
    static bool testConnection(const Library::Infrastructure::ConnectionConfig &config,
                               QString *errorMessage);

    void close();
    bool isOpen() const;
    QSqlDatabase *database() const { return connection; }
    QString lastError() const { return errorMessage; }

private:
    bool openImpl(const QString &host, int port, const QString &databaseName,
                  const QString &username, const QString &password);

    QSqlDatabase *connection = nullptr;
    QString connectionName;
    QString errorMessage;
};

#endif // LIBRARY_DATABASE_MYSQLCONNECTION_H
