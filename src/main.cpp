#include "common/DataRevisions.h"
#include "network/ClientStartup.h"
#include "infrastructure/ApplicationServices.h"
#include "infrastructure/config/ConnectionSettings.h"
#include "infrastructure/mysql/DatabaseRevisionWatcher.h"
#include "infrastructure/mysql/DataRevisionReader.h"
#include "infrastructure/mysql/MySqlConnection.h"
#include "presentation/dialogs/databasesetupdialog.h"
#include "presentation/mainwindow/mainwindow.h"
#include "presentation/style/styleloader.h"

#include <QApplication>
#include <QCoreApplication>
#include <QLocale>
#include <QThread>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    Q_INIT_RESOURCE(style);
    // 配置目录的稳定标识：%APPDATA%/BooksManagementSystem/Books Management System。
    QCoreApplication::setOrganizationName(QStringLiteral("BooksManagementSystem"));
    QCoreApplication::setApplicationName(QStringLiteral("Books Management System"));
    // 全站唯一一套设计令牌：style/*.qss 经 style.qrc 打包后统一加载。
    Library::Presentation::Style::applyGlobalStyle(&a);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "BooksManagementSystem_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }

    const auto args = a.arguments();
    const int mode = args.indexOf("--mode");
    if ((mode >= 0 && args.value(mode + 1) == "remote") || args.contains("--server"))
        return runRemoteClient(a);

    // 首次运行采集连接参数并保存；此后每次启动自动读取，无需环境变量或启动脚本。
    // 已保存配置失效（如 MySQL 未启动、密码变更）时弹出向导让用户修正。
    namespace ConnectionSettings = Library::Infrastructure::ConnectionSettings;
    using Library::Presentation::DatabaseSetupDialog;
    const auto savedConnection = ConnectionSettings::load();
    if (!savedConnection.isComplete()) {
        DatabaseSetupDialog setup(savedConnection, true);
        setup.exec();
    } else {
        QString connectionError;
        if (!MySqlConnection::testConnection(savedConnection, &connectionError)) {
            DatabaseSetupDialog setup(savedConnection, false,
                QStringLiteral("已保存的数据库连接不可用：%1").arg(connectionError));
            setup.exec();
        }
    }
    // 用户取消向导时按原有流程继续，由 initialize() 给出明确的连接错误提示。

    Library::Infrastructure::ApplicationServices container;
    Library::OperationResult startup = container.initialize();
    DataRevisions initialRevisions;
    QString revisionError;
    if (startup.ok && !readDataRevisions(container.connection, initialRevisions, revisionError)) {
        startup = Library::OperationResult::failure(revisionError, Library::ErrorCode::Persistence);
    }

    MainWindow w(container.registry(), startup, initialRevisions, revisionError);
    w.configureDatabase = [&w] { return DatabaseSetupDialog::configure(&w); };
    QThread syncThread;
    DatabaseRevisionWatcher *watcher = nullptr;
    if (startup.ok && revisionError.isEmpty()) {
        watcher = new DatabaseRevisionWatcher;
        watcher->moveToThread(&syncThread);
        QObject::connect(&syncThread, &QThread::started, watcher,
                         &DatabaseRevisionWatcher::start);
        QObject::connect(watcher, &DatabaseRevisionWatcher::revisionsChanged,
                         &w, &MainWindow::syncRemoteChanges);
        QObject::connect(watcher, &DatabaseRevisionWatcher::errorOccurred,
                         &w, &MainWindow::handleSyncError);
        QObject::connect(watcher, &DatabaseRevisionWatcher::recovered,
                         &w, &MainWindow::handleSyncRecovered);
        QObject::connect(&syncThread, &QThread::finished, watcher, &QObject::deleteLater);
        syncThread.start();
    }

    w.show();
    const int result = QApplication::exec();
    if (syncThread.isRunning()) {
        syncThread.quit();
        syncThread.wait();
    }
    return result;
}
