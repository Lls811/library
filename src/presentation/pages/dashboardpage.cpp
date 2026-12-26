#include "presentation/pages/dashboardpage.h"

#include "presentation/style/styletokens.h"
#include "presentation/widgets/chartwidget.h"
#include "presentation/widgets/commonwidgets.h"
#include "presentation/widgets/statcard.h"
#include "presentation/widgets/statusbadge.h"

#include <QDate>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QListView>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace {

namespace Tokens = Library::Presentation::Tokens;

QString numberText(int value)
{
    return QLocale(QLocale::Chinese).toString(value);
}

QFrame *makeCard(bool tight = false)
{
    auto *card = new QFrame;
    card->setObjectName(QStringLiteral("uiCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(tight ? 0 : 16, tight ? 0 : 16,
                               tight ? 0 : 18, tight ? 0 : 18);
    layout->setSpacing(tight ? 0 : 10);
    return card;
}

QWidget *makeSectionRow(const QString &title, const QString &more)
{
    auto *row = new QWidget;
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto *heading = new QLabel(title, row);
    heading->setObjectName(QStringLiteral("uiSectionTitle"));
    layout->addWidget(heading);
    layout->addStretch(1);
    if (!more.isEmpty()) {
        auto *extra = new QLabel(more, row);
        extra->setObjectName(QStringLiteral("uiMuted"));
        layout->addWidget(extra);
    }
    return row;
}

QIcon recommendationCover(const Book &book, const QSize &size)
{
    QPixmap cover;
    if (!book.coverPath.isEmpty()) cover.load(book.coverPath);
    if (cover.isNull()) {
        cover = QPixmap(size);
        cover.fill(Tokens::Soft);
        QPainter painter(&cover);
        painter.setPen(Tokens::Primary);
        painter.setFont(Tokens::font(9, true));
        painter.drawText(cover.rect().adjusted(8, 8, -8, -8),
                         Qt::AlignCenter | Qt::TextWordWrap,
                         book.title.isEmpty() ? QStringLiteral("馆藏图书") : book.title.left(8));
    }
    return QIcon(cover.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

QColor seriesColor(int index)
{
    switch (index % 5) {
    case 0: return Tokens::Series1;
    case 1: return Tokens::Series2;
    case 2: return Tokens::Series3;
    case 3: return Tokens::Series4;
    default: return Tokens::Series5;
    }
}

QFrame *makeListRow(const QString &glyph, const QColor &background, const QColor &foreground,
                    const QString &title, const QString &detail)
{
    auto *row = new QFrame;
    row->setObjectName(QStringLiteral("uiListRow"));
    row->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 10, 0, 10);
    layout->setSpacing(10);
    auto *icon = new QLabel(glyph, row);
    icon->setFixedSize(28, 28);
    icon->setAlignment(Qt::AlignCenter);
    icon->setStyleSheet(QStringLiteral("background:%1;color:%2;border-radius:8px;font-size:13px;")
                            .arg(background.name(), foreground.name()));
    layout->addWidget(icon);
    auto *text = new QWidget(row);
    auto *textLayout = new QVBoxLayout(text);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);
    auto *name = new QLabel(title, text);
    name->setObjectName(QStringLiteral("uiHeading"));
    name->setStyleSheet(QStringLiteral("font-size:13px;"));
    auto *hint = new QLabel(detail, text);
    hint->setObjectName(QStringLiteral("uiMuted"));
    textLayout->addWidget(name);
    textLayout->addWidget(hint);
    layout->addWidget(text, 1);
    return row;
}

} // namespace

DashboardPage::DashboardPage(const Library::Session &currentSession,
                             const Library::DashboardSnapshot &data, QWidget *parent)
    : QWidget(parent), session(currentSession), snapshot(data)
{
    buildUi();
    refresh();
}

void DashboardPage::setData(const Library::DashboardSnapshot &data)
{
    snapshot = data;
    refresh();
}

void DashboardPage::setLoanViews(const QList<Library::Application::LoanView> &views)
{
    loanViews = views;
    refresh();
}

void DashboardPage::buildUi()
{
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("dashboardContent"));
    auto *root = new QVBoxLayout(content);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    auto *header = new QHBoxLayout;
    header->setSpacing(12);
    auto *headerText = new QWidget;
    auto *headerLayout = new QVBoxLayout(headerText);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(4);
    auto *title = new QLabel(headerText);
    title->setObjectName(QStringLiteral("dashboardTitle"));
    const QString displayName = session.displayName.isEmpty()
                                    ? session.username : session.displayName;
    title->setText(session.role == Library::WorkerRole::Reader
                       ? QStringLiteral("欢迎回来，%1").arg(displayName)
                       : QStringLiteral("今日工作台"));
    headerLayout->addWidget(title);
    subtitle = new QLabel(headerText);
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    subtitle->setWordWrap(true);
    if (session.role == Library::WorkerRole::Reader) {
        subtitle->setText(QStringLiteral("浏览热门分类与推荐馆藏，发现下一本想读的书。"));
    } else {
        const QDate today = QDate::currentDate();
        subtitle->setText(QStringLiteral("%1 · 早上好，%2，欢迎回到工作台")
                              .arg(QLocale(QLocale::Chinese).toString(today,
                                      QStringLiteral("yyyy 年 M 月 d 日 dddd")),
                                   displayName));
    }
    headerLayout->addWidget(subtitle);
    header->addWidget(headerText, 1);

    const auto addAction = [this, header](const QString &text, bool primary, auto signal) {
        auto *button = new QPushButton(text);
        button->setProperty("kind", primary ? QStringLiteral("primary")
                                            : QStringLiteral("secondary"));
        button->setMinimumHeight(34);
        header->addWidget(button);
        connect(button, &QPushButton::clicked, this, signal);
    };
    if (session.role != Library::WorkerRole::Reader) {
        addAction(QStringLiteral("查看统计"), false,
                  [this] { emit statisticsRequested(); });
        addAction(QStringLiteral("办理借阅"), false,
                  [this] { emit circulationManagementRequested(); });
        addAction(QStringLiteral("新增图书"), true,
                  [this] { emit bookManagementRequested(); });
    }
    root->addLayout(header);

    if (session.role == Library::WorkerRole::Reader) buildReaderUi(root);
    else buildStaffUi(root);
    root->addStretch(1);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(scroll);
    scroll->setWidget(content);
}

void DashboardPage::buildStaffUi(QVBoxLayout *root)
{
    // ---- 四张数据卡片 ----
    auto *metrics = new QGridLayout;
    metrics->setSpacing(14);
    const QStringList captions = {
        QStringLiteral("馆藏册数"), QStringLiteral("在馆读者"),
        QStringLiteral("今日借阅"), QStringLiteral("逾期未还")
    };
    const QStringList glyphs = {QStringLiteral("书"), QStringLiteral("者"),
                               QStringLiteral("借"), QStringLiteral("!")};
    for (int i = 0; i < 4; ++i) {
        auto *card = new Library::Presentation::StatCard;
        card->setCaption(captions.at(i));
        card->setIconText(glyphs.at(i));
        const QString objectName = QStringLiteral("dashboardMetricValue%1").arg(i);
        card->setValueObjectName(objectName);
        if (i == 3) card->setTone(Library::Presentation::StatCard::Tone::Alert);
        metricCards[i] = card;
        metricValues[i] = card->findChild<QLabel *>(objectName);
        metrics->addWidget(card, 0, i);
    }
    root->addLayout(metrics);

    // ---- 趋势与分类分布 ----
    auto *charts = new QHBoxLayout;
    charts->setSpacing(14);
    auto *trendCard = makeCard();
    trendCard->layout()->addWidget(
        makeSectionRow(QStringLiteral("近期借阅趋势"), QStringLiteral("近 14 天")));
    trendChart = new Library::Presentation::LineChartWidget;
    trendChart->setColor(Tokens::Series1);
    trendCard->layout()->addWidget(trendChart);
    charts->addWidget(trendCard, 1);

    auto *donutCard = makeCard();
    donutCard->layout()->addWidget(
        makeSectionRow(QStringLiteral("图书分类分布"), QStringLiteral("馆藏构成")));
    donutChart = new Library::Presentation::DonutChartWidget;
    donutCard->layout()->addWidget(donutChart);
    charts->addWidget(donutCard, 1);
    root->addLayout(charts);

    // ---- 最新借阅记录与待处理事项 ----
    auto *bottom = new QHBoxLayout;
    bottom->setSpacing(14);
    auto *loanCard = makeCard(true);
    auto *loanLayout = qobject_cast<QVBoxLayout *>(loanCard->layout());
    auto *loanRow = makeSectionRow(QStringLiteral("最新借阅记录"),
                                   QStringLiteral("来自应用层借阅读模型"));
    loanRow->layout()->setContentsMargins(14, 14, 18, 10);
    loanLayout->addWidget(loanRow);
    loanTable = new QTableWidget;
    loanTable->setObjectName(QStringLiteral("dashboardLoanTable"));
    loanTable->setColumnCount(5);
    loanTable->setHorizontalHeaderLabels({QStringLiteral("读者"), QStringLiteral("图书"),
                                          QStringLiteral("借出日期"), QStringLiteral("应还日期"),
                                          QStringLiteral("状态")});
    loanTable->verticalHeader()->setVisible(false);
    loanTable->verticalHeader()->setDefaultSectionSize(38);
    loanTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    loanTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    loanTable->setSelectionMode(QAbstractItemView::SingleSelection);
    loanTable->horizontalHeader()->setStretchLastSection(true);
    loanTable->setMinimumHeight(220);
    loanLayout->addWidget(loanTable);
    loanPager = new Library::Presentation::PagerWidget;
    loanLayout->addWidget(loanPager);
    connect(loanPager, &Library::Presentation::PagerWidget::pageRequested, this,
            [this](int page) { loanPage = page; refreshStaff(); });
    connect(loanTable, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (row >= 0 && row < displayedLoanViews.size()) {
            emit bookDrawerRequested(displayedLoanViews.at(row).loan.bookId);
        }
    });
    bottom->addWidget(loanCard, 1);

    auto *todoCard = makeCard();
    todoCard->layout()->addWidget(
        makeSectionRow(QStringLiteral("待处理事项"), QStringLiteral("实时聚合")));
    todoBox = new QFrame;
    todoBox->setAttribute(Qt::WA_StyledBackground, true);
    new QVBoxLayout(todoBox);
    todoBox->layout()->setContentsMargins(0, 0, 0, 0);
    todoBox->layout()->setSpacing(0);
    todoCard->layout()->addWidget(todoBox);
    bottom->addWidget(todoCard, 1);
    root->addLayout(bottom);

    auto *notice = new QLabel(QStringLiteral("数据来自应用服务读模型，远端数据变化会自动刷新。"));
    notice->setObjectName(QStringLiteral("uiNoticeBar"));
    notice->setProperty("tone", QStringLiteral("info"));
    root->addWidget(notice);
}

void DashboardPage::buildReaderUi(QVBoxLayout *root)
{
    // 数据总览不再放发现搜索栏与快捷跳转按钮；用真实馆藏数据卡片撑起首屏，
    // 与「我的图书馆」的概览卡保持同一套「标题 + 数值」样式，无单字图标、无下方小字。
    auto *overview = new QGridLayout;
    overview->setSpacing(14);
    const QStringList captions = {
        QStringLiteral("馆藏总册数"), QStringLiteral("当前可借"),
        QStringLiteral("热门分类"), QStringLiteral("推荐图书")
    };
    for (int i = 0; i < captions.size(); ++i) {
        auto *card = new Library::Presentation::StatCard;
        card->setMinimumHeight(88);
        card->setCursor(Qt::ArrowCursor);
        card->setCaption(captions.at(i));
        readerOverviewCards[i] = card;
        overview->addWidget(card, 0, i);
    }
    root->addLayout(overview);
    root->addSpacing(4);

    auto *categoryRow = makeSectionRow(QStringLiteral("热门分类"), QStringLiteral("浏览全部 ▸"));
    root->addWidget(categoryRow);
    categories = new QListWidget;
    categories->setObjectName(QStringLiteral("popularCategories"));
    categories->setViewMode(QListView::ListMode);
    categories->setFlow(QListView::LeftToRight);
    categories->setWrapping(true);
    categories->setSpacing(8);
    categories->setMaximumHeight(90);
    root->addWidget(categories);
    connect(categories, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        emit categoryRequested(item->data(Qt::UserRole).toString());
    });

    auto *recommendRow = makeSectionRow(QStringLiteral("为你推荐"), QStringLiteral("查看全部图书 →"));
    root->addWidget(recommendRow);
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
    connect(recommendations, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        emit bookSelected(item->data(Qt::UserRole).toInt(),
                          item->data(Qt::UserRole + 1).toString());
    });

    readerNotice = new QLabel(QStringLiteral("当前没有即将到期的图书，信用状态正常。"));
    readerNotice->setObjectName(QStringLiteral("uiNoticeBar"));
    readerNotice->setProperty("tone", QStringLiteral("ok"));
    root->addWidget(readerNotice);
}

void DashboardPage::refresh()
{
    if (session.role == Library::WorkerRole::Reader) refreshReader();
    else refreshStaff();
}

void DashboardPage::refreshStaff()
{
    if (!trendChart || !loanTable || !todoBox) return;

    int overdueCount = 0;
    int dueSoonCount = 0;
    const QDate today = QDate::currentDate();
    QVector<double> trend(14, 0);
    QStringList trendLabels;
    for (int i = 0; i < 14; ++i) trendLabels << (i % 2 == 0 || i == 13
        ? today.addDays(i - 13).toString(QStringLiteral("MM/dd")) : QString());
    for (const auto &view : loanViews) {
        const Loan &loan = view.loan;
        const int offset = loan.borrowDate.daysTo(today);
        if (offset >= 0 && offset < 14) trend[13 - offset] += 1;
        if (view.overdue) ++overdueCount;
        if (!loan.returned && loan.dueDate.isValid()
            && loan.dueDate >= today && loan.dueDate <= today.addDays(7)) {
            ++dueSoonCount;
        }
    }
    trendChart->setValues(trend);
    trendChart->setLabels(trendLabels);

    const QStringList deltas = {
        QStringLiteral("当前可借 %1 册").arg(numberText(snapshot.availableCopies)),
        QStringLiteral("共 %1 个热门分类").arg(snapshot.popularCategories.size()),
        QStringLiteral("今日借出 %1 册").arg(numberText(snapshot.todayLoans)),
        QStringLiteral("需处理 %1 条逾期").arg(overdueCount)
    };
    const QStringList emphases = {
        numberText(snapshot.availableCopies), QString(), numberText(snapshot.todayLoans),
        QString::number(overdueCount)
    };
    const int values[4] = {snapshot.totalCopies, snapshot.registeredReaders,
                           snapshot.todayLoans, overdueCount};
    for (int i = 0; i < 4; ++i) {
        if (metricCards[i]) {
            metricCards[i]->setValue(numberText(values[i]));
            metricCards[i]->setDelta(deltas.at(i), emphases.at(i), i != 3);
        }
        if (metricValues[i]) metricValues[i]->setText(numberText(values[i]));
    }

    QVector<Library::Presentation::DonutChartWidget::Segment> segments;
    const QColor colors[5] = {Tokens::Series1, Tokens::Series2, Tokens::Series3,
                              Tokens::Series4, Tokens::Series5};
    double other = 0;
    for (int i = 0; i < snapshot.popularCategories.size(); ++i) {
        const auto &entry = snapshot.popularCategories.at(i);
        if (i < 4) {
            segments.append({entry.first, double(entry.second), colors[i]});
        } else {
            other += entry.second;
        }
    }
    if (other > 0) segments.append({QStringLiteral("其他"), other, colors[4]});
    if (segments.isEmpty()) {
        segments.append({QStringLiteral("暂无分类"), 1.0, Tokens::Line});
    }
    donutChart->setSegments(segments);
    donutChart->setCenter(numberText(snapshot.totalCopies), QStringLiteral("馆藏总册数"));

    // 最新借阅记录（按借出日期倒序，最多 6 条）。
    QList<Library::Application::LoanView> latest = loanViews;
    std::stable_sort(latest.begin(), latest.end(),
                     [](const Library::Application::LoanView &a,
                        const Library::Application::LoanView &b) {
        return a.loan.borrowDate > b.loan.borrowDate;
    });
    const int pageSize = 6;
    const int pageCount = qMax(1, (latest.size() + pageSize - 1) / pageSize);
    loanPage = qBound(1, loanPage, pageCount);
    displayedLoanViews = latest.mid((loanPage - 1) * pageSize, pageSize);
    const int rows = displayedLoanViews.size();
    loanTable->setRowCount(rows);
    for (int row = 0; row < rows; ++row) {
        const auto &view = displayedLoanViews.at(row);
        const QStringList cells = {
            view.readerLabel,
            QStringLiteral("《%1》").arg(view.bookLabel),
            view.loan.borrowDate.toString(QStringLiteral("MM-dd")),
            view.loan.dueDate.toString(QStringLiteral("yyyy-MM-dd")),
            QString()
        };
        for (int column = 0; column < cells.size() - 1; ++column) {
            auto *item = new QTableWidgetItem(cells.at(column));
            item->setToolTip(cells.at(column));
            loanTable->setItem(row, column, item);
        }
        using Tone = Library::Presentation::StatusBadge::Tone;
        Tone tone = Tone::Info;
        QString text = QStringLiteral("借阅中");
        if (view.overdue) {
            tone = Tone::Err;
            text = QStringLiteral("已逾期");
        } else if (view.loan.returned) {
            tone = Tone::Ok;
            text = QStringLiteral("已归还");
        }
        auto *badge = new Library::Presentation::StatusBadge(tone, text);
        loanTable->setCellWidget(row, 4, badge);
    }
    if (rows == 0) {
        loanTable->setRowCount(1);
        auto *empty = new QTableWidgetItem(QStringLiteral("暂无借阅记录"));
        loanTable->setItem(0, 0, empty);
    }
    if (loanPager) {
        const int first = rows == 0 ? 0 : (loanPage - 1) * pageSize + 1;
        loanPager->setSummary(QStringLiteral("显示 %1-%2 / 共 %3 条")
                                  .arg(first).arg(first + rows - 1).arg(latest.size()));
        loanPager->setPage(loanPage, pageCount);
    }

    // 待处理事项：全部由应用层读模型聚合，不编造业务数据。
    auto *todoLayout = qobject_cast<QVBoxLayout *>(todoBox->layout());
    QLayoutItem *item;
    while ((item = todoLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    const auto addTodo = [this, todoLayout](const QString &glyph, const QColor &bg,
                                            const QColor &fg, const QString &title,
                                            const QString &detail, const QString &action,
                                            auto signal) {
        auto *row = makeListRow(glyph, bg, fg, title, detail);
        auto *layout = qobject_cast<QHBoxLayout *>(row->layout());
        auto *button = new QPushButton(action, row);
        button->setMinimumHeight(28);
        button->setMaximumHeight(28);
        layout->addWidget(button);
        connect(button, &QPushButton::clicked, this, signal);
        todoLayout->addWidget(row);
    };
    addTodo(QStringLiteral("!"), Tokens::DangerLight, Tokens::Danger,
            QStringLiteral("逾期图书催还"),
            QStringLiteral("%1 本逾期，需尽快联系读者").arg(overdueCount),
            QStringLiteral("处理"), [this] { emit circulationManagementRequested(); });
    addTodo(QStringLiteral("钟"), Tokens::WarningLight, Tokens::Warning,
            QStringLiteral("即将到期提醒"),
            QStringLiteral("7 天内到期 %1 条").arg(dueSoonCount),
            QStringLiteral("查看"), [this] { emit circulationManagementRequested(); });
    int uncatalogued = 0;
    for (const auto &book : snapshot.recommendedBooks) {
        if (book.isbn.isEmpty()) ++uncatalogued;
    }
    addTodo(QStringLiteral("书"), Tokens::Soft, Tokens::Primary,
            QStringLiteral("新书入库待编目"),
            QStringLiteral("%1 册推荐图书待补充 ISBN / 分类").arg(uncatalogued),
            QStringLiteral("编目"), [this] { emit bookManagementRequested(); });
    auto *syncRow = makeListRow(QStringLiteral("✓"), Tokens::SuccessLight,
                                Tokens::Success, QStringLiteral("多客户端同步已启用"),
                                QStringLiteral("远端业务变更会自动刷新本页"));
    auto *syncLayout = qobject_cast<QHBoxLayout *>(syncRow->layout());
    auto *badge = new Library::Presentation::StatusBadge(
        Library::Presentation::StatusBadge::Tone::Ok, QStringLiteral("正常"));
    syncLayout->addWidget(badge);
    todoLayout->addWidget(syncRow);
    todoLayout->addStretch(1);
}

void DashboardPage::refreshReader()
{
    if (!categories || !recommendations) return;
    const int overviewValues[4] = {
        snapshot.totalCopies, snapshot.availableCopies,
        static_cast<int>(snapshot.popularCategories.size()),
        static_cast<int>(snapshot.recommendedBooks.size())
    };
    for (int i = 0; i < 4; ++i) {
        if (readerOverviewCards[i]) readerOverviewCards[i]->setValue(numberText(overviewValues[i]));
    }
    categories->clear();
    for (const auto &entry : snapshot.popularCategories) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1 · %2 本").arg(entry.first).arg(numberText(entry.second)),
            categories);
        item->setData(Qt::UserRole, entry.first);
        item->setToolTip(QStringLiteral("浏览“%1”分类").arg(entry.first));
    }

    recommendations->clear();
    for (const auto &book : snapshot.recommendedBooks) {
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

    if (readerNotice) {
        int dueSoon = 0;
        const QDate today = QDate::currentDate();
        for (const auto &view : loanViews) {
            if (!view.loan.returned && view.loan.dueDate.isValid()
                && view.loan.dueDate >= today && view.loan.dueDate <= today.addDays(3)) {
                ++dueSoon;
            }
        }
        readerNotice->setProperty("tone", dueSoon > 0 ? QStringLiteral("warn")
                                                      : QStringLiteral("ok"));
        readerNotice->style()->unpolish(readerNotice);
        readerNotice->style()->polish(readerNotice);
        readerNotice->setText(dueSoon > 0
            ? QStringLiteral("你有 %1 本图书将在 3 天内到期，记得及时归还或续借。").arg(dueSoon)
            : QStringLiteral("当前没有逾期图书，信用状态正常。"));
    }
}
