#include "network/ClientStartup.h"
#include "infrastructure/remote/RemoteServiceRegistry.h"
#include "presentation/mainwindow/mainwindow.h"
#include <QApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>

using Library::Infrastructure::RemoteServiceRegistry;

int runRemoteClient(QApplication &app)
{
    const auto args = app.arguments();
    const auto index = args.indexOf("--server");
    QString address = index >= 0 ? args.value(index + 1) : qEnvironmentVariable("LIBRARY_SERVER_URL");
    if (address.isEmpty()) {
        QSettings config;
        bool accepted;
        address = QInputDialog::getText(nullptr, "连接图书管理服务器",
                    "服务器地址，例如 http://192.168.1.100:8080\nHTTP 明文传输，请仅在可信内网使用。", QLineEdit::Normal,
                    config.value("serverUrl", "http://127.0.0.1:8080").toString(), &accepted).trimmed();
        if (!accepted) return 0;
        if (RemoteServiceRegistry::validEndpoint(address)) config.setValue("serverUrl", address);
    }
    if (!RemoteServiceRegistry::validEndpoint(address)) {
        QMessageBox::warning(nullptr, "服务器地址无效", "请输入完整的服务器地址，例如 http://192.168.1.100:8080。");
        return 2;
    }

    int result;
    do {
        // Recreate the entire window on logout, including hidden management pages.
        RemoteServiceRegistry remote(address);
        MainWindow window(remote.registry(), Library::OperationResult::success(), {}, {});
        window.statusBar()->showMessage("服务器 · " + address);
        QTimer timer;
        timer.setSingleShot(true);
        int delay = 2000;
        QObject::connect(&timer, &QTimer::timeout, &window, [&] {
            if (!remote.loggedIn() || remote.busy()) {
                timer.start(1000);
                return;
            }
            remote.poll(&window, [&](Library::OperationResult op, DataRevisions revisions) {
                if (remote.busy()) {
                    timer.start(500);
                    return;
                }
                if (op.code == Library::ErrorCode::Unauthenticated) {
                    window.expireSession();
                    return;
                }
                if (!op.ok) {
                    window.handleSyncError(op.message);
                    delay = qMin(delay * 2, 30000);
                } else {
                    if (delay > 2000) window.handleSyncRecovered();
                    delay = 2000;
                    window.syncRemoteChanges(revisions.core, revisions.settings, revisions.notices, revisions.audit);
                }
                timer.start(delay);
            });
        });
        timer.start(2000);
        window.show();
        result = app.exec();
    } while (result == MainWindow::RestartLogin);
    return result;
}
