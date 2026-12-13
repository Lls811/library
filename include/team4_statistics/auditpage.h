#ifndef LIBRARY_TEAM4_AUDITPAGE_H
#define LIBRARY_TEAM4_AUDITPAGE_H

// 队员 4：操作日志。
// 日志由 MainWindow 在关键操作（登录、借书、还书、新增图书）后调用 record() 写入。
// 只保留最近 500 条，使用 QSettings(JSON) 持久化。

#include <QDateTime>
#include <QList>
#include <QWidget>

class QLineEdit;
class QPushButton;
class QTableWidget;
class QLabel;

namespace Library::Team4 {

struct AuditEntry {
    QDateTime time;
    QString operatorName;
    QString action;
    QString detail;
};

class AuditLogService
{
public:
    AuditLogService();

    void record(const QString &operatorName, const QString &action, const QString &detail = {});
    QList<AuditEntry> entries() const { return logs; }
    void clear();

private:
    void load();
    void save() const;

    QList<AuditEntry> logs;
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
