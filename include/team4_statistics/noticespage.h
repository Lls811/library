#ifndef LIBRARY_TEAM4_NOTICESPAGE_H
#define LIBRARY_TEAM4_NOTICESPAGE_H

// 队员 4：系统公告管理与展示。
// 公告保存在 QSettings（JSON 数组），与系统设置使用同一套持久化方式。

#include "../common/library_api.h"

#include <QDateTime>
#include <QList>
#include <QWidget>

class QLineEdit;
class QPlainTextEdit;
class QTableWidget;
class QLabel;

namespace Library::Team4 {

struct Notice {
    int id = 0;
    QString title;
    QString content;
    bool published = true;
    QDateTime createdAt;
};

class NoticeService
{
public:
    NoticeService();

    QList<Notice> all() const { return notices; }
    OperationResult add(const QString &title, const QString &content);
    OperationResult update(int id, const QString &title, const QString &content);
    OperationResult remove(int id);
    OperationResult setPublished(int id, bool published);

private:
    void load();
    void save() const;

    QList<Notice> notices;
    int nextId = 1;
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
