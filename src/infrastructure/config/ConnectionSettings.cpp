#include "infrastructure/config/ConnectionSettings.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

namespace Library::Infrastructure {
namespace {

constexpr int kConfigVersion = 1;
const char *const kGroup = "Database";
const char *const kOrganization = "BooksManagementSystem";
const char *const kApplication = "Books Management System";

void ensureAppIdentity()
{
    if (QCoreApplication::organizationName().isEmpty()) {
        QCoreApplication::setOrganizationName(QString::fromLatin1(kOrganization));
    }
    if (QCoreApplication::applicationName().isEmpty()) {
        QCoreApplication::setApplicationName(QString::fromLatin1(kApplication));
    }
}

// 非 Windows 平台的降级方案：仅防止明文直接出现在配置文件中，不提供密码学强度。
QByteArray obfuscate(const QByteArray &plain)
{
    static const char key[] = "BooksManagementSystem.LocalDbConfig.v1";
    QByteArray out = plain;
    const int keyLength = static_cast<int>(sizeof(key) - 1);
    for (int i = 0; i < out.size(); ++i) {
        out[i] = char(out.at(i) ^ key[i % keyLength]);
    }
    return out;
}

QString protectPassword(const QString &plain, bool *ok)
{
    *ok = false;
    if (plain.isEmpty()) {
        *ok = true;
        return {};
    }
    const QByteArray bytes = plain.toUtf8();
#ifdef Q_OS_WIN
    DATA_BLOB input;
    input.cbData = static_cast<DWORD>(bytes.size());
    input.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(bytes.constData()));
    DATA_BLOB output;
    output.cbData = 0;
    output.pbData = nullptr;
    if (!CryptProtectData(&input, L"BooksManagementSystem.DatabasePassword", nullptr,
                          nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return {};
    }
    const QByteArray blob(reinterpret_cast<const char *>(output.pbData),
                          static_cast<int>(output.cbData));
    LocalFree(output.pbData);
    *ok = true;
    return QString::fromLatin1(blob.toBase64());
#else
    *ok = true;
    return QString::fromLatin1(obfuscate(bytes).toBase64());
#endif
}

QString unprotectPassword(const QString &encoded, bool *ok)
{
    *ok = false;
    if (encoded.isEmpty()) {
        *ok = true;
        return {};
    }
    const QByteArray blob = QByteArray::fromBase64(encoded.toLatin1());
    if (blob.isEmpty()) {
        return {};
    }
#ifdef Q_OS_WIN
    DATA_BLOB input;
    input.cbData = static_cast<DWORD>(blob.size());
    input.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(blob.constData()));
    DATA_BLOB output;
    output.cbData = 0;
    output.pbData = nullptr;
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return {};
    }
    const QByteArray plain(reinterpret_cast<const char *>(output.pbData),
                           static_cast<int>(output.cbData));
    LocalFree(output.pbData);
    *ok = true;
    return QString::fromUtf8(plain);
#else
    *ok = true;
    return QString::fromUtf8(obfuscate(blob));
#endif
}

} // namespace

void ConnectionConfig::normalise()
{
    host = host.trimmed();
    database = database.trimmed();
    user = user.trimmed();
    if (host.isEmpty()) host = QStringLiteral("127.0.0.1");
    if (database.isEmpty()) database = QStringLiteral("library_mvp");
    if (port < 1 || port > 65535) port = 3306;
}

bool ConnectionConfig::isComplete() const
{
    return !host.isEmpty() && port >= 1 && port <= 65535
           && !database.isEmpty() && !user.isEmpty() && !password.isEmpty();
}

QString ConnectionConfig::endpoint() const
{
    return QStringLiteral("%1:%2/%3").arg(host).arg(port).arg(database);
}

QString ConnectionSettings::configFilePath()
{
    ensureAppIdentity();
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (directory.isEmpty()) {
        return QStringLiteral("database.ini");
    }
    return QDir(directory).filePath(QStringLiteral("database.ini"));
}

QString ConnectionSettings::storageDescription()
{
    return configFilePath();
}

ConnectionConfig ConnectionSettings::load()
{
    ConnectionConfig config;
    const QString path = configFilePath();
    if (!QFileInfo::exists(path)) {
        return config;
    }
    QSettings settings(path, QSettings::IniFormat);
    settings.beginGroup(QString::fromLatin1(kGroup));
    if (!settings.contains(QStringLiteral("user"))) {
        settings.endGroup();
        return config;
    }
    config.host = settings.value(QStringLiteral("host"), config.host).toString();
    config.port = settings.value(QStringLiteral("port"), config.port).toInt();
    config.database = settings.value(QStringLiteral("database"), config.database).toString();
    config.user = settings.value(QStringLiteral("user")).toString();
    bool passwordOk = false;
    config.password = unprotectPassword(
        settings.value(QStringLiteral("password")).toString(), &passwordOk);
    settings.endGroup();
    config.normalise();
    if (!passwordOk) {
        config.password.clear();
    }
    return config;
}

bool ConnectionSettings::save(const ConnectionConfig &value, QString *error)
{
    ConnectionConfig config = value;
    config.normalise();
    if (!config.isComplete()) {
        if (error) {
            *error = QStringLiteral("连接参数不完整：请填写主机、端口、数据库名、用户名和密码。");
        }
        return false;
    }
    bool protectedOk = false;
    const QString secret = protectPassword(config.password, &protectedOk);
    if (!protectedOk) {
        if (error) *error = QStringLiteral("无法安全保存密码，请检查系统凭据保护服务。");
        return false;
    }

    const QString path = configFilePath();
    const QString directory = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(directory)) {
        if (error) *error = QStringLiteral("无法创建配置目录：%1").arg(directory);
        return false;
    }
    QSettings settings(path, QSettings::IniFormat);
    settings.beginGroup(QString::fromLatin1(kGroup));
    settings.setValue(QStringLiteral("version"), kConfigVersion);
    settings.setValue(QStringLiteral("host"), config.host);
    settings.setValue(QStringLiteral("port"), config.port);
    settings.setValue(QStringLiteral("database"), config.database);
    settings.setValue(QStringLiteral("user"), config.user);
    settings.setValue(QStringLiteral("password"), secret);
    settings.endGroup();
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        if (error) *error = QStringLiteral("写入配置文件失败：%1").arg(path);
        return false;
    }
    // 配置含受保护凭据，尽量收紧为仅当前用户可读写。
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (error) error->clear();
    return true;
}

bool ConnectionSettings::hasSavedConfig()
{
    return load().isComplete();
}

void ConnectionSettings::clear()
{
    const QString path = configFilePath();
    if (!QFileInfo::exists(path)) {
        return;
    }
    QSettings settings(path, QSettings::IniFormat);
    settings.remove(QString::fromLatin1(kGroup));
    settings.sync();
}

} // namespace Library::Infrastructure
