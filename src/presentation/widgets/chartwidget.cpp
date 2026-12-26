#include "presentation/widgets/chartwidget.h"

#include "presentation/style/styletokens.h"

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <algorithm>

namespace Library::Presentation {

// ------------------------------------------------------------------ LineChart
LineChartWidget::LineChartWidget(QWidget *parent)
    : QWidget(parent), color(Tokens::Series1)
{
    setObjectName(QStringLiteral("chartLine"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumHeight(170);
}

QSize LineChartWidget::minimumSizeHint() const { return QSize(240, 170); }

void LineChartWidget::setValues(const QVector<double> &v) { values = v; update(); }
void LineChartWidget::setLabels(const QStringList &l) { labels = l; update(); }
void LineChartWidget::setColor(const QColor &c) { color = c; update(); }

void LineChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int padL = 38, padR = 12, padT = 12, padB = 26;
    const int iw = qMax(1, width() - padL - padR);
    const int ih = qMax(1, height() - padT - padB);
    if (values.isEmpty()) return;

    double mn = *std::min_element(values.begin(), values.end()) * 0.82;
    double mx = *std::max_element(values.begin(), values.end()) * 1.08;
    if (qFuzzyCompare(mn, mx)) { mn -= 1; mx += 1; }
    const auto X = [&](int i) {
        return padL + (values.size() == 1 ? iw / 2.0 : i * iw / double(values.size() - 1));
    };
    const auto Y = [&](double v) { return padT + ih - (v - mn) / (mx - mn) * ih; };

    QFont tickFont = font();
    tickFont.setPointSizeF(8.5);
    p.setFont(tickFont);
    for (int i = 0; i < 4; ++i) {
        const double y = padT + ih * i / 3.0;
        p.setPen(QPen(Tokens::Grid, 1));
        p.drawLine(QPointF(padL, y), QPointF(width() - padR, y));
        p.setPen(Tokens::Muted);
        p.drawText(QRectF(0, y - 9, padL - 8, 18), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(qRound(mx - (mx - mn) * i / 3.0)));
    }
    for (int i = 0; i < labels.size() && i < values.size(); ++i) {
        if (labels.at(i).isEmpty()) continue;
        p.setPen(Tokens::Muted);
        p.drawText(QRectF(X(i) - 28, height() - padB + 2, 56, 18),
                   Qt::AlignHCenter | Qt::AlignVCenter, labels.at(i));
    }

    QPainterPath area;
    area.moveTo(X(0), padT + ih);
    for (int i = 0; i < values.size(); ++i) area.lineTo(X(i), Y(values.at(i)));
    area.lineTo(X(values.size() - 1), padT + ih);
    area.closeSubpath();
    QColor fill = color;
    fill.setAlphaF(0.16);
    p.fillPath(area, fill);

    QPainterPath line;
    line.moveTo(X(0), Y(values.at(0)));
    for (int i = 1; i < values.size(); ++i) line.lineTo(X(i), Y(values.at(i)));
    p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(line);
    for (int i = 0; i < values.size(); ++i) {
        p.setBrush(Tokens::Card);
        p.setPen(QPen(color, 2));
        p.drawEllipse(QPointF(X(i), Y(values.at(i))), 3, 3);
    }
}

// ------------------------------------------------------------------ DonutChart
DonutChartWidget::DonutChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("chartDonut"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumHeight(170);
}

QSize DonutChartWidget::minimumSizeHint() const { return QSize(300, 170); }
void DonutChartWidget::setSegments(const QVector<Segment> &s) { segments = s; update(); }
void DonutChartWidget::setCenter(const QString &v, const QString &c)
{
    centerValue = v;
    centerCaption = c;
    update();
}

void DonutChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    double total = 0;
    for (const auto &s : segments) total += s.value;
    if (total <= 0) return;

    const int legendWidth = qMin(170, width() / 2);
    const int donutSize = qMin(height() - 8, width() - legendWidth - 18);
    const QRectF donut(4, (height() - donutSize) / 2.0, donutSize, donutSize);
    const double ring = donutSize * 0.185;

    double start = -90.0;
    for (const auto &s : segments) {
        const double span = s.value / total * 360.0;
        p.setBrush(s.color);
        p.setPen(Qt::NoPen);
        // 用扇形绘制环：外扇形减去内圆由背景覆盖实现。
        p.drawPie(donut, int(start * 16), int(span * 16));
        start += span;
    }
    p.setBrush(Tokens::Card);
    p.setPen(Qt::NoPen);
    p.drawEllipse(donut.adjusted(ring, ring, -ring, -ring));

    QFont valueFont = font();
    valueFont.setPointSizeF(14);
    valueFont.setBold(true);
    p.setFont(valueFont);
    p.setPen(Tokens::Heading);
    p.drawText(donut.adjusted(ring, 0, -ring, -6), Qt::AlignCenter, centerValue);
    QFont captionFont = font();
    captionFont.setPointSizeF(8.5);
    p.setFont(captionFont);
    p.setPen(Tokens::Muted);
    p.drawText(donut.adjusted(ring, 18, -ring, 0), Qt::AlignHCenter | Qt::AlignBottom,
               centerCaption);

    const int lx = int(donut.right()) + 18;
    int ly = qMax(8, (height() - segments.size() * 22) / 2);
    QFont legendFont = font();
    legendFont.setPointSizeF(9);
    p.setFont(legendFont);
    for (const auto &s : segments) {
        p.setBrush(s.color);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(lx, ly + 4, 8, 8), 2, 2);
        p.setPen(Tokens::Text2);
        p.drawText(QRectF(lx + 14, ly - 1, width() - lx - 62, 18),
                   Qt::AlignLeft | Qt::AlignVCenter, s.label);
        p.setPen(Tokens::Text);
        p.drawText(QRectF(width() - 48, ly - 1, 44, 18), Qt::AlignRight | Qt::AlignVCenter,
                   QStringLiteral("%1%").arg(qRound(s.value / total * 100)));
        ly += 22;
    }
}

// ------------------------------------------------------------------ HBarChart
HBarChartWidget::HBarChartWidget(QWidget *parent)
    : QWidget(parent), color(Tokens::Series1)
{
    setObjectName(QStringLiteral("chartHBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumHeight(170);
}
void HBarChartWidget::setRows(const QVector<Row> &r) { rows = r; update(); }
void HBarChartWidget::setColor(const QColor &c) { color = c; update(); }

void HBarChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (rows.isEmpty()) return;
    double maxValue = 0;
    for (const auto &r : rows) maxValue = qMax(maxValue, r.value);
    if (maxValue <= 0) maxValue = 1;

    const int nameWidth = 112;
    const int valueWidth = 38;
    const int rowHeight = 25;
    const int top = 6;
    QFont f = font();
    f.setPointSizeF(9);
    p.setFont(f);
    for (int i = 0; i < rows.size(); ++i) {
        const int y = top + i * rowHeight;
        const auto &r = rows.at(i);
        p.setPen(Tokens::Text2);
        QFontMetrics fm(f);
        p.drawText(QRect(0, y, nameWidth, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   fm.elidedText(r.label, Qt::ElideRight, nameWidth - 6));
        const QRect track(nameWidth + 10, y + 5, width() - nameWidth - valueWidth - 20, 9);
        p.setPen(Qt::NoPen);
        p.setBrush(Tokens::LineSoft);
        p.drawRoundedRect(track, 4, 4);
        p.setBrush(color);
        p.drawRoundedRect(QRect(track.x(), track.y(),
                                int(track.width() * r.value / maxValue), track.height()),
                          4, 4);
        p.setPen(Tokens::Heading);
        p.drawText(QRect(width() - valueWidth, y, valueWidth, 20),
                   Qt::AlignRight | Qt::AlignVCenter,
                   r.valueText.isEmpty() ? QString::number(qRound(r.value)) : r.valueText);
    }
}

// ------------------------------------------------------------------ VBarChart
VBarChartWidget::VBarChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("chartVBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumHeight(160);
}
void VBarChartWidget::setValues(const QVector<double> &v) { values = v; update(); }
void VBarChartWidget::setLabels(const QStringList &l) { labels = l; update(); }
void VBarChartWidget::setHighlight(int i) { highlight = i; update(); }

void VBarChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (values.isEmpty()) return;
    double maxValue = 0;
    for (double v : values) maxValue = qMax(maxValue, v);
    if (maxValue <= 0) maxValue = 1;

    const int labelHeight = 20;
    const int chartHeight = height() - labelHeight - 6;
    const double slot = double(width()) / values.size();
    const int barWidth = qMin(26, int(slot) - 8);
    QFont f = font();
    f.setPointSizeF(9);
    p.setFont(f);
    for (int i = 0; i < values.size(); ++i) {
        const double h = chartHeight * values.at(i) / maxValue;
        const QRectF bar(i * slot + (slot - barWidth) / 2.0, chartHeight - h,
                         barWidth, h);
        p.setPen(Qt::NoPen);
        p.setBrush(i == highlight ? Tokens::Series1 : Tokens::BarBase);
        p.drawRoundedRect(bar, 5, 5);
        if (i < labels.size()) {
            p.setPen(Tokens::Muted);
            p.drawText(QRectF(i * slot, chartHeight + 4, slot, labelHeight),
                       Qt::AlignHCenter | Qt::AlignVCenter, labels.at(i));
        }
    }
    p.setPen(QPen(Tokens::Line, 1));
    p.drawLine(QPointF(0, chartHeight), QPointF(width(), chartHeight));
}

} // namespace Library::Presentation
