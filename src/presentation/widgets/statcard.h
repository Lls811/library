#ifndef LIBRARY_PRESENTATION_WIDGETS_STATCARD_H
#define LIBRARY_PRESENTATION_WIDGETS_STATCARD_H

#include <QFrame>
#include <QIcon>

class QLabel;

namespace Library::Presentation {

// StatCard：32px 图标块 + 12px 说明 + 28px 数值 + 11px 同比变化。
// 只做展示与交互，不持有 ServiceRegistry、不访问数据库。
class StatCard final : public QFrame
{
    Q_OBJECT
public:
    enum class Tone { Normal, Alert };
    Q_ENUM(Tone)

    explicit StatCard(QWidget *parent = nullptr);

    void setCaption(const QString &caption);
    void setValue(const QString &value);
    void setValue(qint64 value);
    void setValueObjectName(const QString &name);
    void setDelta(const QString &text, const QString &emphasis = {},
                  bool positive = true);
    void setIcon(const QIcon &icon);
    void setIconText(const QString &glyph);
    void setTone(Tone tone);

    QString caption() const;
    QString value() const;
    Tone tone() const { return currentTone; }

signals:
    void clicked();

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QLabel *iconLabel = nullptr;
    QLabel *captionLabel = nullptr;
    QLabel *valueLabel = nullptr;
    QLabel *deltaLabel = nullptr;
    QLabel *deltaEmphasis = nullptr;
    QString iconText;
    Tone currentTone = Tone::Normal;
};

} // namespace Library::Presentation

#endif
