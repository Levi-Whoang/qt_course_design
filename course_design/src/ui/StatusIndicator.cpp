#include "ui/StatusIndicator.h"

#include <QPainter>
#include <QRadialGradient>

namespace SmartHome {

StatusIndicator::StatusIndicator(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(14, 14);
}

void StatusIndicator::setStatus(DeviceStatus status)
{
    switch (status) {
    case DeviceStatus::Online:
        setColor(QColor(QStringLiteral("#16a34a")));
        break;
    case DeviceStatus::Busy:
        setColor(QColor(QStringLiteral("#d97706")));
        break;
    case DeviceStatus::Alert:
        setColor(QColor(QStringLiteral("#dc2626")));
        break;
    default:
        setColor(QColor(QStringLiteral("#94a3b8")));
        break;
    }
}

void StatusIndicator::setColor(const QColor &color)
{
    if (m_color != color) {
        m_color = color;
        update();
    }
}

void StatusIndicator::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF outer(1.5, 1.5, width() - 3.0, height() - 3.0);
    QColor glow = m_color;
    glow.setAlpha(70);
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(outer);

    const QRectF core(3.5, 3.5, width() - 7.0, height() - 7.0);
    QRadialGradient grad(core.center() - QPointF(1.2, 1.2), core.width() * 0.7);
    grad.setColorAt(0.0, m_color.lighter(135));
    grad.setColorAt(1.0, m_color);
    p.setBrush(grad);
    p.drawEllipse(core);
}

} // namespace SmartHome
