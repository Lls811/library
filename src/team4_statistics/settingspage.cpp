#include "include/team4_statistics/settingspage.h"

#include "include/team4_statistics/informationservice.h"

#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTime>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace Library::Team4 {

SettingsPage::SettingsPage(InformationService *service, QWidget *parent)
    : QWidget(parent), service(service)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("系统设置"));
    auto titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 6);
    titleFont.setBold(true);
    title->setFont(titleFont);
    root->addWidget(title);

    // 基本信息
    auto *basicBox = new QGroupBox(QStringLiteral("基本信息"));
    auto *basicForm = new QFormLayout(basicBox);
    libraryNameEdit = new QLineEdit;
    libraryNameEdit->setPlaceholderText(QStringLiteral("例如：中山大学图书馆"));
    basicForm->addRow(QStringLiteral("馆名"), libraryNameEdit);
    root->addWidget(basicBox);

    // 开放时间
    auto *timeBox = new QGroupBox(QStringLiteral("开放时间"));
    auto *timeForm = new QFormLayout(timeBox);
    openingEdit = new QTimeEdit;
    openingEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    closingEdit = new QTimeEdit;
    closingEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    timeForm->addRow(QStringLiteral("开馆时间"), openingEdit);
    timeForm->addRow(QStringLiteral("闭馆时间"), closingEdit);
    root->addWidget(timeBox);

    // 借阅规则
    auto *ruleBox = new QGroupBox(QStringLiteral("借阅规则"));
    auto *ruleForm = new QFormLayout(ruleBox);
    loanDaysSpin = new QSpinBox;
    loanDaysSpin->setRange(1, 365);
    loanDaysSpin->setSuffix(QStringLiteral(" 天"));
    renewalsSpin = new QSpinBox;
    renewalsSpin->setRange(0, 10);
    renewalsSpin->setSuffix(QStringLiteral(" 次"));
    fineSpin = new QDoubleSpinBox;
    fineSpin->setRange(0.0, 100.0);
    fineSpin->setDecimals(2);
    fineSpin->setSuffix(QStringLiteral(" 元/天"));
    ruleForm->addRow(QStringLiteral("借阅期限"), loanDaysSpin);
    ruleForm->addRow(QStringLiteral("最多续借"), renewalsSpin);
    ruleForm->addRow(QStringLiteral("逾期罚金"), fineSpin);
    root->addWidget(ruleBox);

    auto *actions = new QHBoxLayout;
    auto *saveButton = new QPushButton(QStringLiteral("保存设置"));
    auto *resetButton = new QPushButton(QStringLiteral("还原"));
    statusLabel = new QLabel;
    statusLabel->setStyleSheet(QStringLiteral("color:#059669;"));

    actions->addWidget(saveButton);
    actions->addWidget(resetButton);
    actions->addStretch();
    actions->addWidget(statusLabel);
    root->addLayout(actions);
    root->addStretch();

    connect(saveButton, &QPushButton::clicked, this, &SettingsPage::save);
    connect(resetButton, &QPushButton::clicked, this, &SettingsPage::reload);

    loadToUi();
}

void SettingsPage::loadToUi()
{
    if (!service) {
        return;
    }
    const auto info = service->information();
    libraryNameEdit->setText(info.libraryName);

    auto opening = QTime::fromString(info.openingTime, QStringLiteral("HH:mm"));
    auto closing = QTime::fromString(info.closingTime, QStringLiteral("HH:mm"));
    openingEdit->setTime(opening.isValid() ? opening : QTime(8, 0));
    closingEdit->setTime(closing.isValid() ? closing : QTime(22, 0));

    loanDaysSpin->setValue(info.loanDays);
    renewalsSpin->setValue(info.maxRenewals);
    fineSpin->setValue(info.overdueFineCentsPerDay / 100.0);
    statusLabel->clear();
}

void SettingsPage::reload()
{
    loadToUi();
}

void SettingsPage::save()
{
    if (!service) {
        return;
    }

    SystemInformation info;
    info.libraryName = libraryNameEdit->text();
    info.openingTime = openingEdit->time().toString(QStringLiteral("HH:mm"));
    info.closingTime = closingEdit->time().toString(QStringLiteral("HH:mm"));
    info.loanDays = loanDaysSpin->value();
    info.maxRenewals = renewalsSpin->value();
    info.overdueFineCentsPerDay = qRound(fineSpin->value() * 100.0);

    const auto result = service->updateInformation(info);
    if (result.ok) {
        statusLabel->setStyleSheet(QStringLiteral("color:#059669;"));
        statusLabel->setText(result.message.isEmpty() ? QStringLiteral("已保存") : result.message);
        emit informationSaved();
    } else {
        statusLabel->setStyleSheet(QStringLiteral("color:#DC2626;"));
        statusLabel->setText(result.message);
    }
}

} // namespace Library::Team4
