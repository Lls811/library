#include "common/DataRevisions.h"
#include "infrastructure/ApplicationServices.h"
#include "infrastructure/mysql/DatabaseRevisionWatcher.h"
#include "infrastructure/mysql/DataRevisionReader.h"
#include "presentation/mainwindow/mainwindow.h"

#include <QApplication>
#include <QLocale>
#include <QThread>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "BooksManagementSystem_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }

    Library::Infrastructure::ApplicationServices container;
    Library::OperationResult startup = container.initialize();
    DataRevisions initialRevisions;
    QString revisionError;
    if (startup.ok && !readDataRevisions(container.connection, initialRevisions, revisionError)) {
        startup = Library::OperationResult::failure(revisionError, Library::ErrorCode::Persistence);
    }

    MainWindow w(container.registry(), startup, initialRevisions, revisionError);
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
