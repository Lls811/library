#ifndef LIBRARY_PRESENTATION_BOOKSPAGE_H
#define LIBRARY_PRESENTATION_BOOKSPAGE_H

#include "domain/Book.h"

#include <QWidget>

class QListWidget;
class QLineEdit;
class QComboBox;
class QLabel;
class QPushButton;

namespace Library::Presentation {

class BooksPage final : public QWidget
{
    Q_OBJECT
public:
    explicit BooksPage(const QList<Book> &books, QWidget *parent = nullptr);
    void setBooks(const QList<Book> &books);
    void refresh();
    void setCategoryFilter(const QString &category);
    void setSearchQuery(const QString &query);

signals:
    void bookSelected(int bookId);

private:
    QList<Book> books;
    QLineEdit *searchEdit = nullptr;
    QComboBox *categoryFilter = nullptr;
    QComboBox *availabilityFilter = nullptr;
    QListWidget *bookList = nullptr;
    QLabel *emptyState = nullptr;
    QLabel *resultSummary = nullptr;
    QPushButton *clearFiltersButton = nullptr;
    bool listMode = false;
};

} // namespace Library::Presentation

#endif
