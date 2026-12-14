#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

namespace SmartHome {

enum class DeviceType {
    Unknown = 0,
    Light,
    Curtain,
    AirConditioner,
    Fan,
    EnvSensor,
    DoorSensor,
    PirSensor,
    PowerMeter,
    PlantMonitor,
    WaterTank,
    PetFeeder,
    Dishwasher,
    RiceCooker,
    Fridge
};

enum class DeviceStatus {
    Offline = 0,
    Online,
    Busy,
    Alert
};

enum class AlertLevel {
    Info = 0,
    Warning,
    Critical
};

enum class AlertStatus {
    Active = 0,
    Acknowledged,
    Closed
};

QString deviceTypeToKey(DeviceType type);
DeviceType deviceTypeFromKey(const QString &key);
QString deviceTypeDisplayName(DeviceType type);

QString deviceStatusToKey(DeviceStatus status);
DeviceStatus deviceStatusFromKey(const QString &key);
QString deviceStatusDisplayName(DeviceStatus status);

QString alertLevelToKey(AlertLevel level);
AlertLevel alertLevelFromKey(const QString &key);
QString alertLevelDisplayName(AlertLevel level);

QString alertStatusToKey(AlertStatus status);
AlertStatus alertStatusFromKey(const QString &key);
QString alertStatusDisplayName(AlertStatus status);

struct DeviceInfo {
    QString deviceId;
    QString name;
    QString room;
    DeviceType type = DeviceType::Unknown;
    DeviceStatus status = DeviceStatus::Offline;
    QStringList capabilities;
    QJsonObject state;          // Latest device properties & telemetry snapshot
    qint64 lastSeenMs = 0;      // Epoch ms
    int rssi = -55;
    int healthScore = 100;      // 0-100
    double runtimeHours = 0.0;  // Accumulated runtime for lighting/appliances
    double energyKwh = 0.0;     // Accumulated energy consumption

    bool isControllableAppliance() const;
    bool isApplianceOn() const;
    QString powerStateText() const;
    QString summaryText() const;
};

struct TelemetryRecord {
    qint64 id = 0;
    QString deviceId;
    QString room;
    qint64 timestampMs = 0;
    double temperature = -999.0;
    double humidity = -999.0;
    double illuminance = -999.0;
    double powerW = -999.0;
    double voltageV = -999.0;
    double currentA = -999.0;
    double soilMoisture = -999.0;
    double waterLevel = -999.0;
    double petFoodLevel = -999.0;
    QJsonObject rawPayload;
};

struct AlertRecord {
    qint64 id = 0;
    QString deviceId;
    QString deviceName;
    QString room;
    AlertLevel level = AlertLevel::Warning;
    AlertStatus status = AlertStatus::Active;
    QString category;    // security / threshold / offline / overload / device
    QString title;
    QString message;
    QString remark;
    qint64 createdAtMs = 0;
    qint64 updatedAtMs = 0;
};

struct CommandLogRecord {
    qint64 id = 0;
    qint64 seq = 0;
    QString deviceId;
    QString command;
    QJsonObject params;
    QString status;      // pending / ok / busy / error / timeout
    QString errorMsg;
    qint64 sentAtMs = 0;
    qint64 ackAtMs = 0;
};

struct SceneAction {
    QString deviceId;
    QString command;
    QJsonObject params;

    QJsonObject toJson() const;
    static SceneAction fromJson(const QJsonObject &obj);
};

struct SceneConfig {
    QString sceneId;
    QString name;
    QString description;
    bool builtIn = false;
    QList<SceneAction> actions;

    QJsonArray actionsToJson() const;
    static QList<SceneAction> actionsFromJson(const QJsonArray &arr);
};

struct AutomationRule {
    QString ruleId;
    QString name;
    bool enabled = true;
    QString triggerType;     // threshold / schedule / security
    QString room;
    QString sourceDeviceId;  // optional; empty means any device in room
    QString metric;          // temperature / humidity / illuminance / power_w / soil_moisture / water_level / time
    QString op;              // > / < / >= / <= / ==
    double threshold = 0.0;
    QString scheduleTime;    // HH:mm for schedule rules
    int cooldownSec = 30;
    QString targetDeviceId;
    QString targetCommand;
    QJsonObject targetParams;
    qint64 lastTriggeredMs = 0;
};

struct CommLogEntry {
    qint64 timestampMs = 0;
    QString direction;       // RX / TX / SYS
    QString deviceId;
    QString msgType;
    qint64 seq = 0;
    bool valid = true;
    QString note;
    QString rawJson;
};

} // namespace SmartHome

Q_DECLARE_METATYPE(SmartHome::DeviceInfo)
Q_DECLARE_METATYPE(SmartHome::TelemetryRecord)
Q_DECLARE_METATYPE(SmartHome::AlertRecord)
Q_DECLARE_METATYPE(SmartHome::CommandLogRecord)
Q_DECLARE_METATYPE(SmartHome::SceneConfig)
Q_DECLARE_METATYPE(SmartHome::AutomationRule)
Q_DECLARE_METATYPE(SmartHome::CommLogEntry)
