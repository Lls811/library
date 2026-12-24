#ifndef LIBRARY_TEAM4_STYLE_H
#define LIBRARY_TEAM4_STYLE_H

// 队员 4：本模块四个页面共用的视觉规范。
// 只作用于 team4 的页面（页面根节点 objectName = team4Page），不修改全局样式，
// 避免和队长负责的主框架、其他队员的页面产生冲突。
//
// 统一规则：
//   主色 #198CA5 / 成功 #299D70 / 危险 #D9534F
//   页面背景 #F5F8F9、卡片白底、边框 #DFEAEC、圆角 6~8px
//   页面边距 20、模块间距 16
//   主操作 primary、次操作 secondary、危险操作 danger

#include <QCursor>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

namespace Library::Team4::Style {

inline QString pageStyleSheet()
{
    return QString::fromUtf8(R"QSS(
QWidget#team4Page { background: #F5F8F9; color: #24363B;
                   font-family: "Microsoft YaHei", "Segoe UI"; font-size: 13px; }
QLabel#pageTitle { font-size: 24px; font-weight: 700; color: #176F82; }
QLabel#pageSubtitle { font-size: 12px; color: #64777D; }
QLabel#sectionTitle { font-size: 14px; font-weight: 600; color: #34484D; }
QLabel#emptyHint { color: #9AA9AC; font-size: 12px; padding: 10px; }
QLabel#fieldError { color: #D9534F; font-size: 12px; }
QLabel#statusBanner { font-size: 12px; padding: 6px 10px; border-radius: 6px; }
QLabel#statusBanner[state="success"] { color: #299D70; background: #EAF7F1; }
QLabel#statusBanner[state="error"] { color: #D9534F; background: #FDF2F1; }
QLabel#statCaption { color: #64777D; font-size: 12px; }
QLabel#statValue { color: #176F82; font-size: 24px; font-weight: 600; }
QFrame#statCard { background: #FFFFFF; border: 1px solid #DFEAEC; border-radius: 8px; }
QGroupBox { background: #FFFFFF; border: 1px solid #DFEAEC; border-radius: 8px;
            margin-top: 14px; padding: 14px 12px 10px 12px;
            font-weight: 600; color: #34484D; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; color: #176F82; }
QPushButton { min-height: 30px; padding: 0 14px; border: 1px solid #D8E3E6;
              border-radius: 6px; background: #FFFFFF; color: #34484D; }
QPushButton:hover { border-color: #198CA5; color: #198CA5; }
QPushButton:pressed { background: #E8F5F8; }
QPushButton:disabled { color: #9AA9AC; background: #F1F6F7; border-color: #DFEAEC; }
QPushButton[kind="primary"] { background: #198CA5; border-color: #198CA5; color: #FFFFFF; }
QPushButton[kind="primary"]:hover { background: #15778C; border-color: #15778C; color: #FFFFFF; }
QPushButton[kind="danger"] { color: #D9534F; border-color: #F2B8B4; }
QPushButton[kind="danger"]:hover { background: #FDF2F1; border-color: #D9534F; color: #D9534F; }
QLineEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox, QTimeEdit, QComboBox {
    min-height: 28px; padding: 2px 8px; border: 1px solid #D8E3E6;
    border-radius: 6px; background: #FFFFFF; selection-background-color: #CFEAF0; }
QLineEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus,
QTimeEdit:focus, QComboBox:focus { border-color: #198CA5; }
QTableWidget { background: #FFFFFF; border: 1px solid #DFEAEC; border-radius: 8px;
               gridline-color: #F1F6F7; }
QHeaderView::section { background: #F4F9FA; color: #64777D; border: none;
                       border-bottom: 1px solid #DFEAEC; padding: 6px 8px;
                       font-weight: 600; }
QTableWidget::item:selected { background: #E8F5F8; color: #24363B; }
)QSS");
}

// 给页面套上统一背景和样式。
inline void applyPageStyle(QWidget *page)
{
    page->setObjectName(QStringLiteral("team4Page"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    page->setStyleSheet(pageStyleSheet());
}

// 页面标题 + 一句说明，所有页面共用。
inline QWidget *makeHeader(const QString &title, const QString &subtitle)
{
    auto *header = new QWidget;
    auto *layout = new QVBoxLayout(header);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    auto *titleLabel = new QLabel(title);
    titleLabel->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(titleLabel);

    if (!subtitle.isEmpty()) {
        auto *subtitleLabel = new QLabel(subtitle);
        subtitleLabel->setObjectName(QStringLiteral("pageSubtitle"));
        subtitleLabel->setWordWrap(true);
        layout->addWidget(subtitleLabel);
    }
    return header;
}

// 主/次/危险按钮统一入口。
inline QPushButton *makeButton(const QString &text, const QString &kind = QStringLiteral("secondary"))
{
    auto *button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    button->setProperty("kind", kind);
    return button;
}

// 表单底部或页面顶部的状态条：成功绿色、失败红色。
inline QLabel *makeStatusBanner()
{
    auto *label = new QLabel;
    label->setObjectName(QStringLiteral("statusBanner"));
    label->setProperty("state", QStringLiteral("success"));
    label->hide();
    return label;
}

inline void showStatus(QWidget *banner, bool ok, const QString &text)
{
    auto *label = qobject_cast<QLabel *>(banner);
    if (!label) {
        return;
    }
    label->setProperty("state", ok ? QStringLiteral("success") : QStringLiteral("error"));
    // 动态属性变化后重新 polish，QSS 才能立即切换颜色。
    label->style()->unpolish(label);
    label->style()->polish(label);
    label->setText(text);
    label->setVisible(!text.isEmpty());
}

} // namespace Library::Team4::Style

#endif // LIBRARY_TEAM4_STYLE_H
