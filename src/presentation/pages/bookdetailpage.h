#ifndef LIBRARY_PRESENTATION_BOOKDETAILPAGE_H
#define LIBRARY_PRESENTATION_BOOKDETAILPAGE_H

#include "domain/Book.h"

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
    void setReturnCategory(const QString &category);
    QString returnCategory() const { return returnCategoryValue; }

signals:
    void backRequested();
    void borrowRequested(int bookId);
    void reserveRequested(int bookId);
    void relatedBooksRequested(const QString &keyword);

private:
    QList<Book> books;
    int currentBookId = 0;
    bool borrowAllowed = true;
    QLabel *coverLabel = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *metadataLabel = nullptr;
    QLabel *descriptionLabel = nullptr;
    QLabel *availabilityLabel = nullptr;
    QPushButton *borrowButton = nullptr;
    QPushButton *reserveButton = nullptr;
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
