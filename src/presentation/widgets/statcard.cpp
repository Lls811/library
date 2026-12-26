#include "presentation/widgets/statcard.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QStyle>
#include <QVBoxLayout>

namespace Library::Presentation {

StatCard::StatCard(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("statCard"));
    setAttribute(Qt::WA_StyledBackground, true);
    setCursor(Qt::PointingHandCursor);
    setMinimumHeight(112);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 18, 16);
    root->setSpacing(0);

    auto *head = new QHBoxLayout;
    head->setSpacing(8);
    iconLabel = new QLabel(this);
    iconLabel->setObjectName(QStringLiteral("statIcon"));
    iconLabel->setFixedSize(32, 32);
    iconLabel->setAlignment(Qt::AlignCenter);
    iconLabel->hide();
    captionLabel = new QLabel(this);
    captionLabel->setObjectName(QStringLiteral("statCaption"));
    head->addWidget(iconLabel);
    head->addWidget(captionLabel, 1);
    root->addLayout(head);

    valueLabel = new QLabel(QStringLiteral("0"), this);
    valueLabel->setObjectName(QStringLiteral("statValue"));
    root->addSpacing(10);
    root->addWidget(valueLabel);

    auto *foot = new QHBoxLayout;
    foot->setSpacing(6);
    deltaLabel = new QLabel(this);
    deltaLabel->setObjectName(QStringLiteral("statDelta"));
    deltaLabel->hide();
    deltaEmphasis = new QLabel(this);
    deltaEmphasis->setObjectName(QStringLiteral("statUp"));
    deltaEmphasis->hide();
    foot->addWidget(deltaLabel);
    foot->addWidget(deltaEmphasis);
    foot->addStretch();
    root->addSpacing(8);
    root->addLayout(foot);
}

void StatCard::setCaption(const QString &caption) { captionLabel->setText(caption); }
void StatCard::setValue(const QString &value) { valueLabel->setText(value); }
void StatCard::setValue(qint64 value) { valueLabel->setText(QString::number(value)); }
void StatCard::setValueObjectName(const QString &name)
{
    valueLabel->setObjectName(name);
    valueLabel->style()->unpolish(valueLabel);
    valueLabel->style()->polish(valueLabel);
}

void StatCard::setDelta(const QString &text, const QString &emphasis, bool positive)
{
    deltaLabel->setText(text);
    deltaLabel->setVisible(!text.isEmpty());
    deltaEmphasis->setText(emphasis);
    deltaEmphasis->setVisible(!emphasis.isEmpty());
    deltaEmphasis->setObjectName(positive ? QStringLiteral("statUp")
                                          : QStringLiteral("statDown"));
    deltaEmphasis->style()->unpolish(deltaEmphasis);
    deltaEmphasis->style()->polish(deltaEmphasis);
}

void StatCard::setIcon(const QIcon &icon)
{
    iconText.clear();
    iconLabel->setPixmap(icon.pixmap(18, 18));
    iconLabel->show();
}

void StatCard::setIconText(const QString &glyph)
{
    iconText = glyph;
    iconLabel->setText(glyph);
    iconLabel->setVisible(!glyph.isEmpty());
}

void StatCard::setTone(Tone tone)
{
    currentTone = tone;
    setProperty("alert", tone == Tone::Alert ? QStringLiteral("true")
                                             : QStringLiteral("false"));
    style()->unpolish(this);
    style()->polish(this);
}

QString StatCard::caption() const { return captionLabel->text(); }
QString StatCard::value() const { return valueLabel->text(); }

void StatCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (rect().contains(event->pos())) emit clicked();
    QFrame::mouseReleaseEvent(event);
}

} // namespace Library::Presentation
