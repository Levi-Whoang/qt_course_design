#pragma once

#include "comm/ICommAdapter.h"
#include "common/AppInfo.h"

#include <QHash>
#include <QQueue>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

namespace SmartHome {

class TcpCommServer : public ICommAdapter {
    Q_OBJECT
public:
    explicit TcpCommServer(QObject *parent = nullptr);
    ~TcpCommServer() override;

    bool start(quint16 port = kDefaultTcpPort, QString *errorOut = nullptr) override;
    void stop() override;
    bool isRunning() const override;
    quint16 listeningPort() const override;

    qint64 sendCommand(const QString &deviceId,
                       const QString &command,
                       const QJsonObject &params,
                       int maxRetries = 1) override;
    CommStats stats() const override { return m_stats; }

    void setOfflineTimeoutMs(int ms) { m_offlineTimeoutMs = ms; }
    void setCommandTimeoutMs(int ms) { m_commandTimeoutMs = ms; }
    int offlineTimeoutMs() const { return m_offlineTimeoutMs; }
    int commandTimeoutMs() const { return m_commandTimeoutMs; }

private slots:
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();
    void onWatchdogTick();

private:
    struct PendingCommand {
        qint64 seq = 0;
        QString deviceId;
        QString command;
        QJsonObject params;
        qint64 sentAtMs = 0;
        int retriesLeft = 0;
    };

    void processFrame(QTcpSocket *socket, const QByteArray &frame);
    bool isDuplicate(const QString &key);
    bool writeMessageToSocket(QTcpSocket *socket, const ProtocolMessage &msg, const QString &note);
    void recordLog(const QString &dir,
                   const QString &deviceId,
                   const QString &msgType,
                   qint64 seq,
                   bool valid,
                   const QString &note,
                   const QString &rawJson);

    QTcpServer m_server;
    QTimer m_watchdogTimer;
    QHash<QTcpSocket*, NdjsonFramer> m_framers;
    QHash<QString, QTcpSocket*> m_deviceSockets;
    QHash<QString, qint64> m_deviceLastSeenMs;
    QSet<QString> m_onlineDevices;

    QHash<qint64, PendingCommand> m_pendingCommands;
    qint64 m_nextSeq = 1000;

    // Sliding window dedup (keeps last 2048 message keys)
    QSet<QString> m_recentKeySet;
    QQueue<QString> m_recentKeyQueue;

    int m_offlineTimeoutMs = kOfflineTimeoutMs;
    int m_commandTimeoutMs = kCommandTimeoutMs;
    CommStats m_stats;
};

} // namespace SmartHome
