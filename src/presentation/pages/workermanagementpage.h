#ifndef LIBRARY_PRESENTATION_WORKERMANAGEMENTPAGE_H
#define LIBRARY_PRESENTATION_WORKERMANAGEMENTPAGE_H

#include "common/OperationResult.h"
#include "common/Session.h"
#include "domain/User.h"

#include <QWidget>
#include <optional>

namespace Library::Application {
class UserApplicationService;
}

class QComboBox;
class QLineEdit;
class QTableWidget;

class WorkerManagementPage final : public QWidget
{
    Q_OBJECT
public:
    explicit WorkerManagementPage(Library::Application::UserApplicationService &workerService,
                                  QWidget *parent = nullptr);

    void refresh();
    void setSession(const Library::Session &session);

signals:
    void dataChanged();
    void errorOccurred(const QString &message);

private:
    std::optional<Library::Worker> selectedWorker();
    void addWorker();
    void editWorker();
    void toggleWorkerEnabled();
    void changeWorkerPassword();

    Library::Application::UserApplicationService &workerService;
    Library::Session session;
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
