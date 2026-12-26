#ifndef LIBRARY_PRESENTATION_STYLE_TOKENS_H
#define LIBRARY_PRESENTATION_STYLE_TOKENS_H

// 设计令牌（与 style/*.qss 一一对应）。C++ 自绘控件只从这里取色，不内联色值。
#include <QColor>
#include <QFont>
#include <QString>

namespace Library::Presentation::Tokens {

inline const QColor Background(QStringLiteral("#F5F8F9"));
inline const QColor Primary(QStringLiteral("#198CA5"));
inline const QColor PrimaryDark(QStringLiteral("#14788D"));
inline const QColor Heading(QStringLiteral("#176F82"));
inline const QColor Card(QStringLiteral("#FFFFFF"));
inline const QColor Success(QStringLiteral("#299D70"));
inline const QColor Warning(QStringLiteral("#E6A23C"));
inline const QColor Danger(QStringLiteral("#D9534F"));
inline const QColor Muted(QStringLiteral("#64777D"));
inline const QColor Line(QStringLiteral("#E3EBED"));
inline const QColor LineSoft(QStringLiteral("#EFF4F5"));
inline const QColor Text(QStringLiteral("#263B42"));
inline const QColor Text2(QStringLiteral("#5B6F75"));
inline const QColor Soft(QStringLiteral("#EAF6F8"));
inline const QColor Soft2(QStringLiteral("#F2FAFB"));
inline const QColor Grid(QStringLiteral("#EFF4F5"));
inline const QColor Series1(QStringLiteral("#198CA5"));
inline const QColor Series2(QStringLiteral("#4FB6C9"));
inline const QColor Series3(QStringLiteral("#8FD3DE"));
inline const QColor Series4(QStringLiteral("#B9E3EA"));
inline const QColor Series5(QStringLiteral("#DCEFF2"));
inline const QColor BarBase(QStringLiteral("#8FCBD8"));
inline const QColor SuccessLight(QStringLiteral("#EAF7F0"));
inline const QColor WarningLight(QStringLiteral("#FDF5E7"));
inline const QColor DangerLight(QStringLiteral("#FCEDEC"));

inline constexpr int RadiusCard = 10;
inline constexpr int RadiusControl = 8;
inline constexpr int NavExpanded = 220;
inline constexpr int ToolbarHeight = 64;
inline constexpr int TitleBarHeight = 30;
inline constexpr int ControlHeight = 34;
inline constexpr int DrawerWidth = 400;
inline constexpr int WindowWidth = 1200;
inline constexpr int WindowHeight = 760;
inline constexpr int MinWindowWidth = 1000;
inline constexpr int MinWindowHeight = 650;
// 登录壳允许自由缩放：只要放得下 460px 的登录卡片即可。
inline constexpr int LoginMinWindowWidth = 560;
inline constexpr int LoginMinWindowHeight = 420;

inline QFont font(int pointSize = -1, bool bold = false)
{
    QFont f;
    f.setFamily(QStringLiteral("Microsoft YaHei"));
    if (pointSize > 0) f.setPointSize(pointSize);
    f.setBold(bold);
    return f;
}

inline QString colorName(const QColor &c) { return c.name(); }

} // namespace Library::Presentation::Tokens

#endif // LIBRARY_PRESENTATION_STYLE_TOKENS_H
