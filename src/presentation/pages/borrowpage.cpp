#include "presentation/pages/borrowpage.h"

#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QComboBox>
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

QPushButton *makeButton(const QString &text)
{
    auto *button = new QPushButton(text);
    button->setMinimumHeight(32);
    return button;
}

QTableWidget *makeTable(const QStringList &headers)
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

BorrowPage::BorrowPage(Application::LoanApplicationService &service, QWidget *parent)
    : QWidget(parent), service(service)
{
    buildUi();
    applySession();
}

void BorrowPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);

    pageTitle = new QLabel(QStringLiteral("我的图书馆"));
    pageTitle->setObjectName(QStringLiteral("pageTitle"));
    pageSubtitle = new QLabel(
        QStringLiteral("管理当前借阅、预约，并查看已归还图书的阅读历史。"));
    pageSubtitle->setStyleSheet(QStringLiteral("color:#6B7778;"));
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
        auto *card = new QFrame;
        card->setObjectName(QStringLiteral("myLibrarySummaryCard"));
        card->setStyleSheet(QStringLiteral(
            "QFrame#myLibrarySummaryCard{background:white;border:1px solid #DDE6E9;"
            "border-radius:10px;}"));
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(12, 10, 12, 10);
        cardLayout->addWidget(new QLabel(summaryCaptions.at(column)));
        readerSummaryValues[column] = new QLabel(QStringLiteral("0"));
        readerSummaryValues[column]->setObjectName(valueNames.at(column));
        readerSummaryValues[column]->setStyleSheet(
            QStringLiteral("font-size:22px;font-weight:700;color:#176F82;"));
        cardLayout->addWidget(readerSummaryValues[column]);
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

    auto *filterRow = new QHBoxLayout;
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
    auto *refreshButton = makeButton(QStringLiteral("刷新"));
    auto *clearFiltersButton = makeButton(QStringLiteral("清除筛选"));
    clearFiltersButton->setObjectName(QStringLiteral("clearLoanFilters"));
    filterRow->addWidget(searchEdit, 1);
    filterRow->addWidget(statusFilter);
    filterRow->addWidget(refreshButton);
    filterRow->addWidget(clearFiltersButton);

    auto *borrowRow = new QHBoxLayout;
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
    borrowRow->addWidget(readerSelectorLabel);
    borrowRow->addWidget(readerCombo, 1);
    borrowRow->addWidget(bookSelectorLabel);
    borrowRow->addWidget(bookCombo, 2);
    borrowRow->addWidget(borrowButton);

    auto *selectedActions = new QHBoxLayout;
    selectedActions->addWidget(new QLabel(QStringLiteral("所选借阅记录：")));
    returnButton = makeButton(QStringLiteral("归还所选记录"));
    returnButton->setObjectName(QStringLiteral("returnButton"));
    renewButton = makeButton(QStringLiteral("续借所选记录"));
    selectedActions->addWidget(returnButton);
    selectedActions->addWidget(renewButton);
    selectedActions->addStretch();
    borrowRow->addWidget(returnButton);
    borrowRow->addWidget(renewButton);

    loanTable = makeTable({QStringLiteral("读者"), QStringLiteral("图书"),
                           QStringLiteral("借书日期"), QStringLiteral("应还日期"),
                           QStringLiteral("续借"), QStringLiteral("状态"),
                           QStringLiteral("罚金")});
    loanTable->setObjectName(QStringLiteral("loanTable"));
    summaryLabel = new QLabel;
    summaryLabel->setObjectName(QStringLiteral("loanSummary"));

    loanLayout->addLayout(filterRow);
    loanLayout->addLayout(borrowRow);
    loanLayout->addLayout(selectedActions);
    loanLayout->addWidget(loanTable, 1);
    loanLayout->addWidget(summaryLabel);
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

    reservationLayout->addLayout(reserveRow);
    reservationLayout->addWidget(reservationHint);
    reservationLayout->addWidget(reservationTable, 1);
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
    // 读者视图：隐藏“替谁办理”的下拉框，所有操作默认针对本人。
    const bool reader = readerMode();
    pageTitle->setText(reader ? QStringLiteral("我的图书馆")
                              : QStringLiteral("借阅管理"));
    pageSubtitle->setText(reader
        ? QStringLiteral("查看个人借阅状态、管理预约，并回顾已归还图书。")
        : QStringLiteral("办理借阅、归还、续借和预约，并查询读者借阅历史。"));
    readerSummaryPanel->setVisible(reader);
    tabs->setTabText(0, reader ? QStringLiteral("我的借阅")
                               : QStringLiteral("借阅记录"));
    tabs->setTabText(2, reader ? QStringLiteral("阅读历史")
                               : QStringLiteral("借阅历史"));
    readerSelectorLabel->setVisible(!reader);
    readerCombo->setVisible(!reader);
    reserveReaderSelectorLabel->setVisible(!reader);
    reserveReaderCombo->setVisible(!reader);
    searchEdit->setPlaceholderText(reader ? QStringLiteral("在本人借阅记录中搜索书名")
                                          : QStringLiteral("按读者姓名/编号、书名/编号搜索"));
    refresh();
}

void BorrowPage::refresh()
{
    populateLoanEditors();
    populateReservationEditors();
    refreshLoanTable();
    refreshReservationTable();
    refreshHistoryTable();
    updateReaderSummary();
    updateActionState();
}

void BorrowPage::showLoans(int status)
{
    tabs->setCurrentIndex(0);
    const int filterIndex = statusFilter->findData(status);
    statusFilter->setCurrentIndex(filterIndex >= 0 ? filterIndex : 0);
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
        summaryLabel->setText(result.message);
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
        auto *statusItem = new QTableWidgetItem(view.statusText());
        if (view.overdue) {
            statusItem->setForeground(QBrush(QColor(QStringLiteral("#B23B3B"))));
        }
        loanTable->setItem(row, 5, statusItem);
        loanTable->setItem(row, 6, new QTableWidgetItem(view.fineText()));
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
    updateActionState();
}

void BorrowPage::refreshReservationTable()
{
    const auto reservationResult =
        service.reservations(session, readerMode() ? currentReaderId() : 0);
    if (!reservationResult.ok) {
        reservationRows.clear();
        reservationTable->setRowCount(0);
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
        auto *stateItem = new QTableWidgetItem(
            reservation.state == ReservationState::Waiting
                ? QStringLiteral("%1（第 %2 位）")
                      .arg(text)
                      .arg(service.queuePosition(reservation.bookId, reservation.id))
                : text);
        if (reservation.state == ReservationState::Ready) {
            stateItem->setForeground(QBrush(QColor(QStringLiteral("#1F6B4A"))));
        }
        reservationTable->setItem(row, 4, stateItem);
        reservationTable->setItem(row, 5, new QTableWidgetItem(
            reservation.readyDate.isValid()
                ? reservation.readyDate.toString(QStringLiteral("yyyy-MM-dd"))
                : QStringLiteral("—")));
    }

    if (count > 0 && reservationTable->currentRow() < 0) {
        reservationTable->selectRow(0);
    }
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
    if (row < 0 || row >= static_cast<int>(loanRows.size())) {
        return false;
    }
    loan = loanRows.at(row).loan;
    return true;
}

bool BorrowPage::selectedReservation(Reservation &reservation) const
{
    const int row = reservationTable->currentRow();
    if (row < 0 || row >= static_cast<int>(reservationRows.size())) {
        return false;
    }
    reservation = reservationRows.at(row);
    return true;
}

void BorrowPage::updateActionState()
{
    Loan loan;
    const bool hasLoan = selectedLoan(loan);
    const bool active = hasLoan && !loan.returned;
    returnButton->setEnabled(active);
    renewButton->setEnabled(active);

    const bool hasReader = readerMode() ? currentReaderId() > 0 : readerCombo->count() > 0;
    borrowButton->setEnabled(hasReader && bookCombo->count() > 0);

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
    const int readerId = readerMode() ? currentReaderId() : readerCombo->currentData().toInt();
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

void BorrowPage::returnSelected()
{
    Loan loan;
    if (!selectedLoan(loan)) {
        emit statusMessage(QStringLiteral("请先选择一条借阅记录。"));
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
    refresh();
}

void BorrowPage::renewSelected()
{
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
