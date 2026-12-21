#ifndef LIBRARY_APPLICATION_DTO_DASHBOARDSNAPSHOT_H
#define LIBRARY_APPLICATION_DTO_DASHBOARDSNAPSHOT_H

#include "domain/Book.h"

#include <QList>
#include <QPair>
#include <QString>

namespace Library {

// 首页展示所需的应用层读模型：聚合规则由 DashboardApplicationService 计算。
struct DashboardSnapshot {
    int totalCopies = 0;
    int availableCopies = 0;
    int todayLoans = 0;
    int registeredReaders = 0;
    QList<QPair<QString, int>> popularCategories;
    QList<Book> recommendedBooks;
};

} // namespace Library

#endif // LIBRARY_APPLICATION_DTO_DASHBOARDSNAPSHOT_H
