#ifndef LIBRARY_PRESENTATION_WORKERMANAGEMENTPAGE_H
#define LIBRARY_PRESENTATION_WORKERMANAGEMENTPAGE_H

#include "application/contracts/PresentationContracts.h"
#include "common/Session.h"
#include "domain/User.h"

#include <QWidget>
#include <optional>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class WorkerManagementPage final : public QWidget
{
    Q_OBJECT
public:
    explicit WorkerManagementPage(Library::Application::IUserFacade &workerService,
                                  QWidget *parent = nullptr, bool loadOnCreate = true);

    void refresh();
    void setSession(const Library::Session &session);

signals:
    void dataChanged();
    void errorOccurred(const QString &message);

private slots:
    void applyFilter();
    void addWorker();
    void editWorker();
    void enableSelected();
    void disableSelected();
    void changeWorkerPassword();
    void updateDetails();

private:
    int selectedWorkerId() const;
    std::optional<Library::Worker> selectedWorker() const;
    void fillTable(const QList<Library::Worker> &rows);
    void focusWorker(int workerId);
    void updateSummary();
    void updateBlacklistPanel();
    void updateActionState();
    void showResult(const Library::OperationResult &result);
    bool showWorkerDialog(Library::Worker &worker, const QString &dialogTitle,
                          bool isNew, QString &password);
    QString roleText(Library::WorkerRole role) const;
    QString statusText(bool enabled) const;

    Library::Application::IUserFacade &workerService;
    Library::Session session;

    QLineEdit *searchEdit = nullptr;
    QComboBox *roleFilter = nullptr;
    QComboBox *statusFilter = nullptr;
    QTableWidget *table = nullptr;
    QLabel *summaryLabel = nullptr;
    QLabel *statusLabel = nullptr;

    QLabel *detailTitle = nullptr;
    QLabel *detailEmployeeNo = nullptr;
    QLabel *detailRole = nullptr;
    QLabel *detailAccount = nullptr;
    QLabel *detailPhone = nullptr;
    QLabel *detailStatus = nullptr;
    QLabel *detailLastLogin = nullptr;
    QLabel *detailNote = nullptr;
    QLabel *blacklistSummary = nullptr;
    QLabel *blacklistNames = nullptr;

    QPushButton *addButton = nullptr;
    QPushButton *editButton = nullptr;
    QPushButton *enableButton = nullptr;
    QPushButton *disableButton = nullptr;
    QPushButton *passwordButton = nullptr;
};

#endif
