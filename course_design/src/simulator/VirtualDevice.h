#pragma once

#include "common/DeviceTypes.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace SmartHome {

struct VirtualDevice {
    QString deviceId;
    QString name;
    QString room;
    DeviceType type = DeviceType::Unknown;
    QStringList capabilities;
    QJsonObject state;

    bool enabled = true;
    bool autoDrift = true;
    int rssi = -52;
    qint64 uptimeSec = 0;

    // Curtain / actuator motion state machine
    bool busy = false;
    qint64 busyUntilMs = 0;
    int targetPosition = 0;

    // Telemetry tick update (physical simulation drift)
    void stepTelemetry(double deltaSec);

    // Execute incoming command; returns status ("ok" / "busy" / "error")
    QString executeCommand(const QString &command,
                           const QJsonObject &params,
                           qint64 nowMs,
                           QString &errorMsgOut);

    // Check if an ongoing timed action (like curtain motion or irrigation) finished
    bool checkTimedCompletion(qint64 nowMs);

    // Compute realistic instant electrical wattage (W) based on current state
    double computeCurrentPowerW() const;

    QJsonObject buildTelemetryPayload() const;
    static QList<VirtualDevice> createDefaultHomeDevices();
};

} // namespace SmartHome
