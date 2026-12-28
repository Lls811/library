#ifndef LIBRARY_PRESENTATION_BOOKPAGE_H
#define LIBRARY_PRESENTATION_BOOKPAGE_H

// 队员 1：图书管理页面。
// 页面只负责界面展示和用户交互，所有业务校验都交给 BookApplicationService。

#include "application/contracts/PresentationContracts.h"
#include "common/Session.h"

#include <QWidget>
#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace Library::Presentation {

class BookPage : public QWidget
{
    Q_OBJECT

public:
    explicit BookPage(Application::IBookFacade &service, QWidget *parent = nullptr, bool loadOnCreate = true);

    void setSession(const Library::Session &session);

    // 读者端只读：隐藏新增、编辑、下架、删除等写操作。
    void setManagementEnabled(bool enabled);

    int selectedBookId() const;

public slots:
    void refresh();      //按当前筛选条件刷新表格
    void refreshKinds(); //分类变化后刷新筛选下拉框
    void focusBook(int bookId);
    void editBookById(int bookId); //从图书详情页跳转并直接打开指定图书的编辑表单

signals:
    void booksChanged();              //图书事务提交后刷新目录与统计页面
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

    Application::IBookFacade &bookService;
    Library::Session session;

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
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_BOOKPAGE_H
