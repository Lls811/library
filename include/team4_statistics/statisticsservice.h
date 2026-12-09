#ifndef LIBRARY_TEAM4_STATISTICSSERVICE_H
#define LIBRARY_TEAM4_STATISTICSSERVICE_H

// 队员 4：统计与系统信息。
// 统计模块只读取业务数据，不修改库存和借阅记录。
// 通过构造时传入的只读引用拿到 MainWindow 当前的数据快照。

#include "../common/library_api.h"

#include <QDate>
#include <QList>
#include <QPair>

namespace Library::Team4 {

class StatisticsService final : public IStatisticsService
{
public:
    StatisticsService(const QList<Book> &books,
                      const QList<Loan> &loans,
                      const QList<Reader> &readers,
                      const QList<Worker> &workers);

    // IStatisticsService：看板顶部 7 个核心数字。
    Statistics summary() const override;

    // 近 days 天每天的借阅量（含今天，没有借阅的日期补 0）。
    QList<QPair<QDate, int>> dailyBorrows(int days) const;

    // 借阅次数最多的图书，返回（书名, 次数），按次数从高到低。
    QList<QPair<QString, int>> topBooks(int limit) const;

    // 借阅次数最多的分类，返回（分类名, 次数）。
    QList<QPair<QString, int>> topCategories(int limit) const;

private:
    const QList<Book> &books;
    const QList<Loan> &loans;
    const QList<Reader> &readers;
    const QList<Worker> &workers;
};

} // namespace Library::Team4

#endif // LIBRARY_TEAM4_STATISTICSSERVICE_H
