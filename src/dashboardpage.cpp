#include "include/common/dashboardpage.h"

#include <QDate>
#include <QFrame>
#include <QGridLayout>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListView>
#include <QMap>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>

namespace {

QIcon recommendationCover(const Book &book, const QSize &size)
{
    QPixmap cover;
    if (!book.coverPath.isEmpty()) {
        cover.load(book.coverPath);
    }
    if (cover.isNull()) {
        cover = QPixmap(size);
        cover.fill(QColor(QStringLiteral("#E6F3F6")));
        QPainter painter(&cover);
        painter.setPen(QColor(QStringLiteral("#3A91A5")));
        painter.drawText(cover.rect().adjusted(8, 8, -8, -8), Qt::AlignCenter,
                         QStringLiteral("馆藏图书"));
    }
    return QIcon(cover.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

}

DashboardPage::DashboardPage(const Library::Session &currentSession,
                             const QList<Book> &bookList, const QList<Loan> &loanList,
                             const QList<Reader> &readerList, QWidget *parent)
    : QWidget(parent), session(currentSession), books(bookList), loans(loanList),
      readers(readerList)
{
    buildUi();
    refresh();
}

void DashboardPage::buildUi()
{
    auto *page = new QScrollArea(this);
    page->setWidgetResizable(true);
    page->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("dashboardContent"));
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(28, 24, 28, 28);
    root->setSpacing(14);

    auto *title = new QLabel;
    title->setObjectName(QStringLiteral("dashboardTitle"));
    title->setStyleSheet(QStringLiteral("font-size:24px;font-weight:700;color:#176F82;"));
    const QString displayName = session.displayName.isEmpty()
                                    ? session.username
                                    : session.displayName;
    title->setText(session.role == Library::WorkerRole::Reader
                       ? QStringLiteral("欢迎回来，%1").arg(displayName)
                       : QStringLiteral("今日工作台"));
    root->addWidget(title);

    auto *subtitle = new QLabel(QStringLiteral("搜索馆藏、浏览推荐，找到下一本想读的书。"));
    subtitle->setStyleSheet(QStringLiteral("color:#6B7778;"));
    root->addWidget(subtitle);

    auto *searchPanel = new QFrame;
    searchPanel->setObjectName(QStringLiteral("discoverySearch"));
    searchPanel->setStyleSheet(QStringLiteral(
        "QFrame#discoverySearch{background:white;border:1px solid #DDE6E9;"
        "border-radius:12px;}"));
    auto *searchLayout = new QVBoxLayout(searchPanel);
    searchLayout->setContentsMargins(14, 14, 14, 12);
    searchLayout->setSpacing(8);
    auto *searchEdit = new QLineEdit;
    searchEdit->setObjectName(QStringLiteral("discoverySearchEdit"));
    searchEdit->setMinimumHeight(44);
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setPlaceholderText(
        QStringLiteral("按书名、作者、ISBN 或出版社搜索馆藏…"));
    auto *searchRow = new QHBoxLayout;
    searchRow->addWidget(searchEdit, 1);
    auto *searchButton = new QPushButton(QStringLiteral("搜索"));
    searchButton->setObjectName(QStringLiteral("primaryButton"));
    searchRow->addWidget(searchButton);
    searchLayout->addLayout(searchRow);
    auto *searchActions = new QHBoxLayout;
    auto *advancedSearch = new QPushButton(QStringLiteral("分类与库存筛选 →"));
    advancedSearch->setObjectName(QStringLiteral("advancedSearchButton"));
    advancedSearch->setFlat(true);
    searchActions->addWidget(advancedSearch);
    searchActions->addStretch();
    searchLayout->addLayout(searchActions);
    root->addWidget(searchPanel);

    const auto requestSearch = [this, searchEdit] {
        emit catalogRequested(searchEdit->text().trimmed());
    };
    connect(searchButton, &QPushButton::clicked, this, requestSearch);
    connect(searchEdit, &QLineEdit::returnPressed, this, requestSearch);
    connect(advancedSearch, &QPushButton::clicked, this, requestSearch);

    auto *quickActions = new QHBoxLayout;
    const auto addQuickAction = [this, quickActions](const QString &text, auto action,
                                                    bool primary) {
        auto *button = new QPushButton(text);
        if (primary) {
            button->setObjectName(QStringLiteral("primaryButton"));
        }
        quickActions->addWidget(button);
        connect(button, &QPushButton::clicked, this, action);
    };
    if (session.role == Library::WorkerRole::Reader) {
        addQuickAction(QStringLiteral("查找图书"),
                       [this] { emit catalogRequested(QString()); }, true);
        addQuickAction(QStringLiteral("查看我的图书馆"),
                       [this] { emit myLibraryRequested(); }, false);
    } else if (session.role == Library::WorkerRole::Statistician) {
        addQuickAction(QStringLiteral("图书目录"),
                       [this] { emit catalogRequested(QString()); }, true);
        addQuickAction(QStringLiteral("统计看板"),
                       [this] { emit statisticsRequested(); }, false);
    } else {
        addQuickAction(QStringLiteral("图书目录"),
                       [this] { emit catalogRequested(QString()); }, true);
        addQuickAction(QStringLiteral("图书管理"),
                       [this] { emit bookManagementRequested(); }, false);
        addQuickAction(QStringLiteral("借阅管理"),
                       [this] { emit circulationManagementRequested(); }, false);
        addQuickAction(QStringLiteral("读者管理"),
                       [this] { emit readerManagementRequested(); }, false);
    }
    quickActions->addStretch();
    root->addLayout(quickActions);

    if (session.role != Library::WorkerRole::Reader) {
        auto *metrics = new QGridLayout;
        const QStringList captions = {
            QStringLiteral("馆藏册数"), QStringLiteral("当前可借"),
            QStringLiteral("今日借阅"), QStringLiteral("读者数量")
        };
        for (int column = 0; column < captions.size(); ++column) {
            auto *card = new QFrame;
            card->setStyleSheet(QStringLiteral(
                "QFrame{background:white;border:1px solid #DDE6E9;border-radius:10px;}"));
            auto *layout = new QVBoxLayout(card);
            layout->setContentsMargins(12, 10, 12, 10);
            auto *caption = new QLabel(captions.at(column));
            metricValues[column] = new QLabel(QStringLiteral("0"));
            metricValues[column]->setObjectName(
                QStringLiteral("dashboardMetricValue%1").arg(column));
            metricValues[column]->setStyleSheet(
                QStringLiteral("font-size:22px;font-weight:700;color:#176F82;"));
            layout->addWidget(caption);
            layout->addWidget(metricValues[column]);
            metrics->addWidget(card, 0, column);
        }
        root->addLayout(metrics);
    }

    auto *categoryHeading = new QLabel(QStringLiteral("热门分类"));
    categoryHeading->setStyleSheet(QStringLiteral("font-size:17px;font-weight:600;color:#263B42;"));
    root->addWidget(categoryHeading);
    categories = new QListWidget;
    categories->setObjectName(QStringLiteral("popularCategories"));
    categories->setViewMode(QListView::ListMode);
    categories->setFlow(QListView::LeftToRight);
    categories->setWrapping(true);
    categories->setSpacing(8);
    categories->setMaximumHeight(100);
    root->addWidget(categories);

    auto *recommendationHeader = new QHBoxLayout;
    auto *recommendationTitle = new QLabel(QStringLiteral("为你推荐"));
    recommendationTitle->setStyleSheet(
        QStringLiteral("font-size:17px;font-weight:600;color:#263B42;"));
    auto *allBooks = new QPushButton(QStringLiteral("查看全部图书 →"));
    allBooks->setFlat(true);
    recommendationHeader->addWidget(recommendationTitle);
    recommendationHeader->addStretch();
    recommendationHeader->addWidget(allBooks);
    root->addLayout(recommendationHeader);
    connect(allBooks, &QPushButton::clicked, this,
            [this] { emit catalogRequested(QString()); });

    recommendations = new QListWidget;
    recommendations->setObjectName(QStringLiteral("recommendationGrid"));
    recommendations->setViewMode(QListView::IconMode);
    recommendations->setResizeMode(QListView::Adjust);
    recommendations->setMovement(QListView::Static);
    recommendations->setFlow(QListView::LeftToRight);
    recommendations->setWrapping(true);
    recommendations->setSpacing(10);
    recommendations->setWordWrap(true);
    recommendations->setUniformItemSizes(true);
    recommendations->setIconSize(QSize(118, 156));
    recommendations->setGridSize(QSize(172, 250));
    recommendations->setMinimumHeight(520);
    root->addWidget(recommendations);

    connect(categories, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
        emit categoryRequested(item->data(Qt::UserRole).toString());
    });
    connect(recommendations, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
        emit bookSelected(item->data(Qt::UserRole).toInt(),
                          item->data(Qt::UserRole + 1).toString());
    });

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(page);
    page->setWidget(content);
}

void DashboardPage::refresh()
{
    if (!categories || !recommendations) {
        return;
    }

    if (session.role != Library::WorkerRole::Reader && metricValues[0]) {
        int totalCopies = 0;
        int availableCopies = 0;
        for (const auto &book : books) {
            if (book.archived) {
                continue;
            }
            totalCopies += book.total;
            availableCopies += book.available;
        }
        int todaysLoans = 0;
        for (const auto &loan : loans) {
            if (loan.borrowDate == QDate::currentDate()) {
                ++todaysLoans;
            }
        }
        metricValues[0]->setText(QString::number(totalCopies));
        metricValues[1]->setText(QString::number(availableCopies));
        metricValues[2]->setText(QString::number(todaysLoans));
        metricValues[3]->setText(QString::number(readers.size()));
    }

    QMap<QString, int> categoryCounts;
    for (const auto &book : books) {
        if (!book.archived && !book.category.trimmed().isEmpty()) {
            ++categoryCounts[book.category.trimmed()];
        }
    }
    QList<QPair<QString, int>> sortedCategories;
    for (auto it = categoryCounts.cbegin(); it != categoryCounts.cend(); ++it) {
        sortedCategories.append(qMakePair(it.key(), it.value()));
    }
    std::sort(sortedCategories.begin(), sortedCategories.end(),
              [](const auto &left, const auto &right) {
        return left.second > right.second;
    });
    categories->clear();
    for (int i = 0; i < qMin(8, sortedCategories.size()); ++i) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1  ·  %2 本").arg(sortedCategories.at(i).first)
                .arg(sortedCategories.at(i).second),
            categories);
        item->setData(Qt::UserRole, sortedCategories.at(i).first);
        item->setToolTip(QStringLiteral("浏览“%1”分类").arg(sortedCategories.at(i).first));
    }

    QList<Book> latest = books;
    latest.erase(std::remove_if(latest.begin(), latest.end(), [](const Book &book) {
                     return book.archived;
                 }),
                 latest.end());
    QHash<int, int> popularity;
    for (const auto &loan : loans) {
        ++popularity[loan.bookId];
    }
    std::sort(latest.begin(), latest.end(), [&popularity](const Book &left, const Book &right) {
        const int leftScore = popularity.value(left.id);
        const int rightScore = popularity.value(right.id);
        if (leftScore != rightScore) {
            return leftScore > rightScore;
        }
        return left.id > right.id;
    });
    recommendations->clear();
    for (int i = 0; i < qMin(8, latest.size()); ++i) {
        const auto &book = latest.at(i);
        const QString status = book.available > 0
                                   ? QStringLiteral("可借 %1 册").arg(book.available)
                                   : QStringLiteral("当前已借出");
        auto *item = new QListWidgetItem(
            recommendationCover(book, QSize(118, 156)),
            QStringLiteral("%1\n%2\n%3")
                .arg(book.title,
                     book.author.isEmpty() ? QStringLiteral("作者未提供") : book.author,
                     status),
            recommendations);
        item->setData(Qt::UserRole, book.id);
        item->setData(Qt::UserRole + 1, book.category);
        item->setToolTip(QStringLiteral("查看《%1》详情").arg(book.title));
    }
}
