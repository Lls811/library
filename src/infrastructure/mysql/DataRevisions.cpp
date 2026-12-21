#include "infrastructure/mysql/DataRevisionReader.h"

#include "infrastructure/mysql/MySqlConnection.h"

#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

bool readDataRevisions(MySqlConnection &connection, DataRevisions &revisions,
                       QString &errorMessage)
{
    auto *database = connection.database();
    if (!connection.isOpen() || !database) {
        errorMessage = QStringLiteral("数据库连接未就绪，无法读取数据版本。");
        return false;
    }
    QSqlQuery query(*database);
    if (!query.exec(QStringLiteral("SELECT domain,revision FROM data_revisions"))) {
        errorMessage = query.lastError().text();
        return false;
    }
    DataRevisions loaded;
    QSet<QString> found;
    while (query.next()) {
        const auto domain = query.value(0).toString();
        const auto revision = query.value(1).toLongLong();
        found.insert(domain);
        if (domain == QLatin1String("core")) loaded.core = revision;
        else if (domain == QLatin1String("settings")) loaded.settings = revision;
        else if (domain == QLatin1String("notices")) loaded.notices = revision;
        else if (domain == QLatin1String("audit")) loaded.audit = revision;
    }
    if (!found.contains(QStringLiteral("core")) || !found.contains(QStringLiteral("settings"))
        || !found.contains(QStringLiteral("notices")) || !found.contains(QStringLiteral("audit"))) {
        errorMessage = QStringLiteral("数据版本记录不完整，无法读取数据版本。");
        return false;
    }
    revisions = loaded;
    return true;
}
