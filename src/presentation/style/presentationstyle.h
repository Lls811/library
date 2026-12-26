#ifndef LIBRARY_PRESENTATION_STYLE_H
#define LIBRARY_PRESENTATION_STYLE_H

// 旧版 team4 局部蓝色规范已废弃，全站改用 style/*.qss 的统一设计令牌。
// 现在全站只使用 style/*.qss 的一套设计令牌，由 StyleLoader::applyGlobalStyle()
// 通过 qApp->setStyleSheet() 统一加载；本头文件仅保留兼容的页面辅助函数，
// 不再设置局部样式表，避免覆盖全局样式。

#include <QCursor>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

namespace Library::Presentation::Style {

// 兼容旧调用点：统一 QSS 已全局加载，此处返回空串。
inline QString pageStyleSheet() { return QString(); }

inline void applyPageStyle(QWidget *page)
{
    page->setObjectName(QStringLiteral("team4Page"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    // 不再 page->setStyleSheet(...)，让 style/*.qss 的全局令牌生效。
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

// 主/次/危险按钮统一入口；kind 动态属性由 forms.qss 解析。
inline QPushButton *makeButton(const QString &text,
                               const QString &kind = QStringLiteral("secondary"))
{
    auto *button = new QPushButton(text);
    button->setCursor(Qt::PointingHandCursor);
    button->setProperty("kind", kind);
    return button;
}

// 状态条：成功绿色、失败红色（main.qss 的 #statusBanner[state=...]）。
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
    label->style()->unpolish(label);
    label->style()->polish(label);
    label->setText(text);
    label->setVisible(!text.isEmpty());
}

} // namespace Library::Presentation::Style

#endif // LIBRARY_PRESENTATION_STYLE_H
