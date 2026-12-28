#include "presentation/pages/bookdetailpage.h"

#include "presentation/widgets/bookcover.h"
#include "presentation/widgets/statusbadge.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QFrame>
#include <QVBoxLayout>

namespace {

QPixmap coverPixmap(const Book &book)
{
    return Library::Presentation::BookCover::pixmap(book, QSize(240, 320));
}

QString displayValue(const QString &value)
{
    return value.trimmed().isEmpty() ? QStringLiteral("未提供") : value;
}

} // namespace

namespace Library::Presentation {

BookDetailPage::BookDetailPage(const QList<Book> &bookList, QWidget *parent)
    : QWidget(parent), books(bookList)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    auto *breadcrumbRow = new QHBoxLayout;
    auto *backButton = new QPushButton(QStringLiteral("‹  图书目录"));
    backButton->setObjectName(QStringLiteral("breadcrumbBack"));
    backButton->setProperty("kind", QStringLiteral("ghost"));
    breadcrumbLabel = new QLabel(QStringLiteral("图书目录"));
    breadcrumbLabel->setObjectName(QStringLiteral("breadcrumb"));
    breadcrumbRow->addWidget(backButton);
    breadcrumbRow->addWidget(breadcrumbLabel, 1);
    root->addLayout(breadcrumbRow);
    connect(backButton, &QPushButton::clicked, this, &BookDetailPage::backRequested);

    auto *content = new QHBoxLayout;
    content->setSpacing(22);
    coverLabel = new QLabel;
    coverLabel->setFixedSize(240, 320);
    coverLabel->setAlignment(Qt::AlignCenter);
    coverLabel->setObjectName(QStringLiteral("bookCoverLarge"));
    content->addWidget(coverLabel, 0, Qt::AlignTop);

    auto *information = new QVBoxLayout;
    titleLabel = new QLabel;
    titleLabel->setObjectName(QStringLiteral("bookTitle"));
    metadataLabel = new QLabel;
    metadataLabel->setObjectName(QStringLiteral("bookMetadata"));
    metadataLabel->setWordWrap(true);
    metadataLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    authorBooksButton = new QPushButton(QStringLiteral("查看作者其他图书"));
    authorBooksButton->setObjectName(QStringLiteral("authorBooksButton"));
    authorBooksButton->setProperty("kind", QStringLiteral("ghost"));
    publisherBooksButton = new QPushButton(QStringLiteral("查看出版社图书"));
    publisherBooksButton->setObjectName(QStringLiteral("publisherBooksButton"));
    publisherBooksButton->setProperty("kind", QStringLiteral("ghost"));
    auto *relatedBooks = new QHBoxLayout;
    relatedBooks->addWidget(authorBooksButton);
    relatedBooks->addWidget(publisherBooksButton);
    relatedBooks->addStretch();
    availabilityLabel = new QLabel;
    availabilityLabel->setObjectName(QStringLiteral("bookStatus"));
    descriptionLabel = new QLabel;
    descriptionLabel->setObjectName(QStringLiteral("bookDescription"));
    descriptionLabel->setWordWrap(true);
    descriptionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    descriptionLabel->setMinimumHeight(100);
    information->addWidget(titleLabel);
    information->addWidget(metadataLabel);
    information->addLayout(relatedBooks);
    auto *descriptionTitle = new QLabel(QStringLiteral("内容简介"));
    descriptionTitle->setObjectName(QStringLiteral("uiSectionTitle"));
    information->addWidget(descriptionTitle);
    information->addWidget(descriptionLabel);
    information->addStretch();
    content->addLayout(information, 1);

    auto *operations = new QFrame;
    operations->setObjectName(QStringLiteral("bookOperations"));
    operations->setMinimumWidth(190);
    operations->setMaximumWidth(240);
    auto *operationLayout = new QVBoxLayout(operations);
    operationLayout->setContentsMargins(16, 16, 16, 16);
    operationLayout->setSpacing(12);
    auto *operationTitle = new QLabel(QStringLiteral("馆藏与借阅"));
    operationTitle->setObjectName(QStringLiteral("uiHeading"));
    availabilityLabel->setWordWrap(true);
    borrowButton = new QPushButton(QStringLiteral("办理借阅"));
    borrowButton->setObjectName(QStringLiteral("primaryButton"));
    reserveButton = new QPushButton(QStringLiteral("无库存时预约"));
    reserveButton->setObjectName(QStringLiteral("reserveButton"));
    reserveButton->setProperty("kind", QStringLiteral("secondary"));
    loanHistoryButton = new QPushButton(QStringLiteral("查看书本借阅情况"));
    loanHistoryButton->setObjectName(QStringLiteral("loanHistoryButton"));
    loanHistoryButton->setProperty("kind", QStringLiteral("secondary"));
    editBookButton = new QPushButton(QStringLiteral("编辑图书"));
    editBookButton->setObjectName(QStringLiteral("editBookButton"));
    editBookButton->setProperty("kind", QStringLiteral("primary"));
    operationLayout->addWidget(operationTitle);
    availabilityBadge = new StatusBadge(StatusBadge::Tone::Ok, QStringLiteral("可借"));
    operationLayout->addWidget(availabilityBadge, 0, Qt::AlignLeft);
    operationLayout->addWidget(availabilityLabel);
    operationLayout->addWidget(borrowButton);
    operationLayout->addWidget(reserveButton);
    operationLayout->addWidget(loanHistoryButton);
    operationLayout->addWidget(editBookButton);
    operationLayout->addStretch();
    content->addWidget(operations);
    root->addLayout(content, 1);

    connect(borrowButton, &QPushButton::clicked, this, [this] {
        if (currentBookId > 0) {
            emit borrowRequested(currentBookId);
        }
    });
    connect(reserveButton, &QPushButton::clicked, this, [this] {
        if (currentBookId > 0) {
            emit reserveRequested(currentBookId);
        }
    });
    connect(loanHistoryButton, &QPushButton::clicked, this, [this] {
        if (currentBookId > 0) {
            emit loanHistoryRequested(currentBookId);
        }
    });
    connect(editBookButton, &QPushButton::clicked, this, [this] {
        if (currentBookId > 0) {
            emit editBookRequested(currentBookId);
        }
    });
    connect(authorBooksButton, &QPushButton::clicked, this, [this] {
        if (!authorSearchKeyword.isEmpty()) {
            emit relatedBooksRequested(authorSearchKeyword);
        }
    });
    connect(publisherBooksButton, &QPushButton::clicked, this, [this] {
        if (!publisherSearchKeyword.isEmpty()) {
            emit relatedBooksRequested(publisherSearchKeyword);
        }
    });
}

void BookDetailPage::setBooks(const QList<Book> &bookList)
{
    books = bookList;
}

bool BookDetailPage::showBook(int bookId)
{
    for (const auto &book : books) {
        if (book.id != bookId || book.archived) {
            continue;
        }
        currentBookId = book.id;
        titleLabel->setText(book.title);
        breadcrumbLabel->setText(
            QStringLiteral("图书目录  /  %1  /  %2")
                .arg(book.category.isEmpty() ? QStringLiteral("未分类") : book.category,
                     book.title));
        coverLabel->setPixmap(coverPixmap(book).scaled(
            coverLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));

        QStringList metadata{
            QStringLiteral("作者：%1").arg(displayValue(book.author)),
            QStringLiteral("出版社：%1").arg(displayValue(book.publisher)),
            QStringLiteral("分类：%1").arg(displayValue(book.category)),
            QStringLiteral("ISBN：%1").arg(displayValue(book.isbn)),
            QStringLiteral("出版日期：%1").arg(
                book.publishedAt.isValid()
                    ? book.publishedAt.toString(QStringLiteral("yyyy-MM-dd"))
                    : QStringLiteral("未提供")),
            QStringLiteral("页数：%1").arg(book.pageCount > 0
                                            ? QString::number(book.pageCount)
                                            : QStringLiteral("未提供")),
            QStringLiteral("馆藏位置：%1").arg(displayValue(book.location))
        };
        metadataLabel->setText(metadata.join(QLatin1Char('\n')));
        authorSearchKeyword = book.author.trimmed();
        authorBooksButton->setEnabled(!authorSearchKeyword.isEmpty());
        publisherSearchKeyword = book.publisher.trimmed();
        publisherBooksButton->setEnabled(!publisherSearchKeyword.isEmpty());
        if (availabilityBadge) {
            availabilityBadge->setStatus(book.available > 0 ? StatusBadge::Tone::Ok
                                                             : StatusBadge::Tone::Warn,
                                         book.available > 0 ? QStringLiteral("可借")
                                                            : QStringLiteral("已借出"));
        }
        availabilityLabel->setText(
            QStringLiteral("馆藏 %1 册 · 可借 %2 册 · %3")
                .arg(book.total)
                .arg(book.available)
                .arg(book.available > 0 ? QStringLiteral("可借")
                                        : QStringLiteral("已借出")));
        descriptionLabel->setText(displayValue(book.description));
        applyActionVisibility();
        return true;
    }
    currentBookId = 0;
    titleLabel->setText(QStringLiteral("未找到该图书"));
    breadcrumbLabel->setText(QStringLiteral("图书目录  /  未找到"));
    coverLabel->clear();
    metadataLabel->clear();
    authorSearchKeyword.clear();
    publisherSearchKeyword.clear();
    authorBooksButton->setEnabled(false);
    publisherBooksButton->setEnabled(false);
    availabilityLabel->clear();
    if (availabilityBadge) {
        availabilityBadge->setStatus(StatusBadge::Tone::Gray, QStringLiteral("未知"));
    }
    descriptionLabel->setText(QStringLiteral("图书可能已被移除或数据已更新。"));
    applyActionVisibility();
    return false;
}

void BookDetailPage::applyActionVisibility()
{
    const WorkerRole effective = roleModeConfigured ? actionRole : WorkerRole::Reader;
    const bool readerMode = effective == WorkerRole::Reader;
    const bool managerMode = effective == WorkerRole::Librarian;
    const bool hasBook = currentBookId > 0;
    bool available = false;
    for (const auto &book : books) {
        if (book.id == currentBookId && !book.archived) {
            available = book.available > 0;
            break;
        }
    }

    borrowButton->setVisible(readerMode);
    borrowButton->setEnabled(hasBook && available && borrowAllowed);
    reserveButton->setVisible(readerMode && hasBook && !available && borrowAllowed);
    reserveButton->setEnabled(hasBook && !available && borrowAllowed);
    loanHistoryButton->setVisible(managerMode && hasBook);
    loanHistoryButton->setEnabled(managerMode && hasBook);
    editBookButton->setVisible(managerMode && hasBook);
    editBookButton->setEnabled(managerMode && hasBook);
}

void BookDetailPage::setBorrowAllowed(bool allowed)
{
    borrowAllowed = allowed;
    applyActionVisibility();
}

void BookDetailPage::setActionRole(Library::WorkerRole role)
{
    actionRole = role;
    roleModeConfigured = true;
    applyActionVisibility();
}

void BookDetailPage::setReturnCategory(const QString &category)
{
    returnCategoryValue = category;
}

} // namespace Library::Presentation
