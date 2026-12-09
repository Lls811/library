#include "include/team1_books/bookdetailpage.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QPixmap coverPixmap(const Book &book)
{
    QPixmap cover;
    if (!book.coverPath.isEmpty()) {
        cover.load(book.coverPath);
    }
    if (cover.isNull()) {
        cover = QPixmap(240, 320);
        cover.fill(QColor("#E9E4D9"));
        QPainter painter(&cover);
        painter.setPen(QColor("#647278"));
        painter.drawText(cover.rect().adjusted(12, 12, -12, -12), Qt::AlignCenter,
                         QStringLiteral("暂无封面"));
    }
    return cover;
}

QString displayValue(const QString &value)
{
    return value.trimmed().isEmpty() ? QStringLiteral("未提供") : value;
}

} // namespace

namespace Library::Team1 {

BookDetailPage::BookDetailPage(const QList<Book> &books, QWidget *parent)
    : QWidget(parent), books(books)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(16);

    auto *backButton = new QPushButton(QStringLiteral("返回图书列表"));
    root->addWidget(backButton, 0, Qt::AlignLeft);
    connect(backButton, &QPushButton::clicked, this, &BookDetailPage::backRequested);

    auto *content = new QHBoxLayout;
    content->setSpacing(28);
    coverLabel = new QLabel;
    coverLabel->setFixedSize(240, 320);
    coverLabel->setAlignment(Qt::AlignCenter);
    coverLabel->setStyleSheet(QStringLiteral(
        "background:#E9E4D9;border:1px solid #DDD6C8;border-radius:12px;"));
    content->addWidget(coverLabel, 0, Qt::AlignTop);

    auto *information = new QVBoxLayout;
    titleLabel = new QLabel;
    titleLabel->setObjectName(QStringLiteral("bookTitle"));
    metadataLabel = new QLabel;
    metadataLabel->setObjectName(QStringLiteral("bookMetadata"));
    metadataLabel->setWordWrap(true);
    metadataLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    availabilityLabel = new QLabel;
    availabilityLabel->setObjectName(QStringLiteral("bookStatus"));
    descriptionLabel = new QLabel;
    descriptionLabel->setObjectName(QStringLiteral("bookDescription"));
    descriptionLabel->setWordWrap(true);
    descriptionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    descriptionLabel->setMinimumHeight(100);
    borrowButton = new QPushButton(QStringLiteral("办理借阅"));
    borrowButton->setObjectName(QStringLiteral("primaryButton"));
    information->addWidget(titleLabel);
    information->addWidget(metadataLabel);
    information->addWidget(availabilityLabel);
    information->addWidget(new QLabel(QStringLiteral("内容简介")));
    information->addWidget(descriptionLabel);
    information->addStretch();
    information->addWidget(borrowButton, 0, Qt::AlignLeft);
    content->addLayout(information, 1);
    root->addLayout(content, 1);

    connect(borrowButton, &QPushButton::clicked, this, [this] {
        if (currentBookId > 0) {
            emit borrowRequested(currentBookId);
        }
    });
}

bool BookDetailPage::showBook(int bookId)
{
    for (const auto &book : books) {
        if (book.id != bookId || book.archived) {
            continue;
        }
        currentBookId = book.id;
        titleLabel->setText(book.title);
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
        availabilityLabel->setText(
            QStringLiteral("馆藏 %1 册 · 可借 %2 册 · %3")
                .arg(book.total)
                .arg(book.available)
                .arg(book.available > 0 ? QStringLiteral("可借")
                                        : QStringLiteral("已借出")));
        descriptionLabel->setText(displayValue(book.description));
        borrowButton->setEnabled(book.available > 0 && borrowAllowed);
        return true;
    }
    currentBookId = 0;
    titleLabel->setText(QStringLiteral("未找到该图书"));
    coverLabel->clear();
    metadataLabel->clear();
    availabilityLabel->clear();
    descriptionLabel->setText(QStringLiteral("图书可能已被移除或数据已更新。"));
    borrowButton->setEnabled(false);
    return false;
}

void BookDetailPage::setBorrowAllowed(bool allowed)
{
    borrowAllowed = allowed;
    if (currentBookId > 0) {
        showBook(currentBookId);
    }
}

} // namespace Library::Team1
