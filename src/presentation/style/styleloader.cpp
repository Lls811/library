#include "presentation/style/styleloader.h"

#include <QApplication>
#include <QFile>
#include <QTextStream>

namespace Library::Presentation::Style {
namespace {

const char *const kStyleFiles[] = {
    ":/style/main.qss",
    ":/style/navigation.qss",
    ":/style/toolbar.qss",
    ":/style/forms.qss",
    ":/style/table.qss",
    ":/style/widgets.qss",
    ":/style/dialogs.qss",
    ":/style/dashboard.qss",
    ":/style/charts.qss",
    ":/style/databasesetup.qss",
    ":/style/login.qss"
};

} // namespace

QString loadStyleSheet()
{
    QString sheet;
    sheet.reserve(24 * 1024);
    for (const char *path : kStyleFiles) {
        QFile file(QString::fromLatin1(path));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        QTextStream stream(&file);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        stream.setEncoding(QStringConverter::Utf8);
#else
        stream.setCodec("UTF-8");
#endif
        sheet.append(QStringLiteral("/* ---- %1 ---- */\n").arg(QString::fromLatin1(path)));
        sheet.append(stream.readAll());
        sheet.append(QLatin1Char('\n'));
    }
    return sheet;
}

void applyGlobalStyle(QApplication *app)
{
    if (!app) app = qobject_cast<QApplication *>(QApplication::instance());
    if (!app) return;
    const QString sheet = loadStyleSheet();
    if (!sheet.isEmpty()) app->setStyleSheet(sheet);
}

} // namespace Library::Presentation::Style
