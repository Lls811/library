#ifndef MAINWINDOW_UI_H
#define MAINWINDOW_UI_H

// 遗留 UI 工厂：内部已改为调用统一表格规范与设计令牌，
// 保留原有调用签名，避免改动冻结文件 loginpage.cpp。

#include "presentation/widgets/tablekit.h"

#include <QCursor>
#include <QHeaderView>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>

namespace MainWindowUi {

inline QPushButton *createButton(const QString &text, const QString &kind = {})
{
    auto *button = new QPushButton(text);
    button->setMinimumHeight(34);
    button->setCursor(Qt::PointingHandCursor);
    if (!kind.isEmpty()) {
        button->setProperty("kind", kind);
    }
    return button;
}

inline QTableWidget *createTable(const QStringList &headers)
{
    auto *table = new QTableWidget;
    table->setColumnCount(headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setStretchLastSection(true);
    Library::Presentation::TableKit::apply(table);
    return table;
}

inline void setRow(QTableWidget *table, int row, const QStringList &values)
{
    for (int column = 0; column < values.size(); ++column) {
        table->setItem(row, column, new QTableWidgetItem(values.at(column)));
    }
}

} // namespace MainWindowUi

#endif
