#ifndef LIBRARY_TEAM3_USERS_READERMANAGEMENTPAGE_H
#define LIBRARY_TEAM3_USERS_READERMANAGEMENTPAGE_H

#include "../common/library_api.h"

#include <QWidget>

namespace Library::Team3 {
class UserService;
}

class QLineEdit;
class QTableWidget;

class ReaderManagementPage final : public QWidget
{
    Q_OBJECT
public:
    ReaderManagementPage(Library::Team3::UserService &userService,
                         QList<Reader> &readers, const QList<Library::Worker> &workers,
                         int &nextReaderId, QWidget *parent = nullptr);

    void refresh();

signals:
    void dataChanged();
    void loansChanged();
    void errorOccurred(const QString &message);

private:
    Reader *selectedReader();
    void addReader();
    void editReader();
    void toggleReaderEnabled();
    void toggleReaderBlacklist();
    void changeReaderPassword();

    Library::Team3::UserService &userService;
    QList<Reader> &readers;
    const QList<Library::Worker> &workers;
    int &nextReaderId;
    QLineEdit *search = nullptr;
    QLineEdit *nameEdit = nullptr;
    QLineEdit *typeEdit = nullptr;
    QLineEdit *phoneEdit = nullptr;
    QLineEdit *usernameEdit = nullptr;
    QLineEdit *passwordEdit = nullptr;
    QTableWidget *table = nullptr;
};

#endif
