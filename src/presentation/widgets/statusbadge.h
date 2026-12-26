#ifndef LIBRARY_PRESENTATION_WIDGETS_STATUSBADGE_H
#define LIBRARY_PRESENTATION_WIDGETS_STATUSBADGE_H

#include <QLabel>

namespace Library::Presentation {

// StatusBadge：22px 胶囊，5px 圆点 + 文字，浅底同色文字，5 种语义色。
// 领域状态 -> Tone 的映射由调用方负责。
class StatusBadge final : public QLabel
{
    Q_OBJECT
public:
    enum class Tone { Ok, Info, Warn, Err, Gray };
    Q_ENUM(Tone)

    explicit StatusBadge(QWidget *parent = nullptr);
    StatusBadge(Tone tone, const QString &text, QWidget *parent = nullptr);

    void setStatus(Tone tone, const QString &text);
    Tone tone() const { return currentTone; }
    QString statusText() const { return currentText; }

    static QString toneName(Tone tone);
    static Tone toneOf(const QString &name);

private:
    Tone currentTone = Tone::Info;
    QString currentText;
};

} // namespace Library::Presentation

#endif
