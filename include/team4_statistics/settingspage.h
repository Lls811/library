#ifndef LIBRARY_TEAM4_SETTINGSPAGE_H
#define LIBRARY_TEAM4_SETTINGSPAGE_H

// 队员 4：系统设置页面（开闭馆时间、借阅期限、续借次数、逾期罚金）。

#include <QWidget>

class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTimeEdit;

namespace Library::Team4 {

class InformationService;

class SettingsPage final : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPage(InformationService *service, QWidget *parent = nullptr);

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

    InformationService *service = nullptr;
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

} // namespace Library::Team4

#endif // LIBRARY_TEAM4_SETTINGSPAGE_H
