#include "presentation/mainwindow/mainwindow.h"

#include <QListWidget>
#include <QStackedWidget>
#include <QStatusBar>

void MainWindow::refreshLoans()
{
    // 借阅记录的展示与借还逻辑都在 BorrowPage / LoanApplicationService 里；
    // 这里只负责在登录、读者资料变化等场景下刷新借阅页和首页概览。
    if (borrowPage && appContext.session().role != Library::WorkerRole::Administrator) {
        borrowPage->refresh();
    }
    refreshDashboard();
}

void MainWindow::borrowFromDetail(int bookId)
{
    if (!borrowPage || !dataLoaded) {
        return;
    }
    const auto session = appContext.session();
    if (session.role != Library::WorkerRole::Reader) {
        // 馆员/管理员不代办借阅，切到借阅管理页查看记录并发送到期提醒。
        if (navigation && navigation->item(5) && !navigation->item(5)->isHidden()) {
            navigation->setCurrentRow(5);
            mainContent->setCurrentWidget(mainPages.at(1));
        }
        statusBar()->showMessage(
            QStringLiteral("馆员端不代办借还；已切换到借阅管理页，可发送图书借阅到期提醒。"), 8000);
        return;
    }

    // BorrowPage::borrow 成功后会发出 loansChanged / reservationsChanged，
    // 由 MainWindow 统一刷新图书、借阅页、首页和通知；失败则原样提示。
    // 成功时 loansChanged/reservationsChanged 会刷新图书、首页、通知与借阅页，
    // BorrowPage::borrow 自身也会在重置筛选后重查所有表格，无需再重复刷新。
    const auto result = borrowPage->borrow(session.userId, bookId);
    if (!result.ok) {
        error(result.message);
    }
}

void MainWindow::sendDueReminder()
{
    const auto session = appContext.session();
    Library::NotificationSnapshot snapshot;
    const auto loaded = services.notificationService.load(session, snapshot);
    if (!loaded.ok) {
        statusBar()->showMessage(QStringLiteral("到期提醒发送失败：") + loaded.message, 8000);
        return;
    }
    int count = 0;
    const auto result = services.noticeService.sendDueReminder(
        session, snapshot.dueSoonLoans, snapshot.overdueLoans, count);
    statusBar()->showMessage(result.message, 6000);
    showToast(result.message);
    if (!result.ok || count == 0) {
        return;
    }
    // 公告发布后通知中心与首页徽标需要立即看到新提醒。
    refreshNotifications();
    audit(QStringLiteral("发送到期提醒"),
          QStringLiteral("覆盖 %1 条即将到期/逾期借阅").arg(count));
}

void MainWindow::reserveFromDetail(int bookId)
{
    if (!borrowPage || !dataLoaded) {
        return;
    }
    const auto session = appContext.session();
    if (session.role != Library::WorkerRole::Reader) {
        if (navigation && navigation->item(5) && !navigation->item(5)->isHidden()) {
            navigation->setCurrentRow(5);
            mainContent->setCurrentWidget(mainPages.at(1));
        }
        statusBar()->showMessage(QStringLiteral("请在借阅管理页选择读者后办理预约。"), 8000);
        return;
    }
    // 预约只影响预约队列与通知：reserve() 内部已刷新表格并发出 reservationsChanged。
    const auto result = borrowPage->reserve(session.userId, bookId);
    if (!result.ok) {
        error(result.message);
    }
}

void MainWindow::showBookLoans(int bookId)
{
    const auto session = appContext.session();
    if (!services.authService.canManageBooks(session) || !borrowPage || !navigation) {
        return;
    }
    navigation->setCurrentRow(5);
    borrowPage->showBookLoans(bookId);
}

void MainWindow::editBookFromDetail(int bookId)
{
    const auto session = appContext.session();
    if (!services.authService.canManageBooks(session) || !bookManagementPage || !navigation) {
        return;
    }
    navigation->setCurrentRow(3);
    bookManagementPage->editBookById(bookId);
}
