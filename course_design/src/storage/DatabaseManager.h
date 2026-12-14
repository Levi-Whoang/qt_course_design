#pragma once

#include "common/DeviceTypes.h"

#include <QMap>
#include <QSqlDatabase>
#include <QString>

namespace SmartHome {

class DatabaseManager {
public:
    explicit DatabaseManager(const QString &connectionName = QStringLiteral("smarthome_main"));
    ~DatabaseManager();

    bool open(const QString &dbPath, QString *errorOut = nullptr);
    void close();
    bool isOpen() const;
    QString databasePath() const { return m_dbPath; }

    // Devices
    bool upsertDevice(const DeviceInfo &device);
    QList<DeviceInfo> loadAllDevices();

    // Telemetry
    bool insertTelemetry(const TelemetryRecord &record);
    bool insertTelemetryBatch(const QList<TelemetryRecord> &records);
    QList<TelemetryRecord> queryTelemetry(const QString &roomFilter,
                                          const QString &deviceIdFilter,
                                          qint64 startMs,
                                          qint64 endMs,
                                          int limit = 500);
    QMap<QString, double> queryRoomAveragePower(qint64 startMs, qint64 endMs);

    // Alerts
    qint64 insertAlert(const AlertRecord &alert);
    bool updateAlertStatus(qint64 alertId, AlertStatus status, const QString &remark);
    int closeAllOpenAlerts(const QString &remark);
    QList<AlertRecord> loadAlerts(int limit = 200);

    // Command logs
    qint64 insertCommandLog(const CommandLogRecord &log);
    bool updateCommandLogAck(qint64 seq, const QString &status, const QString &errorMsg, qint64 ackAtMs);
    QList<CommandLogRecord> loadRecentCommandLogs(int limit = 200);

    // Scenes
    bool upsertScene(const SceneConfig &scene);
    bool deleteScene(const QString &sceneId);
    QList<SceneConfig> loadAllScenes();
    void ensureDefaultScenes();

    // Automation rules
    bool upsertRule(const AutomationRule &rule);
    bool deleteRule(const QString &ruleId);
    QList<AutomationRule> loadAllRules();
    void ensureDefaultRules();

    // Export utilities
    bool exportTelemetryCsv(const QString &filePath,
                            const QString &roomFilter,
                            qint64 startMs,
                            qint64 endMs,
                            QString *errorOut = nullptr);
    bool exportTelemetryJson(const QString &filePath,
                             const QString &roomFilter,
                             qint64 startMs,
                             qint64 endMs,
                             QString *errorOut = nullptr);

private:
    bool initSchema(QString *errorOut);

    QString m_connectionName;
    QString m_dbPath;
};

} // namespace SmartHome
