#pragma once

#include "common/AppInfo.h"
#include "common/ProtocolMessage.h"
#include "simulator/VirtualDevice.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

namespace SmartHome {

struct FaultInjectionConfig {
    bool dropAck = false;
    bool forceBusy = false;
    bool pauseHeartbeat = false;
    int extraDelayMs = 0;
};

class SimulatorEngine : public QObject {
    Q_OBJECT
public:
    explicit SimulatorEngine(QObject *parent = nullptr);
    ~SimulatorEngine() override;

    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();
    bool isConnected() const;

    void setAutoReconnect(bool enabled) { m_autoReconnect = enabled; }
    void setTelemetryIntervalMs(int ms);
    void setHeartbeatIntervalMs(int ms);

    QList<VirtualDevice> &devices() { return m_devices; }
    const QList<VirtualDevice> &devices() const { return m_devices; }
    VirtualDevice *findDevice(const QString &deviceId);

    void setDeviceEnabled(const QString &deviceId, bool enabled);
    void setDeviceStateValue(const QString &deviceId, const QString &key, const QJsonValue &val, bool pushNow = true);
    void triggerSecurityEvent(const QString &deviceId, bool triggered);
    void sendRawInvalidJson(const QString &rawText);
    void resendLastTelemetryDuplicate();

    void setFaultConfig(const FaultInjectionConfig &cfg) { m_fault = cfg; }
    FaultInjectionConfig faultConfig() const { return m_fault; }

    // Recording & playback
    void setRecording(bool recording);
    bool isRecording() const { return m_recording; }
    int recordedCount() const { return m_recordedFrames.size(); }
    void clearRecording() { m_recordedFrames.clear(); }
    void playbackRecorded();

signals:
    void connectionStateChanged(bool connected, const QString &info);
    void devicesUpdated();
    void logGenerated(const SmartHome::CommLogEntry &entry);

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onSocketReadyRead();
    void onTelemetryTick();
    void onHeartbeatTick();
    void onReconnectTick();

private:
    void registerAllEnabledDevices();
    void recalculateRoomPowerMeters(double deltaSec, const QString &onlyRoom = QString(), bool pushImmediately = false);
    void sendMessage(const ProtocolMessage &msg, const QString &note);
    void handleIncomingCommand(const ProtocolMessage &cmdMsg);

    QTcpSocket m_socket;
    NdjsonFramer m_framer;
    QTimer m_telemetryTimer;
    QTimer m_heartbeatTimer;
    QTimer m_reconnectTimer;

    QString m_host = QStringLiteral("127.0.0.1");
    quint16 m_port = kDefaultTcpPort;
    bool m_autoReconnect = true;
    bool m_manualDisconnect = false;
    qint64 m_nextSeq = 1;

    QList<VirtualDevice> m_devices;
    FaultInjectionConfig m_fault;
    QByteArray m_lastSentTelemetryFrame;

    bool m_recording = false;
    QList<QByteArray> m_recordedFrames;
    QHash<QString, qint64> m_manualPowerHoldUntilMs;
};

} // namespace SmartHome
