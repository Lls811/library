#ifndef LIBRARY_PRESENTATION_BOOKSPAGE_H
#define LIBRARY_PRESENTATION_BOOKSPAGE_H

#include "domain/Book.h"

#include <QWidget>

namespace Library::Application { class IRemoteSession; }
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
    void setCoverSource(Library::Application::IRemoteSession *source);
    void setBooks(const QList<Book> &books);
    // 分类表里已启用但还没有图书的分类也要出现在目录筛选下拉框中，
    // 否则刚新增的分类在读者端"看不到"，会被误判为新增没有生效。
    void setCategories(const QStringList &categories);
    void refresh();
    void setCategoryFilter(const QString &category);
    void setSearchQuery(const QString &query);

signals:
    void bookSelected(int bookId);

private:
    void loadVisibleCovers();
    Library::Application::IRemoteSession *coverSource = nullptr;
    int generation = 0;
    QList<Book> books;
    QStringList registeredCategories;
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
