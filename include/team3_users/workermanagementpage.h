#ifndef LIBRARY_TEAM3_USERS_WORKERMANAGEMENTPAGE_H
#define LIBRARY_TEAM3_USERS_WORKERMANAGEMENTPAGE_H

#include "../common/library_api.h"

#include <QWidget>

namespace Library::Team3 {
class WorkerService;
}

class QComboBox;
class QLineEdit;
class QTableWidget;

class WorkerManagementPage final : public QWidget
{
    Q_OBJECT
public:
    WorkerManagementPage(Library::Team3::WorkerService &workerService,
                         QList<Library::Worker> &workers,
                         const QList<Reader> &readers, int &nextWorkerId,
                         QWidget *parent = nullptr);

    void refresh();
    void setCurrentUserId(int userId);

signals:
    void dataChanged();
    void errorOccurred(const QString &message);

private:
    Library::Worker *selectedWorker();
    void addWorker();
    void editWorker();
    void toggleWorkerEnabled();
    void changeWorkerPassword();

    Library::Team3::WorkerService &workerService;
    QList<Library::Worker> &workers;
    const QList<Reader> &readers;
    int &nextWorkerId;
    int currentUserId = 0;
    QLineEdit *search = nullptr;
    QLineEdit *employeeNoEdit = nullptr;
    QLineEdit *nameEdit = nullptr;
    QLineEdit *phoneEdit = nullptr;
    QLineEdit *usernameEdit = nullptr;
    QLineEdit *passwordEdit = nullptr;
    QComboBox *roleEdit = nullptr;
    QTableWidget *table = nullptr;
};

#endif
