#include "mainwindow.h"

void MainWindow::refreshBooks()
{
    if (catalogPage) {
        catalogPage->refresh();
    }
    if (bookManagementPage) {
        bookManagementPage->refresh();
    }
    if (kindPage) {
        kindPage->refresh();
    }
    refreshDashboard();
}
