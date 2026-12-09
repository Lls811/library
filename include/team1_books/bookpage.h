#ifndef LIBRARY_TEAM1_BOOKPAGE_H
#define LIBRARY_TEAM1_BOOKPAGE_H

// 队员 1：图书管理页面。
// 页面只负责界面展示和用户交互，所有业务校验都交给 BookService / KindService。
// 队长在 mainwindow.cpp 中通过 tabs->addTab(new BookPage(bookService, kindService), "图书管理") 集成。

#include "bookservice.h"

#include <QWidget>
#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace Library::Team1 {

class BookPage : public QWidget
{
    Q_OBJECT

public:
    BookPage(BookService &bookService, KindService &kindService, QWidget *parent = nullptr);

    // 读者端只读：隐藏新增、编辑、下架、删除等写操作。
    void setManagementEnabled(bool enabled);

    // 由队长注入“是否存在未归还借阅”的判断，删除图书前调用；
    // 不注入时只依赖 BookService 的库存检查。
    void setActiveLoanChecker(std::function<bool(int bookId)> checker);

    int selectedBookId() const;

public slots:
    void refresh();      //按当前筛选条件刷新表格
    void refreshKinds(); //分类变化后刷新筛选下拉框
    void focusBook(int bookId);

signals:
    void booksChanged();              //图书数据被修改，队长需要在槽中调用 saveData()
    void statusMessage(const QString &message);

private slots:
    void applyFilter();
    void addBook();
    void editBook();
    void archiveBook();
    void restoreBook();
    void removeBook();
    void updateDetails();

private:
    bool showBookDialog(Book &book, const QString &dialogTitle);
    void fillTable(const QList<Book> &rows);
    void updateSummary();
    void showResult(const OperationResult &result);
    bool confirm(const QString &title, const QString &text);

    BookService &bookService;
    KindService &kindService;

    QLineEdit *searchEdit = nullptr;
    QComboBox *kindFilter = nullptr;
    QCheckBox *availableOnly = nullptr;
    QCheckBox *showArchived = nullptr;
    QTableWidget *table = nullptr;
    QLabel *summaryLabel = nullptr;
    QLabel *statusLabel = nullptr;

    QLabel *detailTitle = nullptr;
    QLabel *detailAuthor = nullptr;
    QLabel *detailKind = nullptr;
    QLabel *detailStock = nullptr;
    QLabel *detailState = nullptr;
    QLabel *detailKindInfo = nullptr;

    QPushButton *addButton = nullptr;
    QPushButton *editButton = nullptr;
    QPushButton *archiveButton = nullptr;
    QPushButton *restoreButton = nullptr;
    QPushButton *removeButton = nullptr;

    bool managementEnabled = true;
    std::function<bool(int)> activeLoanChecker;
};

} // namespace Library::Team1

#endif // LIBRARY_TEAM1_BOOKPAGE_H
