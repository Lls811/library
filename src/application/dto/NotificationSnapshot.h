#ifndef LIBRARY_APPLICATION_DTO_NOTIFICATIONSNAPSHOT_H
#define LIBRARY_APPLICATION_DTO_NOTIFICATIONSNAPSHOT_H

#include "application/dto/NoticeRecord.h"

#include <QDate>
#include <QList>
#include <QString>

namespace Library {

struct LoanReminder {
    int bookId = 0;
    QString bookLabel;
    QDate dueDate;
    int overdueDays = 0;
};

// 通知中心读模型：范围过滤、到期判定和排序均在应用层完成。
struct NotificationSnapshot {
    QList<NoticeRecord> publishedNotices;
    QList<LoanReminder> overdueLoans;
    QList<LoanReminder> dueSoonLoans;

    int totalCount() const
    {
        return publishedNotices.size() + overdueLoans.size() + dueSoonLoans.size();
    }
};

} // namespace Library

#endif // LIBRARY_APPLICATION_DTO_NOTIFICATIONSNAPSHOT_H
