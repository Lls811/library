#ifndef LIBRARY_INFRASTRUCTURE_CONNECTIONSETTINGS_H
#define LIBRARY_INFRASTRUCTURE_CONNECTIONSETTINGS_H

// 数据库连接参数的持久化配置。
// 首次运行由 DatabaseSetupDialog 采集并保存，之后每次启动自动读取，
// 不再要求用户设置临时环境变量或经过启动脚本。
// 密码在 Windows 上用当前用户上下文的 DPAPI 加密后落盘；非 Windows 平台降级为轻量混淆。

#include <QString>

namespace Library::Infrastructure {

struct ConnectionConfig
{
    QString host = QStringLiteral("127.0.0.1");
    int port = 3306;
    QString database = QStringLiteral("library_mvp");
    QString user;
    QString password;

    // 去掉首尾空白、补回默认值；供 UI 读取前与保存前调用。
    void normalise();
    // 具备连接所需的最小信息（用户名与密码必填）。
    bool isComplete() const;
    // "host:port/database"，用于错误信息与界面展示。
    QString endpoint() const;
};

namespace ConnectionSettings {

// 读取已保存配置；无配置或密码解保护失败时返回不完整配置（user/password 为空）。
ConnectionConfig load();
// 保存配置；返回 false 时 error 携带原因。
bool save(const ConnectionConfig &config, QString *error = nullptr);
bool hasSavedConfig();
void clear();

// 配置文件绝对路径（%APPDATA%/BooksManagementSystem/Books Management System/database.ini）。
QString configFilePath();
// 面向用户的存储位置说明，用于向导提示条。
QString storageDescription();

} // namespace ConnectionSettings

} // namespace Library::Infrastructure

#endif // LIBRARY_INFRASTRUCTURE_CONNECTIONSETTINGS_H
