#ifndef LIBRARY_PRESENTATION_STYLE_H
#define LIBRARY_PRESENTATION_STYLE_H

// 队员 4：本模块四个页面共用的视觉规范。
// 只作用于 team4 的页面（页面根节点 objectName = team4Page），不修改全局样式，
// 避免和队长负责的主框架、其他队员的页面产生冲突。
//
// 统一规则：
//   主色 #2563EB / 成功 #047857 / 危险 #DC2626
//   页面背景 #F7F8FA、卡片白底、边框 #E5E7EB、圆角 6~8px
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

namespace Library::Presentation::Style {

inline QString pageStyleSheet()
{
    return QString::fromUtf8(R"QSS(
QWidget#team4Page { background: #F7F8FA; }
QLabel#pageTitle { font-size: 22px; font-weight: 600; color: #111827; }
QLabel#pageSubtitle { font-size: 12px; color: #6B7280; }
QLabel#sectionTitle { font-size: 13px; font-weight: 600; color: #374151; }
QLabel#emptyHint { color: #9CA3AF; font-size: 12px; padding: 10px; }
QLabel#fieldError { color: #DC2626; font-size: 12px; }
QLabel#statusBanner { font-size: 12px; padding: 6px 10px; border-radius: 6px; }
QLabel#statusBanner[state="success"] { color: #047857; background: #ECFDF5; }
QLabel#statusBanner[state="error"] { color: #B91C1C; background: #FEF2F2; }
QLabel#statCaption { color: #6B7280; font-size: 12px; }
QLabel#statValue { color: #1D4ED8; font-size: 24px; font-weight: 600; }
QFrame#statCard { background: #FFFFFF; border: 1px solid #E5E7EB; border-radius: 8px; }
QGroupBox { background: #FFFFFF; border: 1px solid #E5E7EB; border-radius: 8px;
            margin-top: 14px; padding: 14px 12px 10px 12px;
            font-weight: 600; color: #374151; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; }
QPushButton { min-height: 30px; padding: 0 14px; border: 1px solid #D1D5DB;
              border-radius: 6px; background: #FFFFFF; color: #374151; }
QPushButton:hover { border-color: #2563EB; color: #2563EB; }
QPushButton:pressed { background: #EFF6FF; }
QPushButton:disabled { color: #9CA3AF; background: #F3F4F6; border-color: #E5E7EB; }
QPushButton[kind="primary"] { background: #2563EB; border-color: #2563EB; color: #FFFFFF; }
QPushButton[kind="primary"]:hover { background: #1D4ED8; border-color: #1D4ED8; color: #FFFFFF; }
QPushButton[kind="danger"] { color: #DC2626; border-color: #FCA5A5; }
QPushButton[kind="danger"]:hover { background: #FEF2F2; border-color: #DC2626; color: #DC2626; }
QLineEdit, QPlainTextEdit, QSpinBox, QDoubleSpinBox, QTimeEdit, QComboBox {
    min-height: 28px; padding: 2px 8px; border: 1px solid #D1D5DB;
    border-radius: 6px; background: #FFFFFF; selection-background-color: #BFDBFE; }
QLineEdit:focus, QPlainTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus,
QTimeEdit:focus, QComboBox:focus { border-color: #2563EB; }
QTableWidget { background: #FFFFFF; border: 1px solid #E5E7EB; border-radius: 8px;
               gridline-color: #F3F4F6; }
QHeaderView::section { background: #F9FAFB; color: #6B7280; border: none;
                       border-bottom: 1px solid #E5E7EB; padding: 6px 8px;
                       font-weight: 600; }
QTableWidget::item:selected { background: #EFF6FF; color: #111827; }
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

} // namespace Library::Presentation::Style

#endif // LIBRARY_PRESENTATION_STYLE_H
