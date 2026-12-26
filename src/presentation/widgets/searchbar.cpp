#include "presentation/widgets/searchbar.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

namespace Library::Presentation {

SearchBar::SearchBar(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("searchBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(10);

    edit = new QLineEdit(this);
    edit->setObjectName(QStringLiteral("searchBarEdit"));
    edit->setClearButtonEnabled(true);
    edit->setPlaceholderText(QStringLiteral("书名 / 作者 / ISBN"));
    edit->setMinimumWidth(220);
    root->addWidget(edit, 1);

    auto *query = new QPushButton(QStringLiteral("查询"), this);
    query->setProperty("kind", QStringLiteral("primary"));
    auto *reset = new QPushButton(QStringLiteral("重置"), this);
    reset->setProperty("kind", QStringLiteral("ghost"));

    // 按钮始终位于筛选下拉之后。
    connect(query, &QPushButton::clicked, this, [this] {
        emit queryRequested(values());
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        edit->clear();
        for (auto *combo : filterCombos) combo->setCurrentIndex(0);
        emit resetRequested();
    });
    connect(edit, &QLineEdit::returnPressed, this, [this] {
        emit queryRequested(values());
    });

    // 通过布局位置保证筛选框插在按钮之前。
    root->addWidget(query);
    root->addWidget(reset);
    queryButton = query;
    resetButton = reset;
}

void SearchBar::setPlaceholder(const QString &text) { edit->setPlaceholderText(text); }
void SearchBar::setKeyword(const QString &keyword) { edit->setText(keyword); }

void SearchBar::setFilters(const QList<Filter> &filters)
{
    auto *root = qobject_cast<QHBoxLayout *>(layout());
    if (!root) return;
    // 清理旧筛选控件（保留 edit / query / reset）。
    for (auto *combo : filterCombos) {
        root->removeWidget(combo);
        delete combo;
    }
    filterCombos.clear();
    filterKeys.clear();

    const int insertAt = root->indexOf(queryButton);
    for (const auto &f : filters) {
        auto *combo = new QComboBox(this);
        combo->addItem(f.label);
        combo->addItems(f.options);
        combo->setMinimumWidth(140);
        combo->setAccessibleName(f.label);
        root->insertWidget(insertAt, combo);
        filterCombos.append(combo);
        filterKeys.append(f.key);
    }
}

void SearchBar::setValues(const QVariantMap &values)
{
    edit->setText(values.value(QStringLiteral("keyword")).toString());
    for (int i = 0; i < filterCombos.size(); ++i) {
        const QString v = values.value(filterKeys.at(i)).toString();
        const int idx = filterCombos.at(i)->findText(v);
        filterCombos.at(i)->setCurrentIndex(idx < 0 ? 0 : idx);
    }
}

QVariantMap SearchBar::values() const
{
    QVariantMap result;
    result.insert(QStringLiteral("keyword"), edit->text().trimmed());
    for (int i = 0; i < filterCombos.size(); ++i) {
        if (filterCombos.at(i)->currentIndex() > 0) {
            result.insert(filterKeys.at(i), filterCombos.at(i)->currentText());
        }
    }
    return result;
}

QString SearchBar::keyword() const { return edit->text().trimmed(); }

} // namespace Library::Presentation
