#ifndef LIBRARY_PRESENTATION_DATABASESETUPDIALOG_H
#define LIBRARY_PRESENTATION_DATABASESETUPDIALOG_H

// 首次运行（或已保存配置失效时）的数据库连接向导：
// 采集连接参数 -> 测试连接 -> 持久化到本机用户配置，之后启动自动读取。

#include "infrastructure/config/ConnectionSettings.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTimer;

namespace Library::Presentation {

class DatabaseSetupDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit DatabaseSetupDialog(const Library::Infrastructure::ConnectionConfig &initial,
                                 bool firstRun, const QString &reason = {},
                                 QWidget *parent = nullptr);

    Library::Infrastructure::ConnectionConfig config() const;

    // 运行时重新配置入口；返回 true 表示用户保存了新配置。
    static bool configure(QWidget *parent, const QString &reason = {});

private slots:
    void testConnection();
    void saveAndAccept();

private:
    void populate(const Library::Infrastructure::ConnectionConfig &config);
    Library::Infrastructure::ConnectionConfig readConfig() const;
    // milliseconds = 0 表示常驻（向导说明 / 首次进入的原因）；>0 到时自动消失。
    void notice(const QString &tone, const QString &text, int milliseconds = 0);

    QLineEdit *hostEdit = nullptr;
    QSpinBox *portSpin = nullptr;
    QLineEdit *databaseEdit = nullptr;
    QLineEdit *userEdit = nullptr;
    QLineEdit *passwordEdit = nullptr;
    QCheckBox *showPasswordCheck = nullptr;
    QLabel *noticeBar = nullptr;
    QTimer *noticeTimer = nullptr;
    Library::Infrastructure::ConnectionConfig savedConfig;
};

} // namespace Library::Presentation

#endif // LIBRARY_PRESENTATION_DATABASESETUPDIALOG_H
