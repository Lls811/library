#include "mainwindow.h"
#include <QDate>
#include <QLineEdit>
#include <QTableWidget>
#include <QTableWidgetItem>

Loan *MainWindow::selectedLoan()
{
    if (!loanTable || loanTable->currentRow() < 0) {
        return nullptr;
    }

    auto *readerItem = loanTable->item(loanTable->currentRow(), 0);
    auto *bookItem = loanTable->item(loanTable->currentRow(), 1);
    const int readerId = readerItem->data(Qt::UserRole).toInt();
    const int bookId = bookItem->data(Qt::UserRole).toInt();

    for (auto &loan : loans) {
        if (loan.readerId == readerId && loan.bookId == bookId && !loan.returned) {
            return &loan;
        }
    }
    return nullptr;
}

void MainWindow::refreshLoans()
{
    // 表格中的 UserRole 保存真实 ID，避免从“编号 - 名称”显示文本反向解析。
    if (!loanTable) return;
    loanTable->setRowCount(0);
    for (const auto &loan : loans) {
        if (appContext.isLoggedIn()
            && appContext.session().role == Library::WorkerRole::Reader
            && loan.readerId != appContext.session().userId) {
            continue;
        }
        const int row = loanTable->rowCount();
        loanTable->insertRow(row);

        auto *readerItem = new QTableWidgetItem(readerName(loan.readerId));
        readerItem->setData(Qt::UserRole, loan.readerId);
        auto *bookItem = new QTableWidgetItem(bookTitle(loan.bookId));
        bookItem->setData(Qt::UserRole, loan.bookId);

        loanTable->setItem(row, 0, readerItem);
        loanTable->setItem(row, 1, bookItem);
        loanTable->setItem(row, 2, new QTableWidgetItem(
            loan.borrowDate.toString("yyyy-MM-dd")));
        loanTable->setItem(row, 3, new QTableWidgetItem(
            loan.dueDate.toString("yyyy-MM-dd")));

        // 逾期状态由应还日期实时计算，不额外存储，避免状态过期。
        const auto status = loan.returned
                                ? "已归还"
                                : (loan.dueDate < QDate::currentDate()
                                       ? "已超期"
                                       : "借阅中");
        loanTable->setItem(row, 4, new QTableWidgetItem(status));
    }
    refreshDashboard();
}

void MainWindow::borrowBook()
{
    // 借书前依次校验读者、图书、库存和重复借阅，确保库存不会出现负数。
    const int readerId = borrowReader->text().toInt();
    const int bookId = borrowBookEdit->text().toInt();
    Reader *reader = nullptr;
    Book *book = nullptr;

    for (auto &item : readers) {
        if (item.id == readerId) {
            reader = &item;
            break;
        }
    }
    for (auto &item : books) {
        if (item.id == bookId) {
            book = &item;
            break;
        }
    }

    if (!reader) { error("读者不存在。"); return; }
    if (appContext.session().role == Library::WorkerRole::Reader
        && readerId != appContext.session().userId) {
        error("读者只能为本人办理借阅。");
        return;
    }
    if (!reader->enabled || reader->blacklisted) {
        error("该读者账号已停用或被列入黑名单，不能借书。");
        return;
    }
    if (!book) { error("图书不存在。"); return; }
    if (book->archived) { error("该图书已下架，不能借阅。"); return; }
    if (book->available <= 0) { error("图书暂无库存。"); return; }

    for (const auto &loan : loans) {
        if (loan.readerId == readerId && loan.bookId == bookId && !loan.returned) {
            error("该读者已借阅此书。");
            return;
        }
    }

    loans.append({readerId, bookId, QDate::currentDate(),
                  QDate::currentDate().addDays(30), {}, false});
    --book->available;
    audit(QStringLiteral("借书"), readerName(readerId) + " -> " + bookTitle(bookId));
    saveData();
    refreshBooks();
    refreshLoans();
}

void MainWindow::returnBook()
{
    // 归还通过标记记录完成，同时恢复对应图书的可借数量。
    auto *loan = selectedLoan();
    if (!loan) {
        error("请先选择借阅中的记录。");
        return;
    }

    loan->returned = true;
    loan->returnDate = QDate::currentDate();
    for (auto &book : books) {
        if (book.id == loan->bookId) {
            ++book.available;
            break;
        }
    }

    audit(QStringLiteral("还书"), readerName(loan->readerId) + " -> " + bookTitle(loan->bookId));
    saveData();
    refreshBooks();
    refreshLoans();
}
