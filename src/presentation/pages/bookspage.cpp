#include "presentation/widgets/bookcover.h"
#include "presentation/pages/bookspage.h"

#include "application/ApplicationServices.h"
#include <QScrollBar>
#include <QTimer>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QIcon bookIcon(const Book &book, const QSize &size)
{
    const QPixmap cover = Library::Presentation::BookCover::pixmap(book, size);
    return QIcon(cover.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

} // namespace

namespace Library::Presentation {

BooksPage::BooksPage(const QList<Book> &initialBooks, QWidget *parent)
    : QWidget(parent), books(initialBooks)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    auto *title = new QLabel(QStringLiteral("图书目录"));
    title->setObjectName(QStringLiteral("pageTitle"));
    root->addWidget(title);

    auto *filterCard = new QFrame;
    filterCard->setObjectName(QStringLiteral("uiCard"));
    auto *filterCardLayout = new QHBoxLayout(filterCard);
    filterCardLayout->setContentsMargins(16, 14, 16, 14);
    auto *filters = new QHBoxLayout;
    searchEdit = new QLineEdit;
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setPlaceholderText(QStringLiteral("搜索书名、作者、出版社或 ISBN"));
    categoryFilter = new QComboBox;
    categoryFilter->setObjectName(QStringLiteral("categoryFilter"));
    categoryFilter->setMinimumWidth(150);
    availabilityFilter = new QComboBox;
    availabilityFilter->setObjectName(QStringLiteral("availabilityFilter"));
    availabilityFilter->addItem(QStringLiteral("全部库存"), 0);
    availabilityFilter->addItem(QStringLiteral("当前可借"), 1);
    availabilityFilter->addItem(QStringLiteral("暂不可借"), 2);
    auto *viewButton = new QPushButton(QStringLiteral("列表视图"));
    viewButton->setObjectName(QStringLiteral("uiChip"));
    filters->addWidget(searchEdit, 1);
    filters->addWidget(categoryFilter);
    filters->addWidget(availabilityFilter);
    filters->addWidget(viewButton);
    filterCardLayout->addLayout(filters);
    root->addWidget(filterCard);

    resultSummary = new QLabel;
    resultSummary->setObjectName(QStringLiteral("resultSummary"));
    resultSummary->setAlignment(Qt::AlignRight);
    root->addWidget(resultSummary);

    emptyState = new QLabel(QStringLiteral("没有找到符合条件的图书"));
    emptyState->setObjectName(QStringLiteral("emptyState"));
    emptyState->setAlignment(Qt::AlignCenter);
    root->addWidget(emptyState, 1);
    clearFiltersButton = new QPushButton(QStringLiteral("清除筛选条件"));
    clearFiltersButton->setObjectName(QStringLiteral("clearFiltersButton"));
    root->addWidget(clearFiltersButton, 0, Qt::AlignHCenter);

    bookList = new QListWidget;
    bookList->setObjectName(QStringLiteral("bookCatalog"));
    bookList->setSelectionMode(QAbstractItemView::SingleSelection);
    bookList->setViewMode(QListView::IconMode);
    bookList->setResizeMode(QListView::Adjust);
    bookList->setMovement(QListView::Static);
    bookList->setWrapping(true);
    bookList->setSpacing(12);
    root->addWidget(bookList, 1);

    connect(searchEdit, &QLineEdit::textChanged, this, &BooksPage::refresh);
    connect(categoryFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BooksPage::refresh);
    connect(availabilityFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BooksPage::refresh);
    connect(clearFiltersButton, &QPushButton::clicked, this, [this] {
        searchEdit->clear();
        categoryFilter->setCurrentIndex(0);
        availabilityFilter->setCurrentIndex(0);
    });
    connect(viewButton, &QPushButton::clicked, this, [this, viewButton] {
        listMode = !listMode;
        viewButton->setText(listMode ? QStringLiteral("封面视图")
                                     : QStringLiteral("列表视图"));
        viewButton->setProperty("active", listMode ? QStringLiteral("true")
                                                  : QStringLiteral("false"));
        refresh();
    });
    connect(bookList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        const int id = item->data(Qt::UserRole).toInt();
        if (id > 0) {
            emit bookSelected(id);
        }
    });

    refresh();
}

void BooksPage::setCoverSource(Library::Application::IRemoteSession *source)
{
    coverSource = source;
    connect(bookList->verticalScrollBar(), &QScrollBar::valueChanged, this, &BooksPage::loadVisibleCovers);
    connect(bookList->verticalScrollBar(), &QScrollBar::rangeChanged, this, &BooksPage::loadVisibleCovers);
}

void BooksPage::loadVisibleCovers()
{
    if (!coverSource || !isVisible()) return;
    const auto viewport = bookList->viewport()->rect();
    for (int i = 0; i < bookList->count(); ++i) {
        auto *item = bookList->item(i);
        if (item->data(Qt::UserRole + 2).toBool() || !viewport.intersects(bookList->visualItemRect(item)))
            continue;
        item->setData(Qt::UserRole + 2, true);
        const auto id = item->data(Qt::UserRole).toInt();
        coverSource->coverAsync(id, this, [this, i, id, request = generation](QByteArray bytes) {
            if (request != generation || bytes.isEmpty()) return;
            Book book;
            book.id = id;
            book.coverData = bytes;
            if (auto *row = bookList->item(i)) row->setIcon(bookIcon(book, bookList->iconSize()));
        });
    }
}

void BooksPage::setBooks(const QList<Book> &newBooks)
{
    books = newBooks;
    refresh();
}

void BooksPage::setCategories(const QStringList &categories)
{
    registeredCategories = categories;
    refresh();
}

void BooksPage::refresh()
{
    ++generation;
    if (coverSource) QTimer::singleShot(0, this, &BooksPage::loadVisibleCovers);
    const QString query = searchEdit->text().trimmed();
    const QString selectedCategory = categoryFilter->currentData().toString();
    const int selectedAvailability = availabilityFilter->currentData().toInt();
    QSet<QString> categories;
    for (const auto &book : books) {
        if (!book.archived && !book.category.trimmed().isEmpty()) {
            categories.insert(book.category.trimmed());
        }
    }
    for (const auto &name : registeredCategories) {
        if (!name.trimmed().isEmpty()) categories.insert(name.trimmed());
    }
    categoryFilter->blockSignals(true);
    categoryFilter->clear();
    categoryFilter->addItem(QStringLiteral("全部分类"), QString());
    QStringList sortedCategories = categories.values();
    sortedCategories.sort(Qt::CaseInsensitive);
    for (const auto &item : sortedCategories) {
        categoryFilter->addItem(item, item);
    }
    const int selectedIndex = categoryFilter->findData(selectedCategory);
    categoryFilter->setCurrentIndex(qMax(0, selectedIndex));
    categoryFilter->blockSignals(false);

    const QString category = categoryFilter->currentData().toString();
    bookList->clear();
    QList<Book> matches;
    for (const auto &book : books) {
        if (book.archived) {
            continue;
        }
        const QString searchable = QStringList{
            book.title, book.author, book.publisher, book.isbn
        }.join(QLatin1Char(' '));
        if (!query.isEmpty() && !searchable.contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        if (!category.isEmpty() && book.category != category) {
            continue;
        }
        if (selectedAvailability == 1 && book.available <= 0) {
            continue;
        }
        if (selectedAvailability == 2 && book.available > 0) {
            continue;
        }
        matches.append(book);
    }
    std::sort(matches.begin(), matches.end(), [](const Book &left, const Book &right) {
        return left.title.localeAwareCompare(right.title) < 0;
    });

    for (const auto &book : matches) {
        const QString status = book.available > 0
                                   ? QStringLiteral("可借 %1 / %2").arg(book.available).arg(book.total)
                                   : QStringLiteral("暂不可借");
        auto *item = new QListWidgetItem(
            bookIcon(book, listMode ? QSize(56, 76) : QSize(128, 172)),
            QStringLiteral("%1\n%2\n%3\n%4")
                .arg(book.title,
                     book.author.isEmpty() ? QStringLiteral("未提供") : book.author,
                     book.publisher.isEmpty() ? QStringLiteral("出版社未提供") : book.publisher,
                     status),
            bookList);
        item->setData(Qt::UserRole, book.id);
        item->setData(Qt::UserRole + 1, book.category);
        item->setToolTip(QStringLiteral("点击查看《%1》详情").arg(book.title));
    }

    const bool filtersApplied = !query.isEmpty() || !category.isEmpty()
                                || selectedAvailability != 0;
    resultSummary->setText(QStringLiteral("找到 %1 本图书").arg(matches.size()));
    emptyState->setText(filtersApplied
                            ? QStringLiteral("没有找到符合条件的图书")
                            : QStringLiteral("当前没有可浏览的图书"));
    bookList->setViewMode(listMode ? QListView::ListMode : QListView::IconMode);
    bookList->setIconSize(listMode ? QSize(56, 76) : QSize(128, 172));
    bookList->setGridSize(listMode ? QSize() : QSize(174, 286));
    bookList->setFlow(listMode ? QListView::TopToBottom : QListView::LeftToRight);
    bookList->setWrapping(!listMode);
    bookList->setVisible(!matches.isEmpty());
    emptyState->setVisible(matches.isEmpty());
    clearFiltersButton->setVisible(matches.isEmpty() && filtersApplied);
}

void BooksPage::setCategoryFilter(const QString &category)
{
    const int index = categoryFilter->findData(category);
    if (index >= 0) {
        categoryFilter->setCurrentIndex(index);
    }
}

void BooksPage::setSearchQuery(const QString &query)
{
    if (searchEdit->text() == query) {
        refresh();
    } else {
        searchEdit->setText(query);
    }
}

} // namespace Library::Presentation
