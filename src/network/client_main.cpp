#include "network/ClientStartup.h"
#include "presentation/style/styleloader.h"
#include <QApplication>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Q_INIT_RESOURCE(style);
    app.setOrganizationName("BooksManagementSystem");
    app.setApplicationName("LibraryClient");
    Library::Presentation::Style::applyGlobalStyle(&app);
    return runRemoteClient(app);
}
