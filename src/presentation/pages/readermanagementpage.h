#ifndef LIBRARY_PRESENTATION_READERMANAGEMENTPAGE_H
#define LIBRARY_PRESENTATION_READERMANAGEMENTPAGE_H

#include "application/contracts/PresentationContracts.h"
#include "common/OperationResult.h"
#include "common/Session.h"
#include "domain/User.h"

#include <QWidget>
#include <optional>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class ReaderManagementPage final : public QWidget
{
    Q_OBJECT
public:
    explicit ReaderManagementPage(Library::Application::IUserFacade &userService,
                                  QWidget *parent = nullptr, bool loadOnCreate = true);

    void setSession(const Library::Session &session);
    void refresh();

signals:
    void dataChanged();
    void loansChanged();
    void errorOccurred(const QString &message);

private:
    std::optional<Reader> selectedReader();
    void syncBlacklistButton();
    void addReader();
    void editReader();
    void toggleReaderEnabled();
    void toggleReaderBlacklist();
    void changeReaderPassword();

    Library::Application::IUserFacade &userService;
    Library::Session session;
    QLineEdit *search = nullptr;
    QLineEdit *nameEdit = nullptr;
    QLineEdit *typeEdit = nullptr;
    QLineEdit *phoneEdit = nullptr;
    QLineEdit *usernameEdit = nullptr;
    QLineEdit *passwordEdit = nullptr;
    QTableWidget *table = nullptr;
    QLabel *statusLabel = nullptr;
    QPushButton *blacklistButton = nullptr;
};

#endif
