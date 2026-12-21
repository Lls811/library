#include "presentation/mainwindow/mainwindow.h"

#include <QStatusBar>

void MainWindow::refreshBooks()
{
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
