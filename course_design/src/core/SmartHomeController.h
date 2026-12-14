#pragma once

#include "comm/TcpCommServer.h"
#include "common/DeviceTypes.h"
#include "storage/DatabaseManager.h"

#include <QHash>
#include <QList>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QTimer>

namespace SmartHome {

class AsyncStorageWorker;

struct SceneExecutionReceipt {
    QString sceneId;
    QString sceneName;
    int totalCount = 0;
    int okCount = 0;
    int failCount = 0;
    QMap<qint64, QString> seqToDevice;
    QStringList details;
};

class SmartHomeController : public QObject {
    Q_OBJECT
public:
    explicit SmartHomeController(QObject *parent = nullptr);
    ~SmartHomeController() override;

    bool initialize(const QString &dbPath, quint16 tcpPort = kDefaultTcpPort, QString *errorOut = nullptr);
    void shutdown();

    void attachAsyncStorage(AsyncStorageWorker *worker);

    TcpCommServer *commServer() { return &m_commServer; }
    DatabaseManager *database() { return &m_db; }

    // Device queries
    QList<DeviceInfo> allDevices() const;
    DeviceInfo deviceById(const QString &deviceId) const;
    QStringList allRooms() const;

    // Device control
    qint64 sendDeviceCommand(const QString &deviceId,
                             const QString &command,
                             const QJsonObject &params,
                             int maxRetries = 1);

    // Scenes
    QList<SceneConfig> allScenes() const { return m_scenes; }
    bool saveScene(const SceneConfig &scene);
    bool deleteScene(const QString &sceneId);
    void executeScene(const QString &sceneId);

    // Automation rules
    QList<AutomationRule> allRules() const { return m_rules; }
    bool saveRule(const AutomationRule &rule);
    bool deleteRule(const QString &ruleId);
    void setRuleEnabled(const QString &ruleId, bool enabled);
    void setManualCurtainPrioritySec(int sec) { m_manualCurtainPrioritySec = sec; }

    // Security & Alerts
    bool isSecurityArmed() const { return m_securityArmed; }
    void setSecurityArmed(bool armed);
    bool isSecurityLinkLight() const { return m_securityLinkLight; }
    void setSecurityLinkLight(bool enabled) { m_securityLinkLight = enabled; }
    QList<AlertRecord> allAlerts() const { return m_alerts; }
    int activeAlertCount() const;
    bool updateAlert(qint64 alertId, AlertStatus status, const QString &remark);
    int resolveAllAlerts(const QString &remark = QStringLiteral("一键批量处理并关闭"));

    // Energy / Overload threshold
    double overloadThresholdW() const { return m_overloadThresholdW; }
    void setOverloadThresholdW(double watts) { m_overloadThresholdW = watts; }

    // Dashboard metrics helpers
    double totalCurrentPowerW() const;
    double averageTemperature() const;
    double averageHumidity() const;
    int onlineDeviceCount() const;

signals:
    void devicesChanged();
    void deviceUpdated(const SmartHome::DeviceInfo &device);
    void telemetryReceived(const SmartHome::TelemetryRecord &record);
    void alertsChanged();
    void alertRaised(const SmartHome::AlertRecord &alert);
    void scenesChanged();
    void sceneExecutionUpdated(const QString &sceneName, const QString &summaryText, bool finished);
    void rulesChanged();
    void ruleTriggered(const QString &ruleName, const QString &detail);
    void securityStateChanged(bool armed);
    void commandFeedback(qint64 seq, const QString &deviceId, const QString &status, const QString &message);
    void commLogAdded(const SmartHome::CommLogEntry &entry);
    void commStatsChanged(const SmartHome::CommStats &stats);

private slots:
    void onMessageReceived(const SmartHome::ProtocolMessage &msg);
    void onDeviceOfflineDetected(const QString &deviceId, const QString &reason);
    void onCommandResult(qint64 seq,
                         const QString &deviceId,
                         const QString &status,
                         const QString &errorMsg,
                         const QJsonObject &currentState);
    void onScheduleTick();

private:
    void handleRegister(const ProtocolMessage &msg);
    void handleHeartbeat(const ProtocolMessage &msg);
    void handleTelemetry(const ProtocolMessage &msg);
    void handleEvent(const ProtocolMessage &msg);
    void evaluateThresholdRules(const DeviceInfo &device, const TelemetryRecord &rec);
    void raiseAlert(const QString &deviceId,
                    const QString &deviceName,
                    const QString &room,
                    AlertLevel level,
                    const QString &category,
                    const QString &title,
                    const QString &message);
    void persistTelemetry(const TelemetryRecord &record);

    DatabaseManager m_db;
    TcpCommServer m_commServer;
    AsyncStorageWorker *m_asyncStorage = nullptr;

    QHash<QString, DeviceInfo> m_devices;
    QList<AlertRecord> m_alerts;
    QList<SceneConfig> m_scenes;
    QList<AutomationRule> m_rules;

    bool m_securityArmed = false;
    bool m_securityLinkLight = true;
    double m_overloadThresholdW = 2000.0;
    int m_manualCurtainPrioritySec = 60;

    QHash<QString, qint64> m_manualCurtainOverrideUntilMs;
    QHash<QString, qint64> m_alertDedupCooldownMs;
    QHash<qint64, QString> m_seqToSceneId;
    QHash<QString, SceneExecutionReceipt> m_activeSceneReceipts;

    QTimer m_scheduleTimer;
    QString m_lastCheckedMinute;
};

} // namespace SmartHome
