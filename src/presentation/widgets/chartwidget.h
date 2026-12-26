#ifndef LIBRARY_PRESENTATION_WIDGETS_CHARTWIDGET_H
#define LIBRARY_PRESENTATION_WIDGETS_CHARTWIDGET_H

#include <QColor>
#include <QVector>
#include <QWidget>

namespace Library::Presentation {

// 轻量自绘图表：不依赖 Qt Charts，配色全部取自 StyleTokens。
class LineChartWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit LineChartWidget(QWidget *parent = nullptr);
    void setValues(const QVector<double> &values);
    void setLabels(const QStringList &labels);
    void setColor(const QColor &color);
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<double> values;
    QStringList labels;
    QColor color;
};

class DonutChartWidget final : public QWidget
{
    Q_OBJECT
public:
    struct Segment {
        QString label;
        double value = 0;
        QColor color;
    };
    explicit DonutChartWidget(QWidget *parent = nullptr);
    void setSegments(const QVector<Segment> &segments);
    void setCenter(const QString &value, const QString &caption);
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<Segment> segments;
    QString centerValue;
    QString centerCaption;
};

class HBarChartWidget final : public QWidget
{
    Q_OBJECT
public:
    struct Row {
        QString label;
        double value = 0;
        QString valueText;
    };
    explicit HBarChartWidget(QWidget *parent = nullptr);
    void setRows(const QVector<Row> &rows);
    void setColor(const QColor &color);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<Row> rows;
    QColor color;
};

class VBarChartWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit VBarChartWidget(QWidget *parent = nullptr);
    void setValues(const QVector<double> &values);
    void setLabels(const QStringList &labels);
    void setHighlight(int index);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<double> values;
    QStringList labels;
    int highlight = -1;
};

} // namespace Library::Presentation

#endif
