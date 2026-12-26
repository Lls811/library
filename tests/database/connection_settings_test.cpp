#include <QtTest>

#include "infrastructure/config/ConnectionSettings.h"

#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>

using Library::Infrastructure::ConnectionConfig;
namespace ConnectionSettings = Library::Infrastructure::ConnectionSettings;

class ConnectionSettingsTest : public QObject
{
    Q_OBJECT

private:
    ConnectionConfig sample() const
    {
        ConnectionConfig config;
        config.host = QStringLiteral("192.168.1.20");
        config.port = 3307;
        config.database = QStringLiteral("library_test");
        config.user = QStringLiteral("library_app");
        config.password = QStringLiteral("P@ssw0rd-中文-!42");
        return config;
    }

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName(QStringLiteral("BooksManagementSystem"));
        QCoreApplication::setApplicationName(QStringLiteral("Books Management System"));
        ConnectionSettings::clear();
    }

    void cleanupTestCase() { ConnectionSettings::clear(); }

    void cleanup() { ConnectionSettings::clear(); }

    void defaultsAreIncomplete()
    {
        const ConnectionConfig config = ConnectionSettings::load();
        QVERIFY(!config.isComplete());
        QCOMPARE(config.host, QStringLiteral("127.0.0.1"));
        QCOMPARE(config.port, 3306);
        QCOMPARE(config.database, QStringLiteral("library_mvp"));
        QVERIFY(!ConnectionSettings::hasSavedConfig());
    }

    void normaliseFillsDefaultsAndTrims()
    {
        ConnectionConfig config;
        config.host = QStringLiteral("  ");
        config.port = 99999;
        config.database = QString();
        config.user = QStringLiteral("  alice  ");
        config.normalise();
        QCOMPARE(config.host, QStringLiteral("127.0.0.1"));
        QCOMPARE(config.port, 3306);
        QCOMPARE(config.database, QStringLiteral("library_mvp"));
        QCOMPARE(config.user, QStringLiteral("alice"));
        QCOMPARE(config.endpoint(), QStringLiteral("127.0.0.1:3306/library_mvp"));
    }

    void saveAndLoadRoundTrip()
    {
        QString error;
        QVERIFY2(ConnectionSettings::save(sample(), &error), qPrintable(error));
        QVERIFY(ConnectionSettings::hasSavedConfig());
        const ConnectionConfig loaded = ConnectionSettings::load();
        QVERIFY(loaded.isComplete());
        QCOMPARE(loaded.host, QStringLiteral("192.168.1.20"));
        QCOMPARE(loaded.port, 3307);
        QCOMPARE(loaded.database, QStringLiteral("library_test"));
        QCOMPARE(loaded.user, QStringLiteral("library_app"));
        QCOMPARE(loaded.password, QStringLiteral("P@ssw0rd-中文-!42"));
        QCOMPARE(loaded.endpoint(), QStringLiteral("192.168.1.20:3307/library_test"));
    }

    void passwordIsNeverStoredInPlainText()
    {
        QVERIFY(ConnectionSettings::save(sample()));
        QFile file(ConnectionSettings::configFilePath());
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.errorString()));
        const QString content = QString::fromUtf8(file.readAll());
        QVERIFY(!content.contains(QStringLiteral("P@ssw0rd")));
        QVERIFY(content.contains(QStringLiteral("password=")));
        QVERIFY(content.contains(QStringLiteral("user=library_app")));
    }

    void incompleteConfigIsRejected()
    {
        ConnectionConfig config = sample();
        config.password.clear();
        QString error;
        QVERIFY(!ConnectionSettings::save(config, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!ConnectionSettings::hasSavedConfig());
    }

    void overwriteAndClear()
    {
        QVERIFY(ConnectionSettings::save(sample()));
        ConnectionConfig changed = sample();
        changed.host = QStringLiteral("localhost");
        changed.port = 3306;
        changed.password = QStringLiteral("another-secret");
        QVERIFY(ConnectionSettings::save(changed));
        QCOMPARE(ConnectionSettings::load().host, QStringLiteral("localhost"));
        QCOMPARE(ConnectionSettings::load().password, QStringLiteral("another-secret"));
        ConnectionSettings::clear();
        QVERIFY(!ConnectionSettings::hasSavedConfig());
        QVERIFY(!ConnectionSettings::load().isComplete());
    }
};

QTEST_GUILESS_MAIN(ConnectionSettingsTest)
#include "connection_settings_test.moc"
