#ifndef LIBRARY_PRESENTATION_BOOKDETAILPAGE_H
#define LIBRARY_PRESENTATION_BOOKDETAILPAGE_H

#include "domain/Book.h"
#include "domain/User.h"

#include <QWidget>

class QLabel;
class QPushButton;

namespace Library::Presentation {

class StatusBadge;

class BookDetailPage final : public QWidget
{
    Q_OBJECT
public:
    explicit BookDetailPage(const QList<Book> &books, QWidget *parent = nullptr);
    void setBooks(const QList<Book> &books);
    bool showBook(int bookId);
    void setBorrowAllowed(bool allowed);
    // 按登录角色切换操作区：读者显示借阅/预约，馆员显示查看借阅情况/编辑图书，管理员不显示业务按钮。
    void setActionRole(Library::WorkerRole role);
    void setReturnCategory(const QString &category);
    QString returnCategory() const { return returnCategoryValue; }

signals:
    void backRequested();
    void borrowRequested(int bookId);
    void reserveRequested(int bookId);
    void loanHistoryRequested(int bookId);
    void editBookRequested(int bookId);
    void relatedBooksRequested(const QString &keyword);

private:
    void applyActionVisibility();

    QList<Book> books;
    int currentBookId = 0;
    bool borrowAllowed = true;
    Library::WorkerRole actionRole = Library::WorkerRole::Reader;
    bool roleModeConfigured = false;
    QLabel *coverLabel = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *metadataLabel = nullptr;
    QLabel *descriptionLabel = nullptr;
    QLabel *availabilityLabel = nullptr;
    QPushButton *borrowButton = nullptr;
    QPushButton *reserveButton = nullptr;
    QPushButton *loanHistoryButton = nullptr;
    QPushButton *editBookButton = nullptr;
    QPushButton *authorBooksButton = nullptr;
    QPushButton *publisherBooksButton = nullptr;
    QLabel *breadcrumbLabel = nullptr;
    StatusBadge *availabilityBadge = nullptr;
    QString returnCategoryValue;
    QString authorSearchKeyword;
    QString publisherSearchKeyword;
};

} // namespace Library::Presentation

#endif
