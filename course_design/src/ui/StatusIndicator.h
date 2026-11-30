#pragma once

#include "common/DeviceTypes.h"

#include <QColor>
#include <QWidget>

namespace SmartHome {

class StatusIndicator : public QWidget {
    Q_OBJECT
public:
    explicit StatusIndicator(QWidget *parent = nullptr);

    void setStatus(DeviceStatus status);
    void setColor(const QColor &color);
    QSize sizeHint() const override { return {14, 14}; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor m_color = QColor(QStringLiteral("#94a3b8"));
};

} // namespace SmartHome
