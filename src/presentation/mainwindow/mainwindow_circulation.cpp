#include "presentation/mainwindow/mainwindow.h"

void MainWindow::refreshLoans()
{
    // 借阅记录的展示与借还逻辑都在 BorrowPage / LoanApplicationService 里；
    // 这里只负责在登录、读者资料变化等场景下刷新借阅页和首页概览。
    if (borrowPage) {
        borrowPage->refresh();
    }
    refreshDashboard();
}
