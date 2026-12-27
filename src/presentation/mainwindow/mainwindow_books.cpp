#include "presentation/mainwindow/mainwindow.h"

#include <QStatusBar>

void MainWindow::loadCatalog()
{
    const auto request = ++catalogRequest;
    services.remote->catalogAsync(this, [this, request](const auto &result) {
        if (request != catalogRequest) return;
        if (!result.ok) {
            statusBar()->showMessage("图书数据刷新失败：" + result.message, 10000);
            return;
        }
        catalogPage->setBooks(result.items);
    });
}

void MainWindow::refreshBooks()
{
    if (services.remote) {
        loadCatalog();
        if (services.authService.canManageBooks(appContext.session())) {
            bookManagementPage->refresh();
            kindPage->refresh();
        }
        refreshDashboard();
        return;
    }
    const auto books = services.bookService.searchAllBooks();
    if (!books.ok) {
        statusBar()->showMessage("图书数据刷新失败：" + books.message, 10000);
    } else {
        if (catalogPage) catalogPage->setBooks(books.items);
        if (detailPage) detailPage->setBooks(books.items);
    }
    if (bookManagementPage) {
        bookManagementPage->refresh();
    }
    if (kindPage) {
        kindPage->refresh();
    }
    refreshDashboard();
}
