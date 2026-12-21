#include "presentation/pages/loginpage.h"

#include "presentation/widgets/mainwindow_ui.h"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

LoginPage::LoginPage(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 36, 24, 36);
    root->addStretch();
    auto *center = new QHBoxLayout;
    center->addStretch();
    auto *box = new QFrame;
    box->setObjectName(QStringLiteral("loginPanel"));
    box->setMaximumWidth(460);
    auto *panel = new QVBoxLayout(box);
    panel->setContentsMargins(32, 30, 32, 30);
    panel->setSpacing(16);
    auto *title = new QLabel(QStringLiteral("欢迎使用图书馆"));
    title->setObjectName(QStringLiteral("pageTitle"));
    title->setAlignment(Qt::AlignCenter);
    auto *subtitle = new QLabel(QStringLiteral("图书管理与借阅服务"));
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet(QStringLiteral("color:#6B7778;"));
    panel->addWidget(title);
    panel->addWidget(subtitle);

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft);
    form->setSpacing(12);
    usernameEdit = new QLineEdit;
    passwordEdit = new QLineEdit;
    passwordEdit->setEchoMode(QLineEdit::Password);
    usernameEdit->setPlaceholderText(QStringLiteral("请输入数据库中的账号"));
    passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    form->addRow(QStringLiteral("用户名"), usernameEdit);
    form->addRow(QStringLiteral("密码"), passwordEdit);

    auto *loginButton = MainWindowUi::createButton(QStringLiteral("登录"));
    loginButton->setObjectName(QStringLiteral("primaryButton"));
    panel->addLayout(form);
    panel->addWidget(loginButton);
    center->addWidget(box);
    center->addStretch();
    root->addLayout(center);
    root->addStretch();

    connect(loginButton, &QPushButton::clicked, this, &LoginPage::loginRequested);
    connect(passwordEdit, &QLineEdit::returnPressed, this, &LoginPage::loginRequested);
}

QString LoginPage::username() const
{
    return usernameEdit->text();
}

QString LoginPage::password() const
{
    return passwordEdit->text();
}

void LoginPage::clearInputs()
{
    usernameEdit->clear();
    passwordEdit->clear();
}
