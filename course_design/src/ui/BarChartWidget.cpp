#include "ui/BarChartWidget.h"

#include <QLinearGradient>
#include <QPainter>

namespace SmartHome {

BarChartWidget::BarChartWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
}

void BarChartWidget::setTitle(const QString &title)
{
    m_title = title;
    update();
}

void BarChartWidget::setUnit(const QString &unit)
{
    m_unit = unit;
    update();
}

void BarChartWidget::setWarningThreshold(double threshold)
{
    m_warningThreshold = threshold;
    update();
}

void BarChartWidget::setBars(const QList<QPair<QString, double>> &bars)
{
    m_bars = bars;
    update();
}

void BarChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.setPen(QPen(QColor(QStringLiteral("#e2e8f0")), 1));
    p.setBrush(Qt::white);
    p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 10, 10);

    QFont titleFont = font();
    titleFont.setBold(true);
    titleFont.setPointSize(10);
    p.setFont(titleFont);
    p.setPen(QColor(QStringLiteral("#0f172a")));
    p.drawText(QRect(16, 10, width() - 32, 24), Qt::AlignLeft | Qt::AlignVCenter, m_title);

    const QRectF plot(48, 46, qMax(60, width() - 72), qMax(50, height() - 82));
    if (m_bars.isEmpty()) {
        p.setPen(QColor(QStringLiteral("#94a3b8")));
        p.drawText(plot, Qt::AlignCenter, QStringLiteral("暂无房间能耗排行数据"));
        return;
    }

    double maxVal = 100.0;
    for (const auto &b : m_bars) {
        maxVal = qMax(maxVal, b.second * 1.18);
    }

    // Baseline
    p.setPen(QPen(QColor(QStringLiteral("#cbd5e1")), 1));
    p.drawLine(QPointF(plot.left(), plot.bottom()), QPointF(plot.right(), plot.bottom()));

    const int n = m_bars.size();
    const double slotW = plot.width() / n;
    const double barW = qBound(24.0, slotW * 0.45, 68.0);

    QFont labelFont = font();
    labelFont.setPointSize(8);
    p.setFont(labelFont);

    for (int i = 0; i < n; ++i) {
        const double val = m_bars[i].second;
        const double h = (val / maxVal) * plot.height();
        const double cx = plot.left() + slotW * (i + 0.5);
        const QRectF barRect(cx - barW / 2.0, plot.bottom() - h, barW, h);

        const bool over = val >= m_warningThreshold;
        QLinearGradient grad(barRect.topLeft(), barRect.bottomLeft());
        if (over) {
            grad.setColorAt(0.0, QColor(QStringLiteral("#ef4444")));
            grad.setColorAt(1.0, QColor(QStringLiteral("#dc2626")));
        } else {
            grad.setColorAt(0.0, QColor(QStringLiteral("#3b82f6")));
            grad.setColorAt(1.0, QColor(QStringLiteral("#2563eb")));
        }
        p.setPen(Qt::NoPen);
        p.setBrush(grad);
        p.drawRoundedRect(barRect, 5, 5);

        p.setPen(over ? QColor(QStringLiteral("#dc2626")) : QColor(QStringLiteral("#0f172a")));
        p.drawText(QRectF(cx - slotW / 2.0, barRect.top() - 20, slotW, 18), Qt::AlignCenter,
                   QStringLiteral("%1 %2").arg(val, 0, 'f', 1).arg(m_unit));

        p.setPen(QColor(QStringLiteral("#475569")));
        p.drawText(QRectF(cx - slotW / 2.0, plot.bottom() + 6, slotW, 20), Qt::AlignCenter, m_bars[i].first);
    }
}

} // namespace SmartHome
