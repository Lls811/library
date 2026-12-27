#ifndef LIBRARY_PRESENTATION_AUDITPAGE_H
#define LIBRARY_PRESENTATION_AUDITPAGE_H

// 队员 4：操作日志。
// 日志由 MainWindow 在关键操作（登录、借书、还书、新增图书）后调用 record() 写入。
// 只保留最近 500 条。

#include "application/contracts/PresentationContracts.h"

#include <QDateTime>
#include <QList>
#include <QWidget>

class QLineEdit;
class QPushButton;
class QTableWidget;
class QLabel;

namespace Library::Presentation {

class AuditPage final : public QWidget
{
    Q_OBJECT

public:
    explicit AuditPage(Application::IAuditFacade *service, QWidget *parent = nullptr, bool loadOnCreate = true);

    void setSession(const Library::Session &session);

public slots:
    void refresh();

private slots:
    void clearAll();

private:
    Application::IAuditFacade *service = nullptr;
    Library::Session session;
    QLineEdit *filterEdit = nullptr;
    QPushButton *clearFilterButton = nullptr;
    QTableWidget *table = nullptr;
    QLabel *emptyHint = nullptr;
    QLabel *statusLabel = nullptr;
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_AUDITPAGE_H
