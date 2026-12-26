#include "presentation/dialogs/databasesetupdialog.h"

#include "infrastructure/mysql/MySqlConnection.h"
#include "presentation/style/presentationstyle.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace Library::Presentation {
namespace {

using Library::Infrastructure::ConnectionConfig;
namespace ConnectionSettings = Library::Infrastructure::ConnectionSettings;

constexpr int kDialogWidth = 470;

} // namespace

DatabaseSetupDialog::DatabaseSetupDialog(const ConnectionConfig &initial, bool firstRun,
                                         const QString &reason, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("uiDatabaseSetupDialog"));
    setWindowTitle(firstRun ? QStringLiteral("首次连接数据库")
                            : QStringLiteral("数据库连接设置"));
    setFixedWidth(kDialogWidth);
    setModal(true);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 18);
    root->setSpacing(12);

    auto *title = new QLabel(firstRun ? QStringLiteral("首次连接数据库")
                                      : QStringLiteral("数据库连接设置"), this);
    title->setObjectName(QStringLiteral("uiDialogTitle"));
    root->addWidget(title);

    auto *subtitle = new QLabel(
        firstRun
            ? QStringLiteral("填写 MySQL 连接信息。测试通过后会保存到本机，"
                             "之后启动无需再设置环境变量或运行脚本。")
            : QStringLiteral("可修改连接参数并测试；保存后下次启动自动使用新配置。"),
        this);
    subtitle->setObjectName(QStringLiteral("uiDialogText"));
    subtitle->setWordWrap(true);
    root->addWidget(subtitle);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("uiCard"));
    auto *form = new QFormLayout(card);
    form->setContentsMargins(18, 16, 18, 16);
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    hostEdit = new QLineEdit(card);
    hostEdit->setPlaceholderText(QStringLiteral("127.0.0.1"));
    form->addRow(QStringLiteral("主机"), hostEdit);

    portSpin = new QSpinBox(card);
    portSpin->setRange(1, 65535);
    portSpin->setValue(3306);
    form->addRow(QStringLiteral("端口"), portSpin);

    databaseEdit = new QLineEdit(card);
    databaseEdit->setPlaceholderText(QStringLiteral("library_mvp"));
    form->addRow(QStringLiteral("数据库名"), databaseEdit);

    userEdit = new QLineEdit(card);
    userEdit->setPlaceholderText(QStringLiteral("例如 library_app"));
    form->addRow(QStringLiteral("用户名"), userEdit);

    auto *passwordRow = new QWidget(card);
    auto *passwordLayout = new QHBoxLayout(passwordRow);
    passwordLayout->setContentsMargins(0, 0, 0, 0);
    passwordLayout->setSpacing(8);
    passwordEdit = new QLineEdit(passwordRow);
    passwordEdit->setEchoMode(QLineEdit::Password);
    passwordEdit->setPlaceholderText(QStringLiteral("数据库账号密码"));
    passwordLayout->addWidget(passwordEdit, 1);
    showPasswordCheck = new QCheckBox(QStringLiteral("显示"), passwordRow);
    passwordLayout->addWidget(showPasswordCheck);
    form->addRow(QStringLiteral("密码"), passwordRow);
    root->addWidget(card);

    noticeBar = new QLabel(this);
    noticeBar->setObjectName(QStringLiteral("uiNoticeBar"));
    noticeBar->setWordWrap(true);
    noticeBar->hide();
    root->addWidget(noticeBar);
    noticeTimer = new QTimer(this);
    noticeTimer->setSingleShot(true);
    connect(noticeTimer, &QTimer::timeout, this, [this] {
        noticeBar->clear();
        noticeBar->hide();
    });

    auto *location = new QLabel(
        QStringLiteral("配置保存在：%1").arg(ConnectionSettings::storageDescription()), this);
    location->setObjectName(QStringLiteral("uiSetupFoot"));
    location->setWordWrap(true);
    root->addWidget(location);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    auto *testButton = Style::makeButton(QStringLiteral("测试连接"), QStringLiteral("secondary"));
    auto *cancelButton = Style::makeButton(QStringLiteral("取消"), QStringLiteral("ghost"));
    auto *saveButton = Style::makeButton(firstRun ? QStringLiteral("保存并启动")
                                                  : QStringLiteral("保存配置"),
                                         QStringLiteral("primary"));
    buttons->addWidget(testButton);
    buttons->addStretch();
    buttons->addWidget(cancelButton);
    buttons->addWidget(saveButton);
    root->addLayout(buttons);

    populate(initial);

    connect(showPasswordCheck, &QCheckBox::toggled, this, [this](bool checked) {
        passwordEdit->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(testButton, &QPushButton::clicked, this, &DatabaseSetupDialog::testConnection);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &DatabaseSetupDialog::saveAndAccept);

    if (!reason.isEmpty()) {
        notice(QStringLiteral("err"), reason);
    } else if (!firstRun) {
        notice(QStringLiteral("info"),
               QStringLiteral("修改配置并测试通过后保存；部分变更需重启应用后完全生效。"));
    }
}

void DatabaseSetupDialog::populate(const ConnectionConfig &config)
{
    ConnectionConfig cfg = config;
    cfg.normalise();
    hostEdit->setText(cfg.host);
    portSpin->setValue(cfg.port);
    databaseEdit->setText(cfg.database);
    userEdit->setText(cfg.user);
    passwordEdit->setText(cfg.password);
    savedConfig = cfg;
}

ConnectionConfig DatabaseSetupDialog::readConfig() const
{
    ConnectionConfig cfg;
    cfg.host = hostEdit->text();
    cfg.port = portSpin->value();
    cfg.database = databaseEdit->text();
    cfg.user = userEdit->text();
    cfg.password = passwordEdit->text();
    cfg.normalise();
    return cfg;
}

void DatabaseSetupDialog::notice(const QString &tone, const QString &text, int milliseconds)
{
    noticeBar->setProperty("tone", tone);
    noticeBar->style()->unpolish(noticeBar);
    noticeBar->style()->polish(noticeBar);
    noticeBar->setText(text);
    noticeBar->setVisible(!text.isEmpty());
    // 操作结果类提示到时自动收起；向导说明与错误原因保持常驻直到用户操作。
    if (milliseconds > 0 && !text.isEmpty()) {
        noticeTimer->start(milliseconds);
    } else {
        noticeTimer->stop();
    }
}

void DatabaseSetupDialog::testConnection()
{
    const ConnectionConfig cfg = readConfig();
    QString error;
    if (!MySqlConnection::testConnection(cfg, &error)) {
        notice(QStringLiteral("err"), error, 8000);
        return;
    }
    notice(QStringLiteral("ok"),
           QStringLiteral("连接成功：%1。现在可以保存配置。").arg(cfg.endpoint()), 6000);
}

void DatabaseSetupDialog::saveAndAccept()
{
    const ConnectionConfig cfg = readConfig();
    if (!cfg.isComplete()) {
        notice(QStringLiteral("warn"),
               QStringLiteral("请填写用户名与密码，并确认主机、端口和数据库名。"), 6000);
        return;
    }
    QString error;
    if (!MySqlConnection::testConnection(cfg, &error)) {
        notice(QStringLiteral("err"), QStringLiteral("保存前连接测试失败：") + error, 8000);
        return;
    }
    if (!ConnectionSettings::save(cfg, &error)) {
        notice(QStringLiteral("err"), error, 8000);
        return;
    }
    savedConfig = cfg;
    accept();
}

ConnectionConfig DatabaseSetupDialog::config() const
{
    return savedConfig;
}

bool DatabaseSetupDialog::configure(QWidget *parent, const QString &reason)
{
    const ConnectionConfig current = ConnectionSettings::load();
    DatabaseSetupDialog dialog(current, !current.isComplete(), reason, parent);
    return dialog.exec() == QDialog::Accepted;
}

} // namespace Library::Presentation
