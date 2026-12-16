#ifndef LIBRARY_COMMON_LOGINPAGE_H
#define LIBRARY_COMMON_LOGINPAGE_H

#include <QWidget>

class QLineEdit;

class LoginPage final : public QWidget
{
    Q_OBJECT
public:
    explicit LoginPage(QWidget *parent = nullptr);

    QString username() const;
    QString password() const;
    void clearInputs();

signals:
    void loginRequested();

private:
    QLineEdit *usernameEdit = nullptr;
    QLineEdit *passwordEdit = nullptr;
};

#endif
