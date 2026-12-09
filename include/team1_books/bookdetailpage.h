#ifndef LIBRARY_TEAM1_BOOKDETAILPAGE_H
#define LIBRARY_TEAM1_BOOKDETAILPAGE_H

#include "../common/domain.h"

#include <QWidget>

class QLabel;
class QPushButton;

namespace Library::Team1 {

class BookDetailPage final : public QWidget
{
    Q_OBJECT
public:
    explicit BookDetailPage(const QList<Book> &books, QWidget *parent = nullptr);
    bool showBook(int bookId);
    void setBorrowAllowed(bool allowed);

signals:
    void backRequested();
    void borrowRequested(int bookId);

private:
    const QList<Book> &books;
    int currentBookId = 0;
    bool borrowAllowed = true;
    QLabel *coverLabel = nullptr;
    QLabel *titleLabel = nullptr;
    QLabel *metadataLabel = nullptr;
    QLabel *descriptionLabel = nullptr;
    QLabel *availabilityLabel = nullptr;
    QPushButton *borrowButton = nullptr;
};

} // namespace Library::Team1

#endif
