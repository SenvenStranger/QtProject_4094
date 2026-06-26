#include "TrainingChartWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <cmath>
#include <algorithm>

TrainingChartWidget::TrainingChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(200);
}

void TrainingChartWidget::addSeries(const QString& name, const QColor& color)
{
    Series s;
    s.name = name;
    s.color = color;
    m_series.append(s);
    update();
}

void TrainingChartWidget::addPoint(int seriesIndex, double x, double y)
{
    if (seriesIndex < 0 || seriesIndex >= m_series.size())
        return;
    m_series[seriesIndex].points.append(QPointF(x, y));
    recalcRanges();
    update();
}

void TrainingChartWidget::clearAll()
{
    for (auto& s : m_series)
        s.points.clear();
    m_xMax = 100.0;
    m_yMax = 3.0;
    update();
}

void TrainingChartWidget::setTitle(const QString& title)
{
    m_title = title;
    update();
}

void TrainingChartWidget::recalcRanges()
{
    double maxX = 0, maxY = 0;
    bool hasData = false;
    for (const auto& s : m_series) {
        for (const auto& p : s.points) {
            if (p.x() > maxX) maxX = p.x();
            if (p.y() > maxY) maxY = p.y();
            hasData = true;
        }
    }
    if (hasData) {
        m_xMax = std::max(maxX + 1.0, 10.0);
        m_yMax = std::max(maxY * 1.15, 1.0);
    }
}

void TrainingChartWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int w = width();
    const int h = height();

    // 背景
    p.fillRect(rect(), QColor(248, 249, 250));

    // 边距
    const int marginL = 55;
    const int marginR = 15;
    const int marginT = 30;
    const int marginB = 35;

    const int chartW = w - marginL - marginR;
    const int chartH = h - marginT - marginB;
    if (chartW < 50 || chartH < 50)
        return;

    // 标题
    if (!m_title.isEmpty()) {
        QFont titleFont = font();
        titleFont.setBold(true);
        titleFont.setPointSize(titleFont.pointSize() + 1);
        p.setFont(titleFont);
        p.setPen(QColor(60, 60, 60));
        p.drawText(QRect(0, 2, w, marginT - 5), Qt::AlignCenter, m_title);
    }

    // 绘图区域
    QRectF chartRect(marginL, marginT, chartW, chartH);

    // 网格线和 Y 轴标签
    p.setFont(QFont("Consolas", 8));
    const int yTicks = 5;
    for (int i = 0; i <= yTicks; ++i) {
        double yVal = m_yMax * i / yTicks;
        int yPos = static_cast<int>(marginT + chartH - chartH * i / yTicks);

        // 网格线
        p.setPen(QPen(QColor(220, 220, 225), 1, Qt::DotLine));
        p.drawLine(marginL, yPos, marginL + chartW, yPos);

        // 标签
        p.setPen(QColor(120, 120, 120));
        p.drawText(QRect(0, yPos - 8, marginL - 5, 16),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(yVal, 'f', 2));
    }

    // X 轴标签
    const int xTicks = 5;
    for (int i = 0; i <= xTicks; ++i) {
        double xVal = m_xMax * i / xTicks;
        int xPos = static_cast<int>(marginL + chartW * i / xTicks);

        // 刻度线
        p.setPen(QPen(QColor(200, 200, 205), 1, Qt::DotLine));
        p.drawLine(xPos, marginT, xPos, marginT + chartH);

        // 标签
        p.setPen(QColor(120, 120, 120));
        p.drawText(QRect(xPos - 25, marginT + chartH + 3, 50, 16),
                   Qt::AlignCenter,
                   QString::number(static_cast<int>(xVal)));
    }

    // 坐标轴
    p.setPen(QPen(QColor(100, 100, 100), 1.5));
    p.drawLine(marginL, marginT, marginL, marginT + chartH);           // Y
    p.drawLine(marginL, marginT + chartH, marginL + chartW, marginT + chartH); // X

    // 轴标题
    p.setPen(QColor(80, 80, 80));
    p.setFont(QFont("Microsoft YaHei", 9));
    p.drawText(QRect(marginL, h - 18, chartW, 16), Qt::AlignCenter, "Epoch");
    p.save();
    p.translate(12, marginT + chartH / 2);
    p.rotate(-90);
    p.drawText(QRect(-chartH / 2, -8, chartH, 16), Qt::AlignCenter, "Loss / mAP");
    p.restore();

    // 绘制曲线
    auto xToPx = [&](double x) {
        return marginL + (x / m_xMax) * chartW;
    };
    auto yToPx = [&](double y) {
        return marginT + chartH - (y / m_yMax) * chartH;
    };

    for (const auto& s : m_series) {
        if (s.points.size() < 1)
            continue;

        // 画线
        p.setPen(QPen(s.color, 2));
        if (s.points.size() == 1) {
            p.drawPoint(xToPx(s.points[0].x()), yToPx(s.points[0].y()));
        } else {
            QPainterPath path;
            path.moveTo(xToPx(s.points[0].x()), yToPx(s.points[0].y()));
            for (int i = 1; i < s.points.size(); ++i) {
                path.lineTo(xToPx(s.points[i].x()), yToPx(s.points[i].y()));
            }
            p.drawPath(path);
        }

        // 画点
        p.setBrush(s.color);
        p.setPen(Qt::NoPen);
        for (const auto& pt : s.points) {
            p.drawEllipse(QPointF(xToPx(pt.x()), yToPx(pt.y())), 2.5, 2.5);
        }
    }

    // 图例（右上角）
    int legendX = marginL + chartW - 120;
    int legendY = marginT + 5;
    p.setFont(QFont("Microsoft YaHei", 9));
    for (int i = 0; i < m_series.size(); ++i) {
        const auto& s = m_series[i];
        int ly = legendY + i * 16;
        p.setBrush(s.color);
        p.setPen(Qt::NoPen);
        p.drawRect(legendX, ly + 2, 12, 8);
        p.setPen(QColor(60, 60, 60));
        p.drawText(legendX + 16, ly, 100, 14, Qt::AlignLeft | Qt::AlignVCenter, s.name);
    }
}
