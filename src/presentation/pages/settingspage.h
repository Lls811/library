#ifndef LIBRARY_PRESENTATION_SETTINGSPAGE_H
#define LIBRARY_PRESENTATION_SETTINGSPAGE_H

// 队员 4：系统设置页面（开闭馆时间、借阅期限、续借次数、逾期罚金）。

#include "application/SettingsApplicationService.h"
#include "common/Session.h"

#include <QWidget>

class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTimeEdit;

namespace Library::Presentation {

class SettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPage(Application::SettingsApplicationService *service, QWidget *parent = nullptr);

    void setSession(const Library::Session &session);

public slots:
    void refreshFromStore();

signals:
    void informationSaved();

private slots:
    void save();
    void reload();

private:
    void loadToUi();
    void clearErrors();

    Application::SettingsApplicationService *service = nullptr;
    Library::Session session;
    QLineEdit *libraryNameEdit = nullptr;
    QTimeEdit *openingEdit = nullptr;
    QTimeEdit *closingEdit = nullptr;
    QSpinBox *loanDaysSpin = nullptr;
    QSpinBox *renewalsSpin = nullptr;
    QDoubleSpinBox *fineSpin = nullptr;
    QLabel *nameError = nullptr;
    QLabel *timeError = nullptr;
    QLabel *statusBanner = nullptr;
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_SETTINGSPAGE_H
