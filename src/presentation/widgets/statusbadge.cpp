#include "presentation/widgets/statusbadge.h"

#include <QStyle>

namespace Library::Presentation {

StatusBadge::StatusBadge(QWidget *parent)
    : StatusBadge(Tone::Info, QString(), parent)
{
}

StatusBadge::StatusBadge(Tone tone, const QString &text, QWidget *parent)
    : QLabel(parent)
{
    setObjectName(QStringLiteral("statusBadge"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAlignment(Qt::AlignCenter);
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    setStatus(tone, text);
}

void StatusBadge::setStatus(Tone tone, const QString &text)
{
    currentTone = tone;
    currentText = text;
    // 用 5px 圆点字符模拟令牌中的 ::before 圆点，避免引入自定义绘制。
    setText(QStringLiteral("●  %1").arg(text));
    setProperty("tone", toneName(tone));
    style()->unpolish(this);
    style()->polish(this);
}

QString StatusBadge::toneName(Tone tone)
{
    switch (tone) {
    case Tone::Ok:   return QStringLiteral("ok");
    case Tone::Info: return QStringLiteral("info");
    case Tone::Warn: return QStringLiteral("warn");
    case Tone::Err:  return QStringLiteral("err");
    case Tone::Gray: return QStringLiteral("gray");
    }
    return QStringLiteral("info");
}

StatusBadge::Tone StatusBadge::toneOf(const QString &name)
{
    if (name == QStringLiteral("ok")) return Tone::Ok;
    if (name == QStringLiteral("warn")) return Tone::Warn;
    if (name == QStringLiteral("err")) return Tone::Err;
    if (name == QStringLiteral("gray")) return Tone::Gray;
    return Tone::Info;
}

} // namespace Library::Presentation
