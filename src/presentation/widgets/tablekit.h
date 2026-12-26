#ifndef LIBRARY_PRESENTATION_WIDGETS_TABLEKIT_H
#define LIBRARY_PRESENTATION_WIDGETS_TABLEKIT_H

// 统一表格规范适配层：把 style/table.qss / widgets.qss 的规范落到每个页面的表格上。
// 只做展示层适配，不访问业务服务、不改变行数与单元格文本（既有测试契约保持不变）。

#include "presentation/widgets/statusbadge.h"

#include <QObject>

class QLabel;
class QTableWidget;
class QVBoxLayout;

namespace Library::Presentation {

class PagerWidget;

namespace TableKit {

// 38px 行高、固定表头、点击表头排序、整行选中、QSS hover/选中态。
// 对任意 QTableWidget 调用一次即可，幂等。
// sortable=false 用于带 StatusBadge 单元格控件的表格：QTableWidget 排序不会移动
// cellWidget，禁用排序可避免徽标与行数据错位。
void apply(QTableWidget *table, bool sortable = true);

// 行键：把行号映射到页面自身的领域数据下标，排序/分页后仍可正确定位记录。
void setRowKey(QTableWidget *table, int row, int key);
int rowKey(const QTableWidget *table, int row);

// 状态列徽标：同时写入 QTableWidgetItem 文本与 StatusBadge 单元格控件。
// 保留 item 是为了不破坏 table->item(row, col)->text() 这类既有断言，
// 但把 item 前景设为透明，避免底层文本透过透明的单元格容器与徽标文字重叠。
void setBadge(QTableWidget *table, int row, int column,
              StatusBadge::Tone tone, const QString &text);

// 在表格下方加入规范页脚（PagerWidget）与空状态提示，控制器挂在 table 上。
void attachPager(QVBoxLayout *layout, QTableWidget *table,
                 int pageSize = 20, const QString &emptyText = {});

// 页面填充表格后调用：同步该表格的分页、页脚与空态。
void sync(QTableWidget *table);

// 统一状态提示条（uiNoticeBar，tone = ok / err / warn / info），替代模态错误弹窗。
// 提示条按语气自动消失：成功最短、错误稍长；同一标签上的新消息会重置计时。
void notice(QLabel *label, const QString &tone, const QString &text);
// 可指定毫秒数的重载，供测试与需要自定义时长的场景使用。
void notice(QLabel *label, const QString &tone, const QString &text, int milliseconds);
int noticeDuration(const QString &tone);

} // namespace TableKit

// 分页控制器：以 setRowHidden 实现分页，不修改 rowCount / item 内容。
// 每次页面填充完表格后调用 refresh()，页脚会自动显示「显示 x-y / 共 n 条」。
class TablePaginator final : public QObject
{
    Q_OBJECT
public:
    TablePaginator(QTableWidget *table, PagerWidget *pager, QObject *parent = nullptr);

    void setPageSize(int size);
    void setEmptyHint(QLabel *hint, const QString &text = {});
    void refresh();
    int currentPage() const { return current; }

private:
    void applyPage();

    QTableWidget *table = nullptr;
    PagerWidget *pager = nullptr;
    QLabel *emptyHint = nullptr;
    QString emptyText;
    int pageSize = 20;
    int current = 1;
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_WIDGETS_TABLEKIT_H
