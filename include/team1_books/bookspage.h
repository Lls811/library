#ifndef LIBRARY_TEAM1_BOOKSPAGE_H
#define LIBRARY_TEAM1_BOOKSPAGE_H

#include "../common/domain.h"

#include <QWidget>

class QListWidget;
class QLineEdit;
class QComboBox;
class QLabel;
class QPushButton;

namespace Library::Team1 {

class BooksPage final : public QWidget
{
    Q_OBJECT
public:
    explicit BooksPage(const QList<Book> &books, QWidget *parent = nullptr);
    void refresh();
    void setCategoryFilter(const QString &category);
    void setSearchQuery(const QString &query);

signals:
    void bookSelected(int bookId);

private:
    const QList<Book> &books;
    QLineEdit *searchEdit = nullptr;
    QComboBox *categoryFilter = nullptr;
    QComboBox *availabilityFilter = nullptr;
    QListWidget *bookList = nullptr;
    QLabel *emptyState = nullptr;
    QLabel *resultSummary = nullptr;
    QPushButton *clearFiltersButton = nullptr;
    bool listMode = false;
};

} // namespace Library::Team1

#endif
