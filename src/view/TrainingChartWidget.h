#pragma once
#include <QWidget>
#include <QColor>
#include <QVector>
#include <QList>
#include <QString>

/**
 * 轻量级训练曲线图表组件（纯 QPainter 绘制，无 Qt Charts 依赖）
 */
class TrainingChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TrainingChartWidget(QWidget* parent = nullptr);

    void addSeries(const QString& name, const QColor& color);
    void addPoint(int seriesIndex, double x, double y);
    void clearAll();
    void setTitle(const QString& title);

    QSize minimumSizeHint() const override { return QSize(300, 200); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct Series {
        QString name;
        QColor color;
        QVector<QPointF> points;
    };
    QList<Series> m_series;
    QString m_title;
    double m_xMax = 100.0;
    double m_yMax = 3.0;

    void recalcRanges();
};
