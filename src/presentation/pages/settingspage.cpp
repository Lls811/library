#include "presentation/pages/settingspage.h"

#include "application/SettingsApplicationService.h"
#include "presentation/style/presentationstyle.h"

#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTime>
#include <QTimeEdit>
#include <QVBoxLayout>

namespace Library::Presentation {

SettingsPage::SettingsPage(Application::SettingsApplicationService *service, QWidget *parent)
    : QWidget(parent), service(service)
{
    Style::applyPageStyle(this);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    root->addWidget(Style::makeHeader(
        QStringLiteral("系统设置"),
        QStringLiteral("维护图书馆名称、开放时间与借阅规则；保存后立即生效。")));

    // 按 6 组分组（2 列栅格）：基本信息 / 开放时间 / 借阅期限 / 续借规则 / 逾期罚金 / 保存与反馈。
    auto *groups = new QGridLayout;
    groups->setHorizontalSpacing(14);
    groups->setVerticalSpacing(14);
    root->addLayout(groups);

    auto *basicBox = new QGroupBox(QStringLiteral("基本信息"));
    auto *basicForm = new QFormLayout(basicBox);
    basicForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    basicForm->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    libraryNameEdit = new QLineEdit;
    libraryNameEdit->setPlaceholderText(QStringLiteral("例如：中山大学图书馆"));
    nameError = new QLabel;
    nameError->setObjectName(QStringLiteral("fieldError"));
    nameError->hide();
    basicForm->addRow(QStringLiteral("馆名"), libraryNameEdit);
    basicForm->addRow(nameError);
    groups->addWidget(basicBox, 0, 0);

    auto *timeBox = new QGroupBox(QStringLiteral("开放时间"));
    auto *timeForm = new QFormLayout(timeBox);
    timeForm->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    timeForm->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    openingEdit = new QTimeEdit;
    openingEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    closingEdit = new QTimeEdit;
    closingEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    timeError = new QLabel;
    timeError->setObjectName(QStringLiteral("fieldError"));
    timeError->hide();
    timeForm->addRow(QStringLiteral("开馆时间"), openingEdit);
    timeForm->addRow(QStringLiteral("闭馆时间"), closingEdit);
    timeForm->addRow(timeError);
    groups->addWidget(timeBox, 0, 1);

    auto *loanBox = new QGroupBox(QStringLiteral("借阅期限"));
    auto *loanForm = new QFormLayout(loanBox);
    loanDaysSpin = new QSpinBox;
    loanDaysSpin->setRange(1, 365);
    loanDaysSpin->setSuffix(QStringLiteral(" 天"));
    loanForm->addRow(QStringLiteral("单次借期"), loanDaysSpin);
    auto *loanHint = new QLabel(QStringLiteral("读者每次借阅可保留的天数。"));
    loanHint->setObjectName(QStringLiteral("uiMuted"));
    loanForm->addRow(loanHint);
    groups->addWidget(loanBox, 1, 0);

    auto *renewBox = new QGroupBox(QStringLiteral("续借规则"));
    auto *renewForm = new QFormLayout(renewBox);
    renewalsSpin = new QSpinBox;
    renewalsSpin->setRange(0, 10);
    renewalsSpin->setSuffix(QStringLiteral(" 次"));
    renewForm->addRow(QStringLiteral("最多续借"), renewalsSpin);
    auto *renewHint = new QLabel(QStringLiteral("设为 0 表示不允许续借。"));
    renewHint->setObjectName(QStringLiteral("uiMuted"));
    renewForm->addRow(renewHint);
    groups->addWidget(renewBox, 1, 1);

    auto *fineBox = new QGroupBox(QStringLiteral("逾期罚金"));
    auto *fineForm = new QFormLayout(fineBox);
    fineSpin = new QDoubleSpinBox;
    fineSpin->setRange(0.0, 100.0);
    fineSpin->setDecimals(2);
    fineSpin->setSuffix(QStringLiteral(" 元/天"));
    fineForm->addRow(QStringLiteral("罚金标准"), fineSpin);
    auto *fineHint = new QLabel(QStringLiteral("按逾期天数累计，设为 0 表示不收取。"));
    fineHint->setObjectName(QStringLiteral("uiMuted"));
    fineForm->addRow(fineHint);
    groups->addWidget(fineBox, 2, 0);

    auto *actionBox = new QGroupBox(QStringLiteral("保存与反馈"));
    auto *actionLayout = new QVBoxLayout(actionBox);
    auto *actions = new QHBoxLayout;
    actions->setSpacing(8);
    auto *saveButton = Style::makeButton(QStringLiteral("保存设置"), QStringLiteral("primary"));
    auto *resetButton = Style::makeButton(QStringLiteral("撤销修改"), QStringLiteral("secondary"));
    statusBanner = Style::makeStatusBanner();
    actions->addWidget(saveButton);
    actions->addWidget(resetButton);
    actions->addStretch();
    actionLayout->addLayout(actions);
    actionLayout->addWidget(statusBanner);
    actionLayout->addStretch();
    groups->addWidget(actionBox, 2, 1);

    root->addStretch();

    connect(saveButton, &QPushButton::clicked, this, &SettingsPage::save);
    connect(resetButton, &QPushButton::clicked, this, &SettingsPage::reload);

    loadToUi();
}

void SettingsPage::setSession(const Library::Session &currentSession)
{
    session = currentSession;
}

void SettingsPage::clearErrors()
{
    if (nameError) {
        nameError->clear();
        nameError->hide();
    }
    if (timeError) {
        timeError->clear();
        timeError->hide();
    }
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

    clearErrors();
    statusBanner->hide();
    statusBanner->clear();
}

void SettingsPage::reload()
{
    refreshFromStore();
}

void SettingsPage::refreshFromStore()
{
    if (!service) {
        return;
    }
    const auto result = service->reload();
    if (!result.ok) {
        Style::showStatus(statusBanner, false, result.message);
        return;
    }
    loadToUi();
}

void SettingsPage::save()
{
    if (!service) {
        return;
    }

    clearErrors();
    statusBanner->hide();

    if (libraryNameEdit->text().trimmed().isEmpty()) {
        nameError->setText(QStringLiteral("馆名不能为空，请填写后重试。"));
        nameError->show();
        libraryNameEdit->setFocus();
        return;
    }
    if (openingEdit->time() >= closingEdit->time()) {
        timeError->setText(QStringLiteral("开馆时间必须早于闭馆时间。"));
        timeError->show();
        openingEdit->setFocus();
        return;
    }

    SystemInformation info;
    info.libraryName = libraryNameEdit->text();
    info.openingTime = openingEdit->time().toString(QStringLiteral("HH:mm"));
    info.closingTime = closingEdit->time().toString(QStringLiteral("HH:mm"));
    info.loanDays = loanDaysSpin->value();
    info.maxRenewals = renewalsSpin->value();
    info.overdueFineCentsPerDay = qRound(fineSpin->value() * 100.0);

    const auto result = service->updateInformation(session, info);
    Style::showStatus(statusBanner, result.ok,
                      result.message.isEmpty()
                          ? (result.ok ? QStringLiteral("已保存") : QStringLiteral("保存失败"))
                          : result.message);
    if (result.ok) {
        emit informationSaved();
    }
}

} // namespace Library::Presentation
