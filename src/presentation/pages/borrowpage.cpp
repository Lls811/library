#include "presentation/pages/borrowpage.h"

#include "presentation/widgets/confirmdialog.h"
#include "presentation/widgets/statcard.h"
#include "presentation/widgets/tablekit.h"
#include "presentation/style/styletokens.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QCursor>
#include <QDate>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHash>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace Library::Presentation {
namespace {

QPushButton *makeButton(const QString &text, const QString &kind = {})
{
    auto *button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    if (!kind.isEmpty()) button->setProperty("kind", kind);
    return button;
}

QTableWidget *makeTable(const QStringList &headers, bool sortable = false)
{
    auto *table = new QTableWidget;
    table->setColumnCount(static_cast<int>(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    // 这些表格的状态列是 cellWidget，禁止表头排序以免徽标与行数据错位。
    TableKit::apply(table, sortable);
    return table;
}

QString stateText(ReservationState state)
{
    switch (state) {
    case ReservationState::Waiting:
        return QStringLiteral("排队中");
    case ReservationState::Ready:
        return QStringLiteral("待取书");
    case ReservationState::Fulfilled:
        return QStringLiteral("已借出");
    case ReservationState::Cancelled:
        return QStringLiteral("已取消");
    }
    return QStringLiteral("未知");
}

} // namespace

BorrowPage::BorrowPage(Application::ILoanFacade &service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), service(service)
{
    buildUi();
    if (loadOnCreate) applySession();
}

void BorrowPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    pageTitle = new QLabel(QStringLiteral("我的图书馆"));
    pageTitle->setObjectName(QStringLiteral("pageTitle"));
    pageSubtitle = new QLabel;
    // 页标题下方不再放「办理借阅、归还…」这类说明小字（读者端与馆员端都不显示）。
    pageSubtitle->setObjectName(QStringLiteral("pageSubtitle"));
    pageSubtitle->hide();
    root->addWidget(pageTitle);
    root->addWidget(pageSubtitle);

    readerSummaryPanel = new QWidget;
    readerSummaryPanel->setObjectName(QStringLiteral("myLibrarySummary"));
    auto *summaryGrid = new QGridLayout(readerSummaryPanel);
    summaryGrid->setContentsMargins(0, 0, 0, 0);
    summaryGrid->setHorizontalSpacing(12);
    summaryGrid->setVerticalSpacing(12);
    const QStringList summaryCaptions = {
        QStringLiteral("当前借阅"), QStringLiteral("即将到期"),
        QStringLiteral("逾期未还"), QStringLiteral("当前可借")
    };
    const QStringList valueNames = {
        QStringLiteral("myLibraryCurrentLoans"),
        QStringLiteral("myLibraryDueSoon"),
        QStringLiteral("myLibraryOverdue"),
        QStringLiteral("myLibraryAvailable")
    };
    for (int column = 0; column < summaryCaptions.size(); ++column) {
        auto *card = new StatCard;
        card->setMinimumHeight(88);
        card->setCaption(summaryCaptions.at(column));
        card->setValueObjectName(valueNames.at(column));
        // 读者端概览卡片只保留「标题 + 数值」，不使用单字图标块与下方说明小字。
        if (column == 2) card->setTone(StatCard::Tone::Alert);
        readerSummaryValues[column] = card->findChild<QLabel *>(valueNames.at(column));
        summaryGrid->addWidget(card, 0, column);
    }
    root->addWidget(readerSummaryPanel);

    tabs = new QTabWidget;
    tabs->setObjectName(QStringLiteral("borrowTabs"));
    root->addWidget(tabs);

    // ---------- 借阅记录 ----------
    auto *loanTab = new QWidget;
    auto *loanLayout = new QVBoxLayout(loanTab);
    loanLayout->setSpacing(10);

    // 馆员端筛选行：仅保留关键词/状态/刷新/清除筛选，不含任何代办借还控件。
    filterRowWidget = new QWidget;
    filterRowWidget->setObjectName(QStringLiteral("loanFilterRow"));
    auto *filterRow = new QHBoxLayout(filterRowWidget);
    filterRow->setContentsMargins(0, 0, 0, 0);
    searchEdit = new QLineEdit;
    searchEdit->setObjectName(QStringLiteral("searchEdit"));
    searchEdit->setPlaceholderText("按读者姓名/编号、书名/编号搜索");
    searchEdit->setClearButtonEnabled(true);
    statusFilter = new QComboBox;
    statusFilter->setObjectName(QStringLiteral("statusFilter"));
    statusFilter->addItem(QStringLiteral("全部状态"), 0);
    statusFilter->addItem(QStringLiteral("借阅中"), 1);
    statusFilter->addItem(QStringLiteral("已逾期"), 2);
    statusFilter->addItem(QStringLiteral("已归还"), 3);
    statusFilter->addItem(QStringLiteral("即将到期（7 天内）"), 4);
    statusFilter->addItem(QStringLiteral("当前借阅"), Application::BorrowQuery::CurrentLoans);
    auto *refreshButton = makeButton(QStringLiteral("刷新"), QStringLiteral("ghost"));
    auto *clearFiltersButton = makeButton(QStringLiteral("清除筛选"));
    clearFiltersButton->setObjectName(QStringLiteral("clearLoanFilters"));
    clearFiltersButton->setProperty("kind", QStringLiteral("ghost"));
    filterRow->addWidget(searchEdit, 1);
    filterRow->addWidget(statusFilter);
    filterRow->addWidget(refreshButton);
    filterRow->addWidget(clearFiltersButton);

    borrowControlsRow = new QWidget;
    borrowControlsRow->setObjectName(QStringLiteral("borrowControlsRow"));
    auto *borrowRow = new QHBoxLayout(borrowControlsRow);
    borrowRow->setContentsMargins(0, 0, 0, 0);
    readerSelectorLabel = new QLabel(QStringLiteral("选择读者"));
    readerCombo = new QComboBox;
    readerCombo->setObjectName(QStringLiteral("readerCombo"));
    readerCombo->setMinimumWidth(160);
    readerCombo->setEditable(true);
    readerCombo->setInsertPolicy(QComboBox::NoInsert);
    bookSelectorLabel = new QLabel(QStringLiteral("选择图书"));
    bookCombo = new QComboBox;
    bookCombo->setObjectName(QStringLiteral("bookCombo"));
    bookCombo->setMinimumWidth(240);
    bookCombo->setEditable(true);
    bookCombo->setInsertPolicy(QComboBox::NoInsert);
    borrowButton = makeButton(QStringLiteral("办理借阅"));
    borrowButton->setObjectName(QStringLiteral("primaryButton"));
    borrowButton->setProperty("kind", QStringLiteral("primary"));
    borrowRow->addWidget(readerSelectorLabel);
    borrowRow->addWidget(readerCombo, 1);
    borrowRow->addWidget(bookSelectorLabel);
    borrowRow->addWidget(bookCombo, 2);
    borrowRow->addWidget(borrowButton);

    // 主操作条：读者端是归还/续借，馆员端只发送图书借阅到期提醒。
    loanActionBar = new QFrame;
    loanActionBar->setObjectName(QStringLiteral("loanActionBar"));
    loanActionBar->setAttribute(Qt::WA_StyledBackground, true);
    auto *selectedActions = new QHBoxLayout(loanActionBar);
    selectedActions->setContentsMargins(12, 8, 12, 8);
    selectedActions->setSpacing(10);
    loanActionTitle = new QLabel(QStringLiteral("借阅操作"));
    loanActionTitle->setObjectName(QStringLiteral("uiSectionTitle"));
    loanActionTitle->setStyleSheet(QStringLiteral("font-size:14px;"));
    loanActionHint = new QLabel(QStringLiteral("选中一条借阅记录后可归还或续借"));
    loanActionHint->setObjectName(QStringLiteral("uiMuted"));
    loanActionHint->hide();
    returnButton = makeButton(QStringLiteral("归还所选记录"), QStringLiteral("primary"));
    returnButton->setObjectName(QStringLiteral("returnButton"));
    returnButton->setMinimumHeight(38);
    returnButton->setMinimumWidth(150);
    returnButton->setToolTip(QStringLiteral("归还当前选中的借阅记录"));
    renewButton = makeButton(QStringLiteral("续借所选记录"), QStringLiteral("secondary"));
    renewButton->setObjectName(QStringLiteral("renewButton"));
    renewButton->setMinimumHeight(38);
    renewButton->setMinimumWidth(150);
    remindButton = makeButton(QStringLiteral("发送图书借阅到期提醒"), QStringLiteral("primary"));
    remindButton->setObjectName(QStringLiteral("remindButton"));
    remindButton->setMinimumHeight(38);
    remindButton->setMinimumWidth(210);
    remindButton->setToolTip(
        QStringLiteral("汇总 7 天内到期与已逾期的借阅，向读者发布到期提醒"));
    selectedActions->addWidget(loanActionTitle);
    selectedActions->addWidget(loanActionHint);
    selectedActions->addStretch();
    selectedActions->addWidget(remindButton);
    selectedActions->addWidget(returnButton);
    selectedActions->addWidget(renewButton);

    loanTable = makeTable({QStringLiteral("读者"), QStringLiteral("图书"),
                           QStringLiteral("借书日期"), QStringLiteral("应还日期"),
                           QStringLiteral("续借"), QStringLiteral("状态"),
                           QStringLiteral("罚金")});
    loanTable->setObjectName(QStringLiteral("loanTable"));
    // 状态列含「已逾期 N 天」等较长徽标，留足宽度避免被挤压重叠。
    loanTable->setColumnWidth(5, 150);
    summaryLabel = new QLabel;
    summaryLabel->setObjectName(QStringLiteral("loanSummary"));

    loanLayout->addWidget(filterRowWidget);
    loanLayout->addWidget(borrowControlsRow);
    loanLayout->addWidget(loanActionBar);
    loanLayout->addWidget(loanTable, 1);
    loanLayout->addWidget(summaryLabel);
    TableKit::attachPager(loanLayout, loanTable, 20,
                          QStringLiteral("没有符合条件的借阅记录，试试清除筛选条件。"));
    tabs->addTab(loanTab, QStringLiteral("借阅记录"));

    // ---------- 预约队列 ----------
    auto *reservationTab = new QWidget;
    auto *reservationLayout = new QVBoxLayout(reservationTab);
    reservationLayout->setSpacing(10);

    auto *reserveRow = new QHBoxLayout;
    reserveReaderSelectorLabel = new QLabel(QStringLiteral("读者"));
    reserveReaderCombo = new QComboBox;
    reserveReaderCombo->setObjectName(QStringLiteral("reserveReaderCombo"));
    reserveReaderCombo->setMinimumWidth(160);
    reserveBookSelectorLabel = new QLabel(QStringLiteral("图书"));
    reserveBookCombo = new QComboBox;
    reserveBookCombo->setObjectName(QStringLiteral("reserveBookCombo"));
    reserveBookCombo->setMinimumWidth(240);
    reserveButton = makeButton(QStringLiteral("预约"));
    cancelButton = makeButton(QStringLiteral("取消预约"));
    reserveRow->addWidget(reserveReaderSelectorLabel);
    reserveRow->addWidget(reserveReaderCombo, 1);
    reserveRow->addWidget(reserveBookSelectorLabel);
    reserveRow->addWidget(reserveBookCombo, 2);
    reserveRow->addWidget(reserveButton);
    reserveRow->addWidget(cancelButton);

    reservationHint = new QLabel;
    reservationHint->setWordWrap(true);
    reservationTable = makeTable({QStringLiteral("编号"), QStringLiteral("读者"),
                                  QStringLiteral("图书"), QStringLiteral("预约日期"),
                                  QStringLiteral("状态"), QStringLiteral("到书日期")});
    reservationTable->setObjectName(QStringLiteral("reservationTable"));
    reservationTable->setColumnWidth(4, 170);

    reservationLayout->addLayout(reserveRow);
    reservationLayout->addWidget(reservationHint);
    reservationLayout->addWidget(reservationTable, 1);
    TableKit::attachPager(reservationLayout, reservationTable, 20,
                          QStringLiteral("预约队列为空，可在上方为读者办理预约。"));
    tabs->addTab(reservationTab, QStringLiteral("预约队列"));

    auto *historyTab = new QWidget;
    auto *historyLayout = new QVBoxLayout(historyTab);
    historyLayout->setSpacing(10);
    historyTable = makeTable({QStringLiteral("图书"), QStringLiteral("作者"),
                              QStringLiteral("借阅日期"), QStringLiteral("归还日期")});
    historyTable->setObjectName(QStringLiteral("readingHistoryTable"));
    historySummary = new QLabel;
    historySummary->setObjectName(QStringLiteral("readingHistorySummary"));
    historyLayout->addWidget(historyTable, 1);
    historyLayout->addWidget(historySummary);
    TableKit::attachPager(historyLayout, historyTable, 20,
                          QStringLiteral("还没有已归还的图书，归还后会出现在这里。"));
    tabs->addTab(historyTab, QStringLiteral("阅读历史"));

    connect(refreshButton, &QPushButton::clicked, this, &BorrowPage::refresh);
    connect(clearFiltersButton, &QPushButton::clicked, this, [this] {
        searchEdit->clear();
        statusFilter->setCurrentIndex(0);
    });
    connect(searchEdit, &QLineEdit::textChanged, this, &BorrowPage::refreshLoanTable);
    connect(statusFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BorrowPage::refreshLoanTable);
    connect(borrowButton, &QPushButton::clicked, this, &BorrowPage::borrowSelected);
    connect(remindButton, &QPushButton::clicked, this, &BorrowPage::reminderRequested);
    connect(returnButton, &QPushButton::clicked, this, &BorrowPage::returnSelected);
    connect(renewButton, &QPushButton::clicked, this, &BorrowPage::renewSelected);
    connect(reserveButton, &QPushButton::clicked, this, &BorrowPage::reserveSelected);
    connect(cancelButton, &QPushButton::clicked, this, &BorrowPage::cancelSelected);
    connect(loanTable, &QTableWidget::itemSelectionChanged,
            this, &BorrowPage::updateActionState);
    connect(reservationTable, &QTableWidget::itemSelectionChanged,
            this, &BorrowPage::updateActionState);
}

void BorrowPage::setSession(const Library::Session &newSession)
{
    session = newSession;
    applySession();
}

void BorrowPage::applySession()
{
    // 读者视图：只展示本人借阅记录并提供归还/续借。
    // 馆员视图：只展示借阅记录、筛选与到期提醒，不代办借还续借、不展示借阅历史。
    const bool reader = readerMode();
    pageTitle->setText(reader ? QStringLiteral("我的图书馆")
                              : QStringLiteral("借阅管理"));
    // 页标题下方不再有「办理借阅、归还…」这类说明小字。
    pageSubtitle->hide();
    filterRowWidget->setVisible(!reader);
    // 「选择读者 / 选择图书 / 办理借阅」整行对两端都不再提供。
    borrowControlsRow->hide();
    readerSelectorLabel->hide();
    readerCombo->hide();
    bookSelectorLabel->hide();
    bookCombo->hide();
    borrowButton->hide();

    loanActionTitle->setText(reader ? QStringLiteral("借阅操作")
                                    : QStringLiteral("借阅提醒"));
    loanActionHint->hide();
    returnButton->setVisible(reader);
    renewButton->setVisible(reader);
    remindButton->setVisible(!reader);
    summaryLabel->setVisible(!reader);
    readerSummaryPanel->setVisible(reader);
    // 我的借阅固定为「当前借阅」视图：只展示尚未归还的记录（含逾期）。
    const int currentLoansIndex = statusFilter->findData(
        static_cast<int>(Application::BorrowQuery::CurrentLoans));
    if (reader && currentLoansIndex >= 0
        && statusFilter->currentIndex() != currentLoansIndex) {
        statusFilter->setCurrentIndex(currentLoansIndex);
    } else if (!reader && statusFilter->currentIndex() != 0) {
        statusFilter->setCurrentIndex(0);
    }
    tabs->setTabText(0, reader ? QStringLiteral("我的借阅")
                               : QStringLiteral("借阅记录"));
    tabs->setTabText(2, QStringLiteral("阅读历史"));
    // 馆员端取消「借阅历史」栏；读者端保留「阅读历史」。
    tabs->setTabVisible(2, reader);
    reserveReaderSelectorLabel->setVisible(!reader);
    reserveReaderCombo->setVisible(!reader);
    searchEdit->setPlaceholderText(reader ? QStringLiteral("在本人借阅记录中搜索书名")
                                          : QStringLiteral("按读者姓名/编号、书名/编号搜索"));
    refresh();
}

void BorrowPage::refresh()
{
    // 馆员端没有「选择读者 / 选择图书」，无需再为隐藏的下拉框查询数据。
    if (readerMode()) populateLoanEditors();
    populateReservationEditors();
    refreshLoanTable();
    refreshReservationTable();
    // 馆员端没有借阅历史栏，不再查询/维护已归还记录表。
    if (readerMode()) {
        refreshHistoryTable();
    } else {
        historyTable->setRowCount(0);
        historySummary->clear();
        TableKit::sync(historyTable);
    }
    updateReaderSummary();
    updateActionState();
}

void BorrowPage::showBookLoans(int bookId)
{
    if (bookId <= 0 || readerMode()) return;
    tabs->setCurrentIndex(0);
    const bool blocked = statusFilter->blockSignals(true);
    statusFilter->setCurrentIndex(0);
    statusFilter->blockSignals(blocked);
    searchEdit->setText(QString::number(bookId));
    refresh();
}

void BorrowPage::showLoans(int status)
{
    tabs->setCurrentIndex(0);
    const int filterIndex = statusFilter->findData(status);
    statusFilter->setCurrentIndex(filterIndex >= 0 ? filterIndex : 0);
}

void BorrowPage::resetLoanFilters()
{
    // 事务成功后强制回到默认视图：否则残留的「已逾期/即将到期/关键词」筛选
    // 会让刚借到的书看起来「没有更新」，归还的书也仍停留在错误的列表里。
    const int target = readerMode()
        ? statusFilter->findData(static_cast<int>(Application::BorrowQuery::CurrentLoans))
        : 0;
    if (target >= 0 && statusFilter->currentIndex() != target) {
        statusFilter->setCurrentIndex(target);
    }
    if (!searchEdit->text().isEmpty()) {
        searchEdit->clear();
    }
}

void BorrowPage::populateLoanEditors()
{
    const int keptReader = readerCombo->currentData().toInt();
    readerCombo->clear();
    const auto readers = service.allReaders();
    if (!readers.ok) {
        emit statusMessage(readers.message);
    }
    for (const auto &reader : readers.items) {
        // 停用或黑名单读者不能借书，下拉框里直接不出现，避免先选后报错。
        if (!reader.enabled || reader.blacklisted) {
            continue;
        }
        readerCombo->addItem(QStringLiteral("%1 - %2").arg(reader.id).arg(reader.name), reader.id);
    }
    if (keptReader > 0) {
        const int index = readerCombo->findData(keptReader);
        if (index >= 0) {
            readerCombo->setCurrentIndex(index);
        }
    }

    const int keptBook = bookCombo->currentData().toInt();
    bookCombo->clear();
    const auto books = service.allBooks();
    if (!books.ok) {
        emit statusMessage(books.message);
    }
    for (const auto &book : books.items) {
        if (book.archived || book.available <= 0) {
            continue;
        }
        bookCombo->addItem(QStringLiteral("%1 - %2（可借 %3）")
                               .arg(book.id).arg(book.title).arg(book.available),
                           book.id);
    }
    if (keptBook > 0) {
        const int index = bookCombo->findData(keptBook);
        if (index >= 0) {
            bookCombo->setCurrentIndex(index);
        }
    }
}

void BorrowPage::populateReservationEditors()
{
    const int keptReader = reserveReaderCombo->currentData().toInt();
    reserveReaderCombo->clear();
    const auto readers = service.allReaders();
    if (!readers.ok) {
        emit statusMessage(readers.message);
    }
    for (const auto &reader : readers.items) {
        if (!reader.enabled || reader.blacklisted) {
            continue;
        }
        reserveReaderCombo->addItem(QStringLiteral("%1 - %2").arg(reader.id).arg(reader.name),
                                    reader.id);
    }
    if (keptReader > 0) {
        const int index = reserveReaderCombo->findData(keptReader);
        if (index >= 0) {
            reserveReaderCombo->setCurrentIndex(index);
        }
    }

    const int keptBook = reserveBookCombo->currentData().toInt();
    reserveBookCombo->clear();
    const auto books = service.allBooks();
    if (!books.ok) {
        emit statusMessage(books.message);
    }
    for (const auto &book : books.items) {
        // 只有借空的图书才需要预约；有库存的直接借阅。
        if (book.archived || book.available > 0) {
            continue;
        }
        reserveBookCombo->addItem(QStringLiteral("%1 - %2（可借 0）")
                                      .arg(book.id).arg(book.title),
                                  book.id);
    }
    if (keptBook > 0) {
        const int index = reserveBookCombo->findData(keptBook);
        if (index >= 0) {
            reserveBookCombo->setCurrentIndex(index);
        }
    }

    reservationHint->setText(reserveBookCombo->count() > 0
        ? QStringLiteral("归还后按预约先后自动通知取书；待取书的预约会让出后面排队的名额。")
        : QStringLiteral("当前没有可预约的图书（有库存的图书可以直接借阅）。"));
}

void BorrowPage::refreshLoanTable()
{
    BorrowQuery query;
    query.keyword = searchEdit->text();
    const int selectedStatus = statusFilter->currentData().toInt();
    query.status = selectedStatus;
    query.readerId = readerMode() ? currentReaderId() : 0;

    const auto result = service.searchLoans(session, query);
    if (!result.ok) {
        loanRows.clear();
        loanTable->setRowCount(0);
        TableKit::sync(loanTable);
        summaryLabel->setText(result.message + QStringLiteral("  ·  点「刷新」重试"));
        emit statusMessage(result.message);
        updateActionState();
        return;
    }
    loanRows = result.items;
    const int count = static_cast<int>(loanRows.size());
    loanTable->setRowCount(count);
    for (int row = 0; row < count; ++row) {
        const auto &view = loanRows.at(row);
        loanTable->setItem(row, 0, new QTableWidgetItem(view.readerLabel));
        loanTable->setItem(row, 1, new QTableWidgetItem(view.bookLabel));
        loanTable->setItem(row, 2, new QTableWidgetItem(
            view.loan.borrowDate.toString(QStringLiteral("yyyy-MM-dd"))));
        loanTable->setItem(row, 3, new QTableWidgetItem(
            view.loan.dueDate.toString(QStringLiteral("yyyy-MM-dd"))));
        loanTable->setItem(row, 4, new QTableWidgetItem(QString::number(view.loan.renewCount)));
        TableKit::setBadge(loanTable, row, 5,
            view.overdue ? StatusBadge::Tone::Err
                         : (view.loan.returnDate.isValid() ? StatusBadge::Tone::Ok
                                                          : StatusBadge::Tone::Info),
            view.statusText());
        loanTable->setItem(row, 6, new QTableWidgetItem(view.fineText()));
        TableKit::setRowKey(loanTable, row, row);
    }

    const int filterId = readerMode() ? currentReaderId() : 0;
    if (count == 0) {
        summaryLabel->setText(query.keyword.trimmed().isEmpty() && selectedStatus == 0
                                  ? QStringLiteral("暂无借阅记录。")
                                  : QStringLiteral("没有符合筛选条件的记录；可清除关键词或选择“全部状态”。"));
    } else {
        const auto overview = service.overview(session, filterId);
        if (overview.ok) {
            const auto &value = overview.items.first();
            summaryLabel->setText(QStringLiteral("当前借出 %1 册 · 逾期 %2 条 · 列表 %3 条")
                                      .arg(value.activeLoans)
                                      .arg(value.overdueLoans)
                                      .arg(count));
        } else {
            summaryLabel->setText(overview.message);
        }
    }

    if (count > 0 && loanTable->currentRow() < 0) {
        loanTable->selectRow(0);
    }
    TableKit::sync(loanTable);
    updateActionState();
}

void BorrowPage::refreshReservationTable()
{
    const auto reservationResult =
        service.reservations(session, readerMode() ? currentReaderId() : 0);
    if (!reservationResult.ok) {
        reservationRows.clear();
        reservationTable->setRowCount(0);
        TableKit::sync(reservationTable);
        reservationHint->setText(reservationResult.message);
        emit statusMessage(reservationResult.message);
        updateActionState();
        return;
    }
    reservationRows = reservationResult.items;
    const int count = static_cast<int>(reservationRows.size());
    reservationTable->setRowCount(count);
    for (int row = 0; row < count; ++row) {
        const auto &reservation = reservationRows.at(row);
        reservationTable->setItem(row, 0, new QTableWidgetItem(QString::number(reservation.id)));
        reservationTable->setItem(row, 1, new QTableWidgetItem(
            service.readerLabel(reservation.readerId)));
        reservationTable->setItem(row, 2, new QTableWidgetItem(
            service.bookLabel(reservation.bookId)));
        reservationTable->setItem(row, 3, new QTableWidgetItem(
            reservation.createdDate.toString(QStringLiteral("yyyy-MM-dd"))));
        const auto text = stateText(reservation.state);
        TableKit::setBadge(reservationTable, row, 4,
            reservation.state == ReservationState::Ready ? StatusBadge::Tone::Warn
                : (reservation.state == ReservationState::Waiting
                       ? StatusBadge::Tone::Info : StatusBadge::Tone::Gray),
            reservation.state == ReservationState::Waiting
                ? QStringLiteral("%1（第 %2 位）")
                      .arg(text).arg(service.queuePosition(reservation.bookId, reservation.id))
                : text);
        reservationTable->setItem(row, 5, new QTableWidgetItem(
            reservation.readyDate.isValid()
                ? reservation.readyDate.toString(QStringLiteral("yyyy-MM-dd"))
                : QStringLiteral("—")));
        TableKit::setRowKey(reservationTable, row, row);
    }

    if (count > 0 && reservationTable->currentRow() < 0) {
        reservationTable->selectRow(0);
    }
    TableKit::sync(reservationTable);
    updateActionState();
}

void BorrowPage::refreshHistoryTable()
{
    BorrowQuery query;
    query.status = 3;
    query.readerId = readerMode() ? currentReaderId() : 0;
    const auto historyResult = service.searchLoans(session, query);
    if (!historyResult.ok) {
        historyTable->setRowCount(0);
        TableKit::sync(historyTable);
        historySummary->setText(historyResult.message);
        emit statusMessage(historyResult.message);
        return;
    }
    auto history = historyResult.items;
    std::sort(history.begin(), history.end(), [](const LoanView &left, const LoanView &right) {
        if (left.loan.returnDate != right.loan.returnDate) {
            return left.loan.returnDate > right.loan.returnDate;
        }
        return left.loan.borrowDate > right.loan.borrowDate;
    });
    const auto books = service.allBooks();
    QHash<int, QString> authors;
    if (books.ok) {
        for (const auto &book : books.items) authors.insert(book.id, book.author);
    }

    historyTable->setRowCount(history.size());
    for (int row = 0; row < history.size(); ++row) {
        const auto &entry = history.at(row);
        const QString author = authors.value(entry.loan.bookId);
        historyTable->setItem(row, 0, new QTableWidgetItem(entry.bookLabel));
        historyTable->setItem(row, 1, new QTableWidgetItem(
            author.isEmpty() ? QStringLiteral("—") : author));
        historyTable->setItem(row, 2, new QTableWidgetItem(
            entry.loan.borrowDate.toString(QStringLiteral("yyyy-MM-dd"))));
        historyTable->setItem(row, 3, new QTableWidgetItem(
            entry.loan.returnDate.toString(QStringLiteral("yyyy-MM-dd"))));
    }
    historySummary->setText(history.isEmpty()
        ? QStringLiteral("暂无已归还图书。")
        : QStringLiteral("共 %1 条已归还借阅记录").arg(history.size()));
    TableKit::sync(historyTable);
}

void BorrowPage::updateReaderSummary()
{
    if (!readerMode()) {
        return;
    }

    const auto result = service.overview(session, currentReaderId());
    if (!result.ok) {
        for (auto *value : readerSummaryValues) {
            if (value) value->setText(QStringLiteral("--"));
        }
        emit statusMessage(result.message);
        return;
    }
    const auto &overview = result.items.first();
    readerSummaryValues[0]->setText(QString::number(overview.activeLoans));
    readerSummaryValues[1]->setText(QString::number(overview.dueSoonLoans));
    readerSummaryValues[2]->setText(QString::number(overview.overdueLoans));
    readerSummaryValues[3]->setText(QString::number(overview.availableCopies));
}

bool BorrowPage::selectedLoan(Loan &loan) const
{
    const int row = loanTable->currentRow();
    // 用行键定位领域数据，行序被排序或分页改变后仍能命中正确记录。
    const int key = TableKit::rowKey(loanTable, row);
    if (key < 0 || key >= static_cast<int>(loanRows.size())) {
        return false;
    }
    loan = loanRows.at(key).loan;
    return true;
}

bool BorrowPage::selectedReservation(Reservation &reservation) const
{
    const int row = reservationTable->currentRow();
    const int key = TableKit::rowKey(reservationTable, row);
    if (key < 0 || key >= static_cast<int>(reservationRows.size())) {
        return false;
    }
    reservation = reservationRows.at(key);
    return true;
}

void BorrowPage::updateActionState()
{
    Loan loan;
    const bool hasLoan = selectedLoan(loan);
    const bool active = hasLoan && !loan.returned;
    returnButton->setEnabled(active);
    renewButton->setEnabled(active);

    borrowButton->setEnabled(readerMode() && currentReaderId() > 0 && bookCombo->count() > 0);

    Reservation reservation;
    const bool hasReservation = selectedReservation(reservation);
    cancelButton->setEnabled(hasReservation
                             && (reservation.state == ReservationState::Waiting
                                 || reservation.state == ReservationState::Ready));
    reserveButton->setEnabled(reserveBookCombo->count() > 0);
}

void BorrowPage::handleResult(const OperationResult &result, const QString &failureTitle)
{
    if (result.ok) {
        emit statusMessage(result.message);
        return;
    }
    QMessageBox::warning(this, failureTitle, result.message);
}

OperationResult BorrowPage::borrow(int readerId, int bookId)
{
    const auto result = service.borrowBook(session, readerId, bookId);
    if (!result.ok) {
        return result;
    }
    emit auditRequested(QStringLiteral("借书"),
                        service.readerLabel(readerId) + " -> " + service.bookLabel(bookId));
    emit statusMessage(result.message);
    emit loansChanged();
    emit reservationsChanged();
    resetLoanFilters();
    refresh();
    return result;
}

OperationResult BorrowPage::reserve(int readerId, int bookId)
{
    const auto result = service.reserveBook(session, readerId, bookId);
    if (!result.ok) {
        return result;
    }
    emit auditRequested(QStringLiteral("预约"),
                        service.readerLabel(readerId) + " -> " + service.bookLabel(bookId));
    emit statusMessage(result.message);
    emit reservationsChanged();
    refresh();
    return result;
}

void BorrowPage::borrowSelected()
{
    if (!readerMode()) return; // 馆员端不代办借阅
    const int readerId = currentReaderId();
    const int bookId = bookCombo->currentData().toInt();
    if (readerId <= 0) {
        emit statusMessage(QStringLiteral("请先选择读者。"));
        return;
    }
    if (bookId <= 0) {
        emit statusMessage(QStringLiteral("请先选择可借的图书。"));
        return;
    }

    const auto result = borrow(readerId, bookId);
    if (!result.ok) {
        handleResult(result, QStringLiteral("借阅失败"));
    }
}

void BorrowPage::setRequireReturnConfirmation(bool enabled)
{
    requireReturnConfirmation = enabled;
}

void BorrowPage::returnSelected()
{
    if (!readerMode()) return; // 馆员端不代办归还
    Loan loan;
    if (!selectedLoan(loan)) {
        emit statusMessage(QStringLiteral("请先选择一条借阅记录。"));
        return;
    }
    if (requireReturnConfirmation
        && !ConfirmDialog::ask(this, QStringLiteral("归还确认"),
                               QStringLiteral("确认将《%1》标记为已归还？此操作不可撤销。")
                                   .arg(service.bookLabel(loan.bookId)),
                               QStringLiteral("确认归还"), true)) {
        return;
    }

    const auto result = service.returnBook(session, loan.readerId, loan.bookId);
    handleResult(result, QStringLiteral("归还失败"));
    if (!result.ok) {
        return;
    }
    emit auditRequested(QStringLiteral("还书"),
                        service.readerLabel(loan.readerId) + " -> " + service.bookLabel(loan.bookId));
    emit loansChanged();
    emit reservationsChanged();
    resetLoanFilters();
    refresh();
}

void BorrowPage::renewSelected()
{
    if (!readerMode()) return; // 馆员端不代办续借
    Loan loan;
    if (!selectedLoan(loan)) {
        emit statusMessage(QStringLiteral("请先选择一条借阅记录。"));
        return;
    }

    const auto result = service.renewBook(session, loan.readerId, loan.bookId);
    handleResult(result, QStringLiteral("续借失败"));
    if (!result.ok) {
        return;
    }
    emit auditRequested(QStringLiteral("续借"),
                        service.readerLabel(loan.readerId) + " -> " + service.bookLabel(loan.bookId));
    emit loansChanged();
    resetLoanFilters();
    refresh();
}

void BorrowPage::reserveSelected()
{
    const int readerId = readerMode() ? currentReaderId()
                                      : reserveReaderCombo->currentData().toInt();
    const int bookId = reserveBookCombo->currentData().toInt();
    if (readerId <= 0) {
        emit statusMessage(QStringLiteral("请先选择读者。"));
        return;
    }
    if (bookId <= 0) {
        emit statusMessage(QStringLiteral("当前没有可预约的图书。"));
        return;
    }

    const auto result = service.reserveBook(session, readerId, bookId);
    handleResult(result, QStringLiteral("预约失败"));
    if (!result.ok) {
        return;
    }
    emit auditRequested(QStringLiteral("预约"),
                        service.readerLabel(readerId) + " -> " + service.bookLabel(bookId));
    emit reservationsChanged();
    refresh();
}

void BorrowPage::cancelSelected()
{
    Reservation reservation;
    if (!selectedReservation(reservation)) {
        emit statusMessage(QStringLiteral("请先选择一条预约记录。"));
        return;
    }

    const auto result = service.cancelReservation(session, reservation.id);
    handleResult(result, QStringLiteral("取消失败"));
    if (!result.ok) {
        return;
    }
    emit auditRequested(QStringLiteral("取消预约"),
                        service.readerLabel(reservation.readerId) + " -> "
                            + service.bookLabel(reservation.bookId));
    emit reservationsChanged();
    refresh();
}

} // namespace Library::Presentation
