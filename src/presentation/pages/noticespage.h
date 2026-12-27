#ifndef LIBRARY_PRESENTATION_NOTICESPAGE_H
#define LIBRARY_PRESENTATION_NOTICESPAGE_H

// 队员 4：系统公告管理与展示。

#include "application/contracts/PresentationContracts.h"

#include <QDateTime>
#include <QList>
#include <QWidget>

class QLineEdit;
class QPlainTextEdit;
class QTableWidget;
class QLabel;

namespace Library::Presentation {

class NoticesPage final : public QWidget
{
    Q_OBJECT

public:
    explicit NoticesPage(Application::INoticeFacade *service, QWidget *parent = nullptr, bool loadOnCreate = true);

    void setSession(const Library::Session &session);

public slots:
    void refresh();

signals:
    void noticesChanged();

private slots:
    void addNotice();
    void saveNotice();
    void removeNotice();
    void togglePublished();
    void loadSelection();

private:
    Application::INoticeFacade *service = nullptr;
    Library::Session session;
    QTableWidget *table = nullptr;
    QLabel *emptyHint = nullptr;
    QLineEdit *titleEdit = nullptr;
    QPlainTextEdit *contentEdit = nullptr;
    QLabel *titleError = nullptr;
    QLabel *statusBanner = nullptr;
    int currentId = 0;
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_NOTICESPAGE_H
