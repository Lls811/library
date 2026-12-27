#include "presentation/pages/kindpage.h"
#include "presentation/widgets/confirmdialog.h"
#include "presentation/widgets/tablekit.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QCursor>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace Library::Presentation {
namespace {

QPushButton *makeButton(const QString &text, const QString &kind = {})
{
    auto *button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    if (!kind.isEmpty()) button->setProperty("kind", kind);
    return button;
}

} // namespace

KindPage::KindPage(Application::IBookFacade &kinds, QWidget *parent, bool loadOnCreate)
    : QWidget(parent), kindService(kinds)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);

    // 分类编辑区：单击表格行会把该分类载入这里。
    auto *editor = new QGroupBox(QStringLiteral("分类信息"));
    auto *form = new QFormLayout(editor);

    codeEdit = new QLineEdit;
    codeEdit->setPlaceholderText(QStringLiteral("如 ART，保存后不建议修改"));
    nameEdit = new QLineEdit;
    // 示例不能与演示库里已有的分类重名，否则按提示填写必然触发"名称已被使用"。
    nameEdit->setPlaceholderText(QStringLiteral("如 艺术"));
    descriptionEdit = new QLineEdit;
    descriptionEdit->setPlaceholderText(QStringLiteral("可选，显示在图书详情中"));

    saveButton = makeButton(QStringLiteral("保存分类"), QStringLiteral("primary"));
    saveButton->setToolTip(QStringLiteral("把上方编码与名称写入分类表；新增成功后可继续填写下一个分类"));
    // 这个按钮只清空表单，不写入数据库。旧文案"新建分类"与"保存分类"并列时
    // 很容易被当成提交按钮，点完输入被清空、表格不变，看起来就是"新增分类失效"。
    clearButton = makeButton(QStringLiteral("清空表单"));
    clearButton->setToolTip(QStringLiteral("清空输入并回到新增模式（不会保存）"));
    modeLabel = new QLabel;
    modeLabel->setObjectName(QStringLiteral("uiMuted"));

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addWidget(modeLabel);
    buttonRow->addStretch();
    buttonRow->addWidget(saveButton);
    buttonRow->addWidget(clearButton);

    form->addRow(QStringLiteral("编码"), codeEdit);
    form->addRow(QStringLiteral("名称"), nameEdit);
    form->addRow(QStringLiteral("说明"), descriptionEdit);
    form->addRow(buttonRow);
    layout->addWidget(editor);

    auto *hint = new QLabel(
        QStringLiteral("单击表格行可把分类载入上方编辑；停用分类后，已有图书仍可查询，"
                       "但不能再用该分类新增图书。"));
    hint->setWordWrap(true);
    hint->setObjectName(QStringLiteral("uiMuted"));
    layout->addWidget(hint);

    table = new QTableWidget;
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels({QStringLiteral("编码"), QStringLiteral("名称"),
                                      QStringLiteral("说明"), QStringLiteral("图书数"),
                                      QStringLiteral("状态")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    TableKit::apply(table);
    layout->addWidget(table, 1);
    TableKit::attachPager(layout, table, 20,
                          QStringLiteral("还没有分类，可在上方填写编码与名称后保存。"));

    auto *bottom = new QHBoxLayout;
    summaryLabel = new QLabel;
    summaryLabel->setObjectName(QStringLiteral("uiMuted"));
    disableButton = makeButton(QStringLiteral("停用"), QStringLiteral("danger"));
    enableButton = makeButton(QStringLiteral("启用"));
    removeButton = makeButton(QStringLiteral("删除"), QStringLiteral("danger"));
    bottom->addWidget(summaryLabel);
    bottom->addStretch();
    bottom->addWidget(disableButton);
    bottom->addWidget(enableButton);
    bottom->addWidget(removeButton);
    layout->addLayout(bottom);

    statusLabel = new QLabel;
    statusLabel->setObjectName(QStringLiteral("uiNoticeBar"));
    statusLabel->hide();
    layout->addWidget(statusLabel);

    connect(saveButton, &QPushButton::clicked, this, &KindPage::saveKind);
    connect(clearButton, &QPushButton::clicked, this, &KindPage::clearForm);
    connect(disableButton, &QPushButton::clicked, this, &KindPage::disableSelected);
    connect(enableButton, &QPushButton::clicked, this, &KindPage::enableSelected);
    connect(removeButton, &QPushButton::clicked, this, &KindPage::removeSelected);
    connect(table, &QTableWidget::itemSelectionChanged, this, &KindPage::loadSelected);

    if (loadOnCreate) refresh();
}

void KindPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void KindPage::setManagementEnabled(bool enabled)
{
    managementEnabled = enabled;
    QLineEdit *edits[] = {codeEdit, nameEdit, descriptionEdit};
    for (QLineEdit *edit : edits) {
        edit->setEnabled(enabled);
    }
    updateModeLabel();
    updateButtons();
}

int KindPage::selectedKindId() const
{
    return editingKindId;
}

void KindPage::refresh()
{
    const auto result = kindService.queryKinds(false);
    if (!result.ok) {
        TableKit::notice(statusLabel, QStringLiteral("err"),
                         result.message + QStringLiteral("  ·  可重新打开页面重试"));
        return;
    }
    fillTable(result.items);
    TableKit::sync(table);
    updateSummary();
    if (editingKindId > 0) {
        // 分类可能已被其它客户端删除；找不到时回到新增模式，
        // 避免 editingKindId 指向幽灵记录，导致之后点"保存分类"看起来毫无反应。
        if (!kindService.findKind(editingKindId)) {
            editingKindId = 0;
            table->clearSelection();
            codeEdit->clear();
            nameEdit->clear();
            descriptionEdit->clear();
            updateModeLabel();
            updateButtons();
            return;
        }
        selectKind(editingKindId);
    } else {
        updateModeLabel();
        updateButtons();
    }
}

void KindPage::fillTable(const QList<Kind> &rows)
{
    const bool signalsBlocked = table->blockSignals(true); //重建表格时不要触发 loadSelected
    table->setRowCount(0);

    for (const auto &kind : rows) {
        const int row = table->rowCount();
        table->insertRow(row);

        auto *codeItem = new QTableWidgetItem(kind.code);
        codeItem->setData(Qt::UserRole, kind.id);
        table->setItem(row, 0, codeItem);
        table->setItem(row, 1, new QTableWidgetItem(kind.name));
        table->setItem(row, 2, new QTableWidgetItem(kind.description));

        auto *countItem = new QTableWidgetItem(
            QString::number(kindService.bookCount(kind.name)));
        countItem->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 3, countItem);

        TableKit::setBadge(table, row, 4,
            kind.enabled ? StatusBadge::Tone::Ok : StatusBadge::Tone::Gray,
            kind.enabled ? QStringLiteral("启用") : QStringLiteral("停用"));
    }
    table->blockSignals(signalsBlocked);
}

void KindPage::updateSummary()
{
    int enabledCount = 0;
    const auto result = kindService.queryKinds(false);
    if (!result.ok) {
        TableKit::notice(statusLabel, QStringLiteral("err"), result.message);
        return;
    }
    const auto &all = result.items;
    for (const auto &kind : all) {
        if (kind.enabled) {
            ++enabledCount;
        }
    }
    summaryLabel->setText(QStringLiteral("共 %1 个分类，其中启用 %2 个")
                              .arg(int(all.size()))
                              .arg(enabledCount));
}

void KindPage::selectKind(int kindId)
{
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto *item = table->item(row, 0);
        if (item != nullptr && item->data(Qt::UserRole).toInt() == kindId) {
            table->selectRow(row);
            loadSelected();
            return;
        }
    }
}

void KindPage::loadSelected()
{
    if (table->selectionModel() == nullptr
        || table->selectionModel()->selectedRows().isEmpty()) {
        return; //“清空表单”清空选中时不覆盖表单
    }
    const int row = table->currentRow();
    if (row < 0) {
        return;
    }
    const auto *item = table->item(row, 0);
    if (item == nullptr) {
        return;
    }

    const auto kindValue = kindService.findKind(item->data(Qt::UserRole).toInt());
    if (!kindValue) {
        return;
    }
    const Kind *kind = &*kindValue;

    editingKindId = kind->id;
    codeEdit->setText(kind->code);
    nameEdit->setText(kind->name);
    descriptionEdit->setText(kind->description);
    updateModeLabel();
    updateButtons();
}

void KindPage::clearForm()
{
    editingKindId = 0;
    codeEdit->clear();
    nameEdit->clear();
    descriptionEdit->clear();
    table->clearSelection();
    updateModeLabel();
    updateButtons();
    codeEdit->setFocus();
}

void KindPage::updateModeLabel()
{
    modeLabel->setText(!managementEnabled
                           ? QStringLiteral("当前账号无权管理分类，请使用馆员账号登录")
                           : editingKindId > 0
                               ? QStringLiteral("编辑分类 #%1").arg(editingKindId)
                               : QStringLiteral("新增分类"));
}

void KindPage::updateButtons()
{
    const auto kindValue = editingKindId > 0 ? kindService.findKind(editingKindId) : std::nullopt;
    const Kind *kind = kindValue ? &*kindValue : nullptr;
    const bool hasSelection = kind != nullptr;

    saveButton->setEnabled(managementEnabled);
    clearButton->setEnabled(managementEnabled);
    removeButton->setEnabled(managementEnabled && hasSelection);
    disableButton->setEnabled(managementEnabled && hasSelection && kind->enabled);
    enableButton->setEnabled(managementEnabled && hasSelection && !kind->enabled);
}

void KindPage::saveKind()
{
    Kind kind;
    kind.id = editingKindId;
    kind.code = codeEdit->text();
    kind.name = nameEdit->text();
    kind.description = descriptionEdit->text();
    kind.enabled = true;
    if (editingKindId > 0) {
        if (const auto existing = kindService.findKind(editingKindId)) {
            kind.enabled = existing->enabled; //编辑时保持原有启用状态
        }
    }

    const bool isNew = editingKindId <= 0;
    const auto result = kindService.saveKind(session, kind);
    showResult(result);
    if (!result.ok) {
        return;
    }

    if (isNew) {
        // 新增成功后保持"新增分类"模式并清空表单：
        // 旧实现把 editingKindId 设成新分类，模式悄悄切成"编辑分类 #N"，
        // 用户接着填第二个分类时其实在改第一个，看起来就像"新增失效"。
        editingKindId = 0;
        clearForm();
    }
    refresh();
    emit kindsChanged();
}

void KindPage::disableSelected()
{
    if (selectedKindId() <= 0) {
        TableKit::notice(statusLabel, QStringLiteral("warn"),
                         QStringLiteral("请先在表格中选择一个分类。"));
        return;
    }

    const auto result = kindService.disableKind(session, selectedKindId());
    showResult(result);
    if (result.ok) {
        refresh();
        emit kindsChanged();
    }
}

void KindPage::enableSelected()
{
    if (selectedKindId() <= 0) {
        TableKit::notice(statusLabel, QStringLiteral("warn"),
                         QStringLiteral("请先在表格中选择一个分类。"));
        return;
    }

    const auto result = kindService.enableKind(session, selectedKindId());
    showResult(result);
    if (result.ok) {
        refresh();
        emit kindsChanged();
    }
}

void KindPage::removeSelected()
{
    const int id = selectedKindId();
    if (id <= 0) {
        TableKit::notice(statusLabel, QStringLiteral("warn"),
                         QStringLiteral("请先在表格中选择一个分类。"));
        return;
    }

    const auto kind = kindService.findKind(id);
    if (!kind) {
        return;
    }

    const auto name = kind->name;
    if (!confirm(QStringLiteral("删除分类"),
                 QStringLiteral("确定删除分类“%1”吗？只有分类下没有图书时才能删除。")
                     .arg(name))) {
        return;
    }

    const auto result = kindService.removeKind(session, id);
    showResult(result);
    if (result.ok) {
        editingKindId = 0;
        refresh();
        clearForm();
        emit kindsChanged();
    }
}

void KindPage::showResult(const OperationResult &result)
{
    TableKit::notice(statusLabel, result.ok ? QStringLiteral("ok")
                                            : QStringLiteral("err"), result.message);
    emit statusMessage(result.message);
    // 失败必须明确告知原因（编码/名称重复、无权管理、数据库不可用等）。
    // 只靠会自动消失的提示条和 Toast，用户很容易误以为"点了保存没反应/新增分类失效"。
    if (!result.ok) {
        QMessageBox::warning(this, QStringLiteral("分类管理"), result.message);
    }
}

bool KindPage::confirm(const QString &title, const QString &text)
{
    return Library::Presentation::ConfirmDialog::ask(this, title, text,
                                                      QStringLiteral("确认"), true);
}

} // namespace Library::Presentation
