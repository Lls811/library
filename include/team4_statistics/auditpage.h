#ifndef LIBRARY_TEAM4_AUDITPAGE_H
#define LIBRARY_TEAM4_AUDITPAGE_H

// 队员 4：操作日志。
// 日志由 MainWindow 在关键操作（登录、借书、还书、新增图书）后调用 record() 写入。
// 只保留最近 500 条。

#include "../common/library_api.h"

#include <QDateTime>
#include <QList>
#include <QWidget>

class QLineEdit;
class QPushButton;
class QTableWidget;
class QLabel;
class LibraryDatabase;

namespace Library::Team4 {

using AuditEntry = Library::AuditRecord;

class AuditLogService
{
public:
    AuditLogService();

    OperationResult attachDatabase(LibraryDatabase *database);
    OperationResult reload();
    OperationResult record(const QString &operatorName, const QString &action,
                           const QString &detail = {});
    QList<AuditEntry> entries() const { return logs; }
    OperationResult clear();

private:
    void load();
    bool save();

    QList<AuditEntry> logs;
    LibraryDatabase *database = nullptr;
    QString persistenceError;
};

class AuditPage final : public QWidget
{
    Q_OBJECT

public:
    explicit AuditPage(AuditLogService *service, QWidget *parent = nullptr);

public slots:
    void refresh();

private slots:
    void clearAll();

private:
    AuditLogService *service = nullptr;
    QLineEdit *filterEdit = nullptr;
    QPushButton *clearFilterButton = nullptr;
    QTableWidget *table = nullptr;
    QLabel *emptyHint = nullptr;
    QLabel *statusLabel = nullptr;
};

} // namespace Library::Team4

#endif // LIBRARY_TEAM4_AUDITPAGE_H
