#include "ui/TrendChartWidget.h"

#include <QDateTime>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace SmartHome {

TrendChartWidget::TrendChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(260);
    setMouseTracking(true);
}

void TrendChartWidget::setTitle(const QString &title)
{
    m_title = title;
    update();
}

void TrendChartWidget::setUnit(const QString &unit)
{
    m_unit = unit;
    update();
}

void TrendChartWidget::setSeries(const QList<ChartSeries> &series)
{
    m_series = series;
    update();
}

void TrendChartWidget::clear()
{
    m_series.clear();
    update();
}

void TrendChartWidget::mouseMoveEvent(QMouseEvent *event)
{
    m_hoverPos = event->pos();
    update();
}

void TrendChartWidget::leaveEvent(QEvent *)
{
    m_hoverPos = {-1, -1};
    update();
}

void TrendChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Card background
    p.setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 1));
    p.setBrush(Qt::white);
    p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 10, 10);

    // Title
    QFont titleFont = font();
    titleFont.setBold(true);
    titleFont.setPointSize(10);
    p.setFont(titleFont);
    p.setPen(QColor(QStringLiteral("#0f172a")));
    p.drawText(QRect(16, 10, width() - 32, 24), Qt::AlignLeft | Qt::AlignVCenter, m_title);

    // Legend (top-right)
    QFont smallFont = font();
    smallFont.setPointSize(8);
    p.setFont(smallFont);
    int legendX = width() - 18;
    for (int i = m_series.size() - 1; i >= 0; --i) {
        const auto &s = m_series.at(i);
        const int tw = p.fontMetrics().horizontalAdvance(s.name);
        legendX -= tw;
        p.setPen(QColor(QStringLiteral("#334155")));
        p.drawText(legendX, 26, s.name);
        legendX -= 16;
        p.setPen(Qt::NoPen);
        p.setBrush(s.color);
        p.drawRoundedRect(legendX, 17, 10, 10, 3, 3);
        legendX -= 14;
    }

    const QRectF plot(58, 44, qMax(60, width() - 80), qMax(60, height() - 80));

    // Determine data bounds
    bool hasData = false;
    qint64 minT = LLONG_MAX;
    qint64 maxT = LLONG_MIN;
    double minV = 1e12;
    double maxV = -1e12;

    for (const auto &s : m_series) {
        for (const auto &pt : s.points) {
            hasData = true;
            minT = qMin(minT, pt.first);
            maxT = qMax(maxT, pt.first);
            minV = qMin(minV, pt.second);
            maxV = qMax(maxV, pt.second);
        }
    }

    if (!hasData) {
        p.setPen(QColor(QStringLiteral("#94a3b8")));
        p.drawText(plot, Qt::AlignCenter, QStringLiteral("暂无历史数据，请连接设备模拟器采集遥测记录"));
        return;
    }

    if (maxT <= minT) maxT = minT + 1000;
    if (qFuzzyCompare(minV, maxV)) {
        minV -= 2.0;
        maxV += 2.0;
    } else {
        const double pad = (maxV - minV) * 0.12;
        minV -= pad;
        maxV += pad;
    }

    // Horizontal grid & Y labels
    constexpr int ySteps = 5;
    for (int i = 0; i <= ySteps; ++i) {
        const double frac = static_cast<double>(i) / ySteps;
        const double y = plot.bottom() - frac * plot.height();
        const double val = minV + frac * (maxV - minV);

        p.setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 1, Qt::DashLine));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));

        p.setPen(QColor(QStringLiteral("#64748b")));
        p.drawText(QRectF(4, y - 9, 48, 18), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(val, 'f', 1));
    }

    // X axis time ticks
    constexpr int xSteps = 4;
    for (int i = 0; i <= xSteps; ++i) {
        const double frac = static_cast<double>(i) / xSteps;
        const double x = plot.left() + frac * plot.width();
        const qint64 t = minT + static_cast<qint64>(frac * (maxT - minT));
        p.setPen(QColor(QStringLiteral("#64748b")));
        p.drawText(QRectF(x - 32, plot.bottom() + 6, 64, 18), Qt::AlignCenter,
                   QDateTime::fromMSecsSinceEpoch(t).toString(QStringLiteral("HH:mm:ss")));
    }

    // Draw series lines
    auto mapPoint = [&](qint64 t, double v) -> QPointF {
        const double x = plot.left() + (double(t - minT) / double(maxT - minT)) * plot.width();
        const double y = plot.bottom() - ((v - minV) / (maxV - minV)) * plot.height();
        return {x, y};
    };

    for (const auto &s : m_series) {
        if (s.points.isEmpty()) continue;
        QPainterPath linePath;
        for (int i = 0; i < s.points.size(); ++i) {
            const QPointF pt = mapPoint(s.points[i].first, s.points[i].second);
            if (i == 0) linePath.moveTo(pt);
            else linePath.lineTo(pt);
        }

        if (m_series.size() == 1 && s.points.size() > 1) {
            QPainterPath fillPath = linePath;
            const QPointF lastPt = mapPoint(s.points.last().first, s.points.last().second);
            const QPointF firstPt = mapPoint(s.points.first().first, s.points.first().second);
            fillPath.lineTo(lastPt.x(), plot.bottom());
            fillPath.lineTo(firstPt.x(), plot.bottom());
            fillPath.closeSubpath();
            QColor fillCol = s.color;
            fillCol.setAlpha(32);
            p.setPen(Qt::NoPen);
            p.setBrush(fillCol);
            p.drawPath(fillPath);
        }

        p.setPen(QPen(s.color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(linePath);

        // Draw point markers when sparse
        if (s.points.size() <= 40) {
            p.setBrush(Qt::white);
            p.setPen(QPen(s.color, 1.8));
            for (const auto &raw : s.points) {
                p.drawEllipse(mapPoint(raw.first, raw.second), 3.0, 3.0);
            }
        }
    }

    // Interactive hover tooltip
    if (plot.contains(m_hoverPos)) {
        const double hoverFrac = (m_hoverPos.x() - plot.left()) / plot.width();
        const qint64 targetT = minT + static_cast<qint64>(hoverFrac * (maxT - minT));

        p.setPen(QPen(QColor(QStringLiteral("#94a3b8")), 1, Qt::DashLine));
        p.drawLine(QPointF(m_hoverPos.x(), plot.top()), QPointF(m_hoverPos.x(), plot.bottom()));

        QStringList lines;
        lines.append(QDateTime::fromMSecsSinceEpoch(targetT).toString(QStringLiteral("HH:mm:ss")));
        for (const auto &s : m_series) {
            if (s.points.isEmpty()) continue;
            int bestIdx = 0;
            qint64 bestDiff = LLONG_MAX;
            for (int i = 0; i < s.points.size(); ++i) {
                const qint64 diff = qAbs(s.points[i].first - targetT);
                if (diff < bestDiff) {
                    bestDiff = diff;
                    bestIdx = i;
                }
            }
            lines.append(QStringLiteral("%1: %2 %3")
                             .arg(s.name)
                             .arg(s.points[bestIdx].second, 0, 'f', 1)
                             .arg(m_unit));
        }

        const QString tipText = lines.join('\n');
        QRect tipRect = p.fontMetrics().boundingRect(QRect(0, 0, 220, 120), Qt::AlignLeft, tipText);
        tipRect.adjust(-8, -6, 8, 6);
        int tx = m_hoverPos.x() + 12;
        if (tx + tipRect.width() > plot.right()) tx = m_hoverPos.x() - tipRect.width() - 12;
        int ty = qBound(int(plot.top()), m_hoverPos.y() - tipRect.height() / 2, int(plot.bottom()) - tipRect.height());
        tipRect.moveTopLeft({tx, ty});

        p.setPen(QPen(QColor(QStringLiteral("#334155")), 1));
        p.setBrush(QColor(15, 23, 42, 230));
        p.drawRoundedRect(tipRect, 6, 6);
        p.setPen(Qt::white);
        p.drawText(tipRect.adjusted(8, 4, -8, -4), Qt::AlignLeft | Qt::AlignVCenter, tipText);
    }
}

} // namespace SmartHome
