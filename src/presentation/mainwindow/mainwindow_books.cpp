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

void MainWindow::refreshCategorySources()
{
    // 分类注入与"图书列表是否查得出来"解耦：图书查询失败时不能连带把
    // 新增/启用的分类从目录筛选里抹掉，否则看起来就像"新增分类失效"。
    if (catalogPage) {
        const auto kinds = services.bookService.queryKinds(true);
        if (kinds.ok) {
            QStringList names;
            names.reserve(kinds.items.size());
            for (const auto &kind : kinds.items) names.append(kind.name);
            catalogPage->setCategories(names);
        } else {
            statusBar()->showMessage("分类数据刷新失败：" + kinds.message, 10000);
        }
    }
    if (bookManagementPage) {
        bookManagementPage->refreshKinds();
    }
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
    // kinds 表是分类的唯一真相；把启用但暂无图书的分类也送进目录筛选器，
    // 新增/启用分类后本客户端与其它客户端都能立即看到。
    refreshCategorySources();
    if (bookManagementPage) bookManagementPage->refresh();
    if (kindPage) kindPage->refresh();
    refreshDashboard();
}
