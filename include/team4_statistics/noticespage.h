#ifndef LIBRARY_TEAM4_NOTICESPAGE_H
#define LIBRARY_TEAM4_NOTICESPAGE_H

// 队员 4：系统公告管理与展示。

#include "../common/library_api.h"

#include <QDateTime>
#include <QList>
#include <QWidget>

class QLineEdit;
class QPlainTextEdit;
class QTableWidget;
class QLabel;
class LibraryDatabase;

namespace Library::Team4 {

using Notice = Library::NoticeRecord;

class NoticeService
{
public:
    NoticeService();

    QList<Notice> all() const { return notices; }
    OperationResult attachDatabase(LibraryDatabase *database);
    OperationResult reload();
    OperationResult add(const QString &title, const QString &content);
    OperationResult update(int id, const QString &title, const QString &content);
    OperationResult remove(int id);
    OperationResult setPublished(int id, bool published);

private:
    void load();
    bool save();

    QList<Notice> notices;
    int nextId = 1;
    LibraryDatabase *database = nullptr;
    QString persistenceError;
};

class NoticesPage final : public QWidget
{
    Q_OBJECT

public:
    explicit NoticesPage(NoticeService *service, QWidget *parent = nullptr);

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
    NoticeService *service = nullptr;
    QTableWidget *table = nullptr;
    QLabel *emptyHint = nullptr;
    QLineEdit *titleEdit = nullptr;
    QPlainTextEdit *contentEdit = nullptr;
    QLabel *titleError = nullptr;
    QLabel *statusBanner = nullptr;
    int currentId = 0;
};

} // namespace Library::Team4

#endif // LIBRARY_TEAM4_NOTICESPAGE_H
