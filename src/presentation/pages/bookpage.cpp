#include "presentation/pages/bookpage.h"
#include "presentation/widgets/confirmdialog.h"
#include "presentation/widgets/tablekit.h"
#include "presentation/widgets/bookcover.h"
#include "presentation/style/styletokens.h"

#include <QBrush>
#include <QCheckBox>
#include <QColor>
#include <QCursor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

namespace Library::Presentation {

using Application::BookQuery;

namespace {

QPushButton *makeButton(const QString &text, const QString &kind = {})
{
    auto *button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    if (!kind.isEmpty()) button->setProperty("kind", kind);
    return button;
}

} // namespace

BookPage::BookPage(Application::IBookFacade &service, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), bookService(service)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    // 第一行：搜索与筛选条件。
    auto *filters = new QHBoxLayout;
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText(QStringLiteral("书名、作者、分类、出版社、ISBN 或编号"));
    searchEdit->setClearButtonEnabled(true);

    kindFilter = new QComboBox;
    kindFilter->setMinimumWidth(150);

    availableOnly = new QCheckBox(QStringLiteral("仅显示可借"));
    showArchived = new QCheckBox(QStringLiteral("显示已下架"));

    auto *queryButton = makeButton(QStringLiteral("查询"));
    auto *refreshButton = makeButton(QStringLiteral("刷新"), QStringLiteral("ghost"));

    filters->addWidget(new QLabel(QStringLiteral("搜索")));
    filters->addWidget(searchEdit, 1);
    filters->addWidget(kindFilter);
    filters->addWidget(availableOnly);
    filters->addWidget(showArchived);
    filters->addWidget(queryButton);
    filters->addWidget(refreshButton);
    layout->addLayout(filters);

    // 第二行：库存汇总和写操作按钮。
    auto *actions = new QHBoxLayout;
    summaryLabel = new QLabel;
    summaryLabel->setObjectName(QStringLiteral("uiMuted"));

    addButton = makeButton(QStringLiteral("新增图书"), QStringLiteral("primary"));
    editButton = makeButton(QStringLiteral("编辑"));
    archiveButton = makeButton(QStringLiteral("下架"));
    restoreButton = makeButton(QStringLiteral("恢复上架"));
    removeButton = makeButton(QStringLiteral("删除"), QStringLiteral("danger"));

    actions->addWidget(summaryLabel);
    actions->addStretch();
    actions->addWidget(addButton);
    actions->addWidget(editButton);
    actions->addWidget(archiveButton);
    actions->addWidget(restoreButton);
    actions->addWidget(removeButton);
    layout->addLayout(actions);

    // 主体：左侧图书表格，右侧详情面板。
    table = new QTableWidget;
    table->setColumnCount(7);
    table->setHorizontalHeaderLabels({QStringLiteral("编号"), QStringLiteral("书名"),
                                      QStringLiteral("作者"), QStringLiteral("分类"),
                                      QStringLiteral("总量"), QStringLiteral("可借"),
                                      QStringLiteral("状态")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setMinimumWidth(620);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    TableKit::apply(table);

    auto *details = new QGroupBox(QStringLiteral("图书详情"));
    details->setMinimumWidth(250);
    auto *detailsLayout = new QVBoxLayout(details);
    detailsLayout->setSpacing(6);

    detailTitle = new QLabel;
    detailTitle->setWordWrap(true);
    detailTitle->setObjectName(QStringLiteral("uiHeading"));
    detailAuthor = new QLabel;
    detailKind = new QLabel;
    detailStock = new QLabel;
    detailStock->setWordWrap(true);
    detailState = new QLabel;
    detailKindInfo = new QLabel;
    detailKindInfo->setWordWrap(true);
    detailKindInfo->setObjectName(QStringLiteral("uiMuted"));

    detailsLayout->addWidget(detailTitle);
    detailsLayout->addWidget(detailAuthor);
    detailsLayout->addWidget(detailKind);
    detailsLayout->addWidget(detailStock);
    detailsLayout->addWidget(detailState);
    detailsLayout->addWidget(detailKindInfo);
    detailsLayout->addStretch();

    auto *tablePane = new QWidget;
    auto *tablePaneLayout = new QVBoxLayout(tablePane);
    tablePaneLayout->setContentsMargins(0, 0, 0, 0);
    tablePaneLayout->setSpacing(0);
    tablePaneLayout->addWidget(table, 1);
    TableKit::attachPager(tablePaneLayout, table, 20,
                          QStringLiteral("没有符合条件的图书，试试调整搜索或筛选条件。"));

    auto *splitter = new QSplitter(Qt::Horizontal);
    splitter->addWidget(tablePane);
    splitter->addWidget(details);
    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    splitter->setSizes(QList<int>{780, 260});
    layout->addWidget(splitter, 1);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("uiNoticeBar"));
    statusLabel->hide();
    layout->addWidget(statusLabel);

    connect(queryButton, &QPushButton::clicked, this, &BookPage::applyFilter);
    connect(refreshButton, &QPushButton::clicked, this, &BookPage::refresh);
    connect(searchEdit, &QLineEdit::returnPressed, this, &BookPage::applyFilter);
    connect(kindFilter, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &BookPage::applyFilter);
    connect(availableOnly, &QCheckBox::toggled, this, &BookPage::applyFilter);
    connect(showArchived, &QCheckBox::toggled, this, &BookPage::applyFilter);

    connect(addButton, &QPushButton::clicked, this, &BookPage::addBook);
    connect(editButton, &QPushButton::clicked, this, &BookPage::editBook);
    connect(archiveButton, &QPushButton::clicked, this, &BookPage::archiveBook);
    connect(restoreButton, &QPushButton::clicked, this, &BookPage::restoreBook);
    connect(removeButton, &QPushButton::clicked, this, &BookPage::removeBook);

    connect(table, &QTableWidget::itemSelectionChanged, this, &BookPage::updateDetails);
    connect(table, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        if (managementEnabled) {
            editBook();
        }
    });

    if (loadOnCreate) {
        refreshKinds();
        refresh();
    }
}

void BookPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void BookPage::setManagementEnabled(bool enabled)
{
    managementEnabled = enabled;
    QPushButton *buttons[] = {addButton, editButton, archiveButton, restoreButton, removeButton};
    for (QPushButton *button : buttons) {
        if (button != nullptr) {
            button->setEnabled(enabled);
        }
    }
}

int BookPage::selectedBookId() const
{
    if (table == nullptr || table->selectionModel() == nullptr) {
        return 0;
    }
    if (table->selectionModel()->selectedRows().isEmpty()) {
        return 0;
    }
    const int row = table->currentRow();
    if (row < 0) {
        return 0;
    }
    const auto *item = table->item(row, 0);
    return item == nullptr ? 0 : item->data(Qt::UserRole).toInt();
}

void BookPage::refresh()
{
    BookQuery query;
    query.keyword = searchEdit->text();
    query.kindName = kindFilter->currentData().toString();
    query.onlyAvailable = availableOnly->isChecked();
    query.includeArchived = showArchived->isChecked();

    const int keepId = selectedBookId();
    const auto found = bookService.searchBooks(query, PageRequest{1, PageRequest::MaximumPageSize});
    if (!found.ok) {
        TableKit::notice(statusLabel, QStringLiteral("err"),
                         found.message + QStringLiteral("  ·  点「刷新」重试"));
        return;
    }
    TableKit::notice(statusLabel, QStringLiteral("info"), QString());
    fillTable(found.items);
    TableKit::sync(table);
    if (keepId > 0) {
        focusBook(keepId);
    }
    updateSummary();
    updateDetails();
}

void BookPage::refreshKinds()
{
    const auto current = kindFilter->currentData().toString();
    const bool signalsBlocked = kindFilter->blockSignals(true);

    kindFilter->clear();
    kindFilter->addItem(QStringLiteral("全部分类"), QString());

    // kinds 表中的分类优先，停用的分类也保留在筛选列表里并标注状态。
    const auto kindsResult = bookService.queryKinds(false);
    if (!kindsResult.ok) {
        TableKit::notice(statusLabel, QStringLiteral("err"), kindsResult.message);
        kindFilter->blockSignals(signalsBlocked);
        return;
    }
    for (const auto &kind : kindsResult.items) {
        const auto text = kind.enabled
                              ? kind.name
                              : QStringLiteral("%1（已停用）").arg(kind.name);
        kindFilter->addItem(text, kind.name);
    }

    // 历史数据中可能存在 kinds 表里没有登记的分类，仍然允许按它筛选。
    for (const auto &category : bookService.categoryOptions()) {
        if (kindFilter->findData(category) >= 0) {
            continue;
        }
        kindFilter->addItem(QStringLiteral("%1（未登记）").arg(category), category);
    }

    const int index = kindFilter->findData(current);
    if (index >= 0) {
        kindFilter->setCurrentIndex(index);
    }
    kindFilter->blockSignals(signalsBlocked);
}

void BookPage::focusBook(int bookId)
{
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto *item = table->item(row, 0);
        if (item != nullptr && item->data(Qt::UserRole).toInt() == bookId) {
            table->selectRow(row);
            updateDetails();
            return;
        }
    }
}

void BookPage::editBookById(int bookId)
{
    if (!managementEnabled || bookId <= 0) return;
    const bool searchBlocked = searchEdit->blockSignals(true);
    const bool kindBlocked = kindFilter->blockSignals(true);
    const bool availableBlocked = availableOnly->blockSignals(true);
    const bool archivedBlocked = showArchived->blockSignals(true);
    searchEdit->clear();
    kindFilter->setCurrentIndex(0);
    availableOnly->setChecked(false);
    showArchived->setChecked(false);
    searchEdit->blockSignals(searchBlocked);
    kindFilter->blockSignals(kindBlocked);
    availableOnly->blockSignals(availableBlocked);
    showArchived->blockSignals(archivedBlocked);

    refresh();
    focusBook(bookId);
    if (selectedBookId() != bookId) {
        QMessageBox::information(this, QStringLiteral("编辑图书"),
                                 QStringLiteral("未找到该图书，可能已被移除。"));
        return;
    }
    editBook();
}

void BookPage::applyFilter()
{
    refresh();
}

void BookPage::fillTable(const QList<Book> &rows)
{
    table->setRowCount(0);
    const QColor archivedColor = Tokens::Muted;

    for (const auto &book : rows) {
        const int row = table->rowCount();
        table->insertRow(row);

        auto *idItem = new QTableWidgetItem(QString::number(book.id));
        idItem->setData(Qt::UserRole, book.id);
        table->setItem(row, 0, idItem);
        table->setItem(row, 1, new QTableWidgetItem(book.title));
        table->setItem(row, 2, new QTableWidgetItem(book.author));
        table->setItem(row, 3, new QTableWidgetItem(book.category));

        auto *totalItem = new QTableWidgetItem(QString::number(book.total));
        totalItem->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 4, totalItem);

        auto *availableItem = new QTableWidgetItem(QString::number(book.available));
        availableItem->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 5, availableItem);

        TableKit::setBadge(table, row, 6,
            book.archived ? StatusBadge::Tone::Gray
                          : (book.available > 0 ? StatusBadge::Tone::Ok
                                                : StatusBadge::Tone::Warn),
            book.archived ? QStringLiteral("已下架")
                          : (book.available > 0 ? QStringLiteral("可借")
                                                : QStringLiteral("已借出")));

        if (book.archived) {
            for (int column = 0; column < table->columnCount(); ++column) {
                // 状态徽标列的 item 文本由透明前景隐藏，恢复颜色会让它与徽标重叠。
                if (table->cellWidget(row, column)) continue;
                if (auto *item = table->item(row, column)) {
                    item->setForeground(QBrush(archivedColor));
                }
            }
        }
    }
}

void BookPage::updateSummary()
{
    const auto result = bookService.summary();
    if (!result.ok) {
        summaryLabel->setText(result.message);
        return;
    }
    const auto &summary = result.items.first();
    auto text = QStringLiteral("在架 %1 种 / %2 册 · 可借 %3 册")
                    .arg(summary.titles)
                    .arg(summary.totalCopies)
                    .arg(summary.availableCopies);
    if (summary.archivedTitles > 0) {
        text += QStringLiteral(" · 已下架 %1 种").arg(summary.archivedTitles);
    }
    summaryLabel->setText(text);
}

void BookPage::updateDetails()
{
    const int id = selectedBookId();
    const auto bookValue = id > 0 ? bookService.findBook(id) : std::nullopt;
    const Book *book = bookValue ? &*bookValue : nullptr;
    if (book == nullptr) {
        detailTitle->setText(QStringLiteral("未选择图书"));
        detailAuthor->setText(QStringLiteral("在左侧表格中选择一本图书查看详情。"));
        detailKind->clear();
        detailStock->clear();
        detailState->clear();
        detailKindInfo->clear();
        return;
    }

    detailTitle->setText(book->title);
    detailAuthor->setText(
        QStringLiteral("作者：%1")
            .arg(book->author.isEmpty() ? QStringLiteral("未填写") : book->author));

    const auto kindValue = bookService.findKindByName(book->category);
    const Kind *kind = kindValue ? &*kindValue : nullptr;
    auto kindText = book->category.isEmpty() ? QStringLiteral("未分类") : book->category;
    if (kind != nullptr && !kind->enabled) {
        kindText += QStringLiteral("（已停用）");
    }
    detailKind->setText(QStringLiteral("分类：%1").arg(kindText));
    detailStock->setText(QStringLiteral("库存：共 %1 册 · 已借出 %2 册 · 可借 %3 册")
                             .arg(book->total)
                             .arg(book->total - book->available)
                             .arg(book->available));

    QString state;
    if (book->archived) {
        state = QStringLiteral("已下架");
    } else if (book->available > 0) {
        state = QStringLiteral("在架，可借");
    } else {
        state = QStringLiteral("在架，全部借出");
    }
    detailState->setText(QStringLiteral("状态：%1").arg(state));

    if (kind == nullptr) {
        detailKindInfo->setText(QStringLiteral("分类说明：该分类尚未在分类管理中登记。"));
    } else {
        detailKindInfo->setText(
            QStringLiteral("分类说明：%1")
                .arg(kind->description.isEmpty() ? QStringLiteral("（暂无）")
                                                 : kind->description));
    }
}

void BookPage::addBook()
{
    Book book; //编号为 0，由 BookApplicationService 自动分配
    if (!showBookDialog(book, QStringLiteral("新增图书"))) {
        return;
    }

    const auto result = bookService.addBook(session, book);
    showResult(result);
    if (result.ok) {
        refresh();
        refreshKinds();
        emit booksChanged();
    }
}

void BookPage::editBook()
{
    const int id = selectedBookId();
    if (id <= 0) {
        QMessageBox::information(this, QStringLiteral("编辑图书"),
                                 QStringLiteral("请先在表格中选择一本图书。"));
        return;
    }

    const auto currentValue = bookService.findBook(id);
    const Book *current = currentValue ? &*currentValue : nullptr;
    if (current == nullptr) {
        QMessageBox::warning(this, QStringLiteral("编辑图书"),
                             QStringLiteral("图书不存在，可能已被其他人删除。"));
        return;
    }

    Book book = *current;
    if (!showBookDialog(book, QStringLiteral("编辑图书"))) {
        return;
    }

    const auto result = bookService.updateBook(session, book);
    showResult(result);
    if (result.ok) {
        refresh();
        refreshKinds();
        emit booksChanged();
    }
}

void BookPage::archiveBook()
{
    const int id = selectedBookId();
    if (id <= 0) {
        QMessageBox::information(this, QStringLiteral("下架图书"),
                                 QStringLiteral("请先在表格中选择一本图书。"));
        return;
    }

    const auto bookValue = bookService.findBook(id);
    const Book *book = bookValue ? &*bookValue : nullptr;
    if (book == nullptr) {
        return;
    }
    if (book->archived) {
        QMessageBox::information(this, QStringLiteral("下架图书"),
                                 QStringLiteral("该图书已经下架。"));
        return;
    }
    const auto title = book->title;
    if (!confirm(QStringLiteral("下架图书"),
                 QStringLiteral("确定下架《%1》吗？\n下架后普通查询和读者端不再显示该图书，"
                                "但借阅历史会保留。")
                     .arg(title))) {
        return;
    }

    const auto result = bookService.archiveBook(session, id);
    showResult(result);
    if (result.ok) {
        refresh();
        emit booksChanged();
    }
}

void BookPage::restoreBook()
{
    const int id = selectedBookId();
    if (id <= 0) {
        QMessageBox::information(this, QStringLiteral("恢复上架"),
                                 QStringLiteral("请先在表格中选择一本图书。"));
        return;
    }

    const auto bookValue = bookService.findBook(id);
    const Book *book = bookValue ? &*bookValue : nullptr;
    if (book == nullptr) {
        return;
    }
    if (!book->archived) {
        QMessageBox::information(this, QStringLiteral("恢复上架"),
                                 QStringLiteral("该图书当前处于在架状态。"));
        return;
    }

    const auto result = bookService.restoreBook(session, id);
    showResult(result);
    if (result.ok) {
        refresh();
        emit booksChanged();
    }
}

void BookPage::removeBook()
{
    const int id = selectedBookId();
    if (id <= 0) {
        QMessageBox::information(this, QStringLiteral("删除图书"),
                                 QStringLiteral("请先在表格中选择一本图书。"));
        return;
    }

    const auto bookValue = bookService.findBook(id);
    const Book *book = bookValue ? &*bookValue : nullptr;
    if (book == nullptr) {
        return;
    }

    const auto title = book->title;
    if (!confirm(QStringLiteral("删除图书"),
                 QStringLiteral("确定删除《%1》吗？\n删除后无法恢复，建议优先使用“下架”。")
                     .arg(title))) {
        return;
    }

    const auto result = bookService.removeBook(session, id);
    showResult(result);
    if (result.ok) {
        refresh();
        refreshKinds();
        emit booksChanged();
    }
}

void BookPage::showResult(const OperationResult &result)
{
    TableKit::notice(statusLabel, result.ok ? QStringLiteral("ok")
                                            : QStringLiteral("err"), result.message);
    emit statusMessage(result.message);
}

bool BookPage::confirm(const QString &title, const QString &text)
{
    return Library::Presentation::ConfirmDialog::ask(this, title, text,
                                                      QStringLiteral("确认"), true);
}

bool BookPage::showBookDialog(Book &book, const QString &dialogTitle)
{
    QDialog dialog(this);
    dialog.setWindowTitle(dialogTitle);
    dialog.setMinimumWidth(380);

    auto *titleEdit = new QLineEdit(book.title);
    titleEdit->setPlaceholderText(QStringLiteral("必填"));
    auto *authorEdit = new QLineEdit(book.author);
    authorEdit->setPlaceholderText(QStringLiteral("可留空"));

    const auto kindResult = bookService.queryKinds(false);
    const auto kindList = kindResult.ok ? kindResult.items : QList<Kind>{};
    const bool freeText = kindList.isEmpty();

    auto *kindBox = new QComboBox;
    kindBox->setEditable(freeText);
    kindBox->setInsertPolicy(QComboBox::NoInsert);

    int current = -1;
    for (const auto &kind : kindList) {
        if (book.id <= 0 && !kind.enabled) {
            continue; //新增图书只能选择启用的分类
        }
        const auto text = kind.enabled
                              ? kind.name
                              : QStringLiteral("%1（已停用）").arg(kind.name);
        kindBox->addItem(text, kind.name);
        if (kind.name.compare(book.category, Qt::CaseInsensitive) == 0) {
            current = kindBox->count() - 1;
        }
    }

    // 历史数据里未登记的分类：编辑时保留原值，避免一保存就丢失分类。
    if (current < 0 && book.id > 0 && !book.category.trimmed().isEmpty()) {
        kindBox->addItem(QStringLiteral("%1（未登记）").arg(book.category), book.category);
        current = kindBox->count() - 1;
    }
    if (current < 0 && kindBox->count() > 0) {
        current = 0;
    }
    if (current >= 0) {
        kindBox->setCurrentIndex(current);
    }
    if (freeText) {
        kindBox->setEditText(book.category);
    }

    auto *totalBox = new QSpinBox;
    totalBox->setRange(1, 9999);
    totalBox->setSuffix(QStringLiteral(" 册"));
    const int borrowed = book.id > 0 ? book.total - book.available : 0;
    if (book.id > 0) {
        totalBox->setMinimum(qMax(1, borrowed));
        totalBox->setValue(book.total);
    } else {
        totalBox->setValue(1);
    }

    auto *publisherEdit = new QLineEdit(book.publisher);
    auto *isbnEdit = new QLineEdit(book.isbn);
    auto *publishedEdit = new QLineEdit(
        book.publishedAt.isValid() ? book.publishedAt.toString(Qt::ISODate) : QString());
    publishedEdit->setPlaceholderText(QStringLiteral("YYYY-MM-DD，可留空"));
    auto *pageCountBox = new QSpinBox;
    pageCountBox->setRange(0, 999999);
    pageCountBox->setValue(book.pageCount);
    auto *locationEdit = new QLineEdit(book.location);
    // 封面选择的是本地图片文件，保存的是压缩后的图片字节（books.cover_data），
    // 不再把客户端本地路径写进数据库，保证任意客户端都能看到同一张封面。
    QByteArray coverBytes = book.coverData;
    // 数据库只存文件名用于展示来源，绝不写客户端绝对路径。
    QString coverName = QFileInfo(book.coverPath).fileName();
    bool legacyCoverImported = false;
    if (coverBytes.isEmpty() && !book.coverPath.isEmpty() && QFileInfo(book.coverPath).isFile()) {
        // 升级前旧库只有本地路径：编辑时自动把图片转码入库，避免换客户端后封面消失。
        QString importError;
        const auto imported = BookCover::fromFile(book.coverPath, &importError);
        if (!imported.isEmpty()) {
            coverBytes = imported;
            legacyCoverImported = true;
        }
    }
    auto *coverPreview = new QLabel;
    coverPreview->setObjectName(QStringLiteral("bookCoverPreview"));
    coverPreview->setFixedSize(96, 128);
    coverPreview->setAlignment(Qt::AlignCenter);
    auto *coverNameLabel = new QLabel;
    coverNameLabel->setObjectName(QStringLiteral("uiMuted"));
    coverNameLabel->setWordWrap(true);
    auto *chooseCoverButton = makeButton(QStringLiteral("选择图片…"));
    auto *clearCoverButton = makeButton(QStringLiteral("清除封面"), QStringLiteral("ghost"));
    auto *coverRow = new QWidget;
    auto *coverLayout = new QHBoxLayout(coverRow);
    coverLayout->setContentsMargins(0, 0, 0, 0);
    coverLayout->setSpacing(10);
    coverLayout->addWidget(coverPreview, 0, Qt::AlignTop);
    auto *coverActions = new QVBoxLayout;
    coverActions->setContentsMargins(0, 0, 0, 0);
    coverActions->setSpacing(6);
    coverActions->addWidget(coverNameLabel);
    coverActions->addWidget(chooseCoverButton);
    coverActions->addWidget(clearCoverButton);
    coverActions->addStretch();
    coverLayout->addLayout(coverActions, 1);
    auto updateCoverPreview = [&] {
        Book preview = book;
        preview.coverData = coverBytes;
        preview.coverPath.clear();  // 预览只读数据库字节，不再回退本地路径
        const QPixmap image = BookCover::pixmap(preview, QSize(96, 128));
        coverPreview->setPixmap(image.scaled(coverPreview->size(), Qt::KeepAspectRatio,
                                             Qt::SmoothTransformation));
        const QString webpHint = BookCover::supportedFormats().contains(QStringLiteral("webp"))
            ? QString()
            : QStringLiteral(" WEBP 请另存为 PNG/JPG 后再选。");
        QString text = coverBytes.isEmpty()
            ? QStringLiteral("未设置封面。选择图片后会保存到数据库；支持 %1。%2")
                  .arg(BookCover::formatsText(), webpHint)
            : QStringLiteral("封面：%1 · 图片随图书保存到数据库").arg(coverName);
        if (legacyCoverImported) text += QStringLiteral("（旧本地封面已自动转换）");
        coverNameLabel->setText(text);
        clearCoverButton->setEnabled(!coverBytes.isEmpty() || !coverName.isEmpty());
    };
    connect(chooseCoverButton, &QPushButton::clicked, &dialog, [&] {
        // 过滤器由 Qt 运行时实际可用的解码器生成，不谎报本机无法读取的格式。
        const auto path = QFileDialog::getOpenFileName(
            &dialog, QStringLiteral("选择图书封面"), {}, BookCover::fileFilter());
        if (path.isEmpty()) return;
        QString coverError;
        const auto bytes = BookCover::fromFile(path, &coverError);
        if (bytes.isEmpty()) {
            QMessageBox::warning(&dialog, QStringLiteral("封面图片"), coverError);
            return;
        }
        coverBytes = bytes;
        coverName = QFileInfo(path).fileName();
        legacyCoverImported = false;
        updateCoverPreview();
    });
    connect(clearCoverButton, &QPushButton::clicked, &dialog, [&] {
        coverBytes.clear();
        coverName.clear();
        legacyCoverImported = false;
        updateCoverPreview();
    });
    updateCoverPreview();
    auto *descriptionEdit = new QPlainTextEdit;
    descriptionEdit->setPlainText(book.description);
    descriptionEdit->setMaximumHeight(110);
    auto *tagsEdit = new QLineEdit(book.tags.join(QStringLiteral(", ")));
    tagsEdit->setPlaceholderText(QStringLiteral("多个标签用逗号分隔"));

    auto *form = new QFormLayout;
    form->addRow(QStringLiteral("书名"), titleEdit);
    form->addRow(QStringLiteral("作者"), authorEdit);
    form->addRow(QStringLiteral("分类"), kindBox);
    form->addRow(QStringLiteral("总量"), totalBox);
    form->addRow(QStringLiteral("出版社"), publisherEdit);
    form->addRow(QStringLiteral("ISBN"), isbnEdit);
    form->addRow(QStringLiteral("出版日期"), publishedEdit);
    form->addRow(QStringLiteral("页数"), pageCountBox);
    form->addRow(QStringLiteral("馆藏位置"), locationEdit);
    form->addRow(QStringLiteral("封面图片"), coverRow);
    form->addRow(QStringLiteral("内容简介"), descriptionEdit);
    form->addRow(QStringLiteral("标签"), tagsEdit);
    if (book.id > 0) {
        auto *hint = new QLabel(QStringLiteral("已借出 %1 册，总量不能小于该值。").arg(borrowed));
        hint->setWordWrap(true);
        hint->setObjectName(QStringLiteral("uiMuted"));
        form->addRow(QStringLiteral("提示"), hint);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    QDate publishedAt;
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const QString value = publishedEdit->text().trimmed();
        if (!value.isEmpty()) {
            publishedAt = QDate::fromString(value, Qt::ISODate);
            if (!publishedAt.isValid()) {
                QMessageBox::warning(&dialog, QStringLiteral("出版日期"),
                                     QStringLiteral("日期格式无效，请使用 YYYY-MM-DD。"));
                return;
            }
        }
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addLayout(form);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    book.title = titleEdit->text().trimmed();
    book.author = authorEdit->text().trimmed();
    book.category = freeText ? kindBox->currentText().trimmed()
                             : kindBox->currentData().toString();
    book.total = totalBox->value();
    book.publisher = publisherEdit->text().trimmed();
    book.isbn = isbnEdit->text().trimmed();
    book.publishedAt = publishedAt;
    book.pageCount = pageCountBox->value();
    book.location = locationEdit->text().trimmed();
    book.coverData = coverBytes;
    book.coverPath = coverName;
    book.description = descriptionEdit->toPlainText().trimmed();
    book.tags.clear();
    for (const auto &tag : tagsEdit->text().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const auto cleaned = tag.trimmed();
        if (!cleaned.isEmpty()) {
            book.tags.append(cleaned);
        }
    }
    return true;
}

} // namespace Library::Presentation
