#include "comm/TcpCommServer.h"

#include <QDateTime>
#include <QHostAddress>

namespace SmartHome {

TcpCommServer::TcpCommServer(QObject *parent)
    : ICommAdapter(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &TcpCommServer::onNewConnection);
    m_watchdogTimer.setInterval(500);
    connect(&m_watchdogTimer, &QTimer::timeout, this, &TcpCommServer::onWatchdogTick);
}

TcpCommServer::~TcpCommServer()
{
    stop();
}

bool TcpCommServer::start(quint16 port, QString *errorOut)
{
    if (m_server.isListening()) {
        stop();
    }

    if (!m_server.listen(QHostAddress::Any, port)) {
        if (errorOut) *errorOut = m_server.errorString();
        recordLog(QStringLiteral("SYS"), QString(), QStringLiteral("server"), 0, false,
                  QStringLiteral("TCP服务端监听端口 %1 失败: %2").arg(port).arg(m_server.errorString()), QString());
        return false;
    }

    m_watchdogTimer.start();
    const quint16 actualPort = m_server.serverPort();
    recordLog(QStringLiteral("SYS"), QString(), QStringLiteral("server"), 0, true,
              QStringLiteral("TCP服务端启动成功，监听端口 %1").arg(actualPort), QString());
    emit listeningStateChanged(true, actualPort);
    emit statsUpdated(m_stats);
    return true;
}

void TcpCommServer::stop()
{
    m_watchdogTimer.stop();

    const auto sockets = m_framers.keys();
    for (QTcpSocket *sock : sockets) {
        sock->disconnect(this);
        sock->disconnectFromHost();
        sock->deleteLater();
    }
    m_framers.clear();
    m_deviceSockets.clear();
    m_deviceLastSeenMs.clear();
    m_onlineDevices.clear();
    m_pendingCommands.clear();

    if (m_server.isListening()) {
        m_server.close();
        recordLog(QStringLiteral("SYS"), QString(), QStringLiteral("server"), 0, true,
                  QStringLiteral("TCP服务端已停止"), QString());
    }

    m_stats.clientCount = 0;
    emit connectionCountChanged(0);
    emit listeningStateChanged(false, 0);
    emit statsUpdated(m_stats);
}

bool TcpCommServer::isRunning() const
{
    return m_server.isListening();
}

quint16 TcpCommServer::listeningPort() const
{
    return m_server.isListening() ? m_server.serverPort() : 0;
}

qint64 TcpCommServer::sendCommand(const QString &deviceId,
                                  const QString &command,
                                  const QJsonObject &params,
                                  int maxRetries)
{
    const qint64 seq = ++m_nextSeq;
    QTcpSocket *sock = m_deviceSockets.value(deviceId, nullptr);
    if (!sock || sock->state() != QAbstractSocket::ConnectedState || !m_onlineDevices.contains(deviceId)) {
        const QString err = QStringLiteral("目标设备离线或未建立TCP连接");
        recordLog(QStringLiteral("TX"), deviceId, QStringLiteral("command"), seq, false, err, QString());
        QTimer::singleShot(0, this, [this, seq, deviceId, err]() {
            emit commandResult(seq, deviceId, QStringLiteral("offline"), err, {});
        });
        return seq;
    }

    const ProtocolMessage cmdMsg = ProtocolMessage::makeCommand(deviceId, seq, command, params);
    if (!writeMessageToSocket(sock, cmdMsg, QStringLiteral("下发命令 %1").arg(command))) {
        const QString err = QStringLiteral("Socket写入失败");
        QTimer::singleShot(0, this, [this, seq, deviceId, err]() {
            emit commandResult(seq, deviceId, QStringLiteral("error"), err, {});
        });
        return seq;
    }

    PendingCommand pending;
    pending.seq = seq;
    pending.deviceId = deviceId;
    pending.command = command;
    pending.params = params;
    pending.sentAtMs = QDateTime::currentMSecsSinceEpoch();
    pending.retriesLeft = qMax(0, maxRetries);
    m_pendingCommands.insert(seq, pending);
    return seq;
}

void TcpCommServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *sock = m_server.nextPendingConnection();
        m_framers.insert(sock, NdjsonFramer{});
        connect(sock, &QTcpSocket::readyRead, this, &TcpCommServer::onClientReadyRead);
        connect(sock, &QTcpSocket::disconnected, this, &TcpCommServer::onClientDisconnected);

        m_stats.clientCount = m_framers.size();
        recordLog(QStringLiteral("SYS"), QString(), QStringLiteral("connect"), 0, true,
                  QStringLiteral("新客户端接入: %1:%2").arg(sock->peerAddress().toString()).arg(sock->peerPort()),
                  QString());
        emit connectionCountChanged(m_stats.clientCount);
        emit statsUpdated(m_stats);
    }
}

void TcpCommServer::onClientReadyRead()
{
    auto *sock = qobject_cast<QTcpSocket*>(sender());
    if (!sock || !m_framers.contains(sock)) return;

    const QByteArray chunk = sock->readAll();
    bool overflowed = false;
    const QList<QByteArray> frames = m_framers[sock].feed(chunk, &overflowed);
    if (overflowed) {
        ++m_stats.invalidCount;
        recordLog(QStringLiteral("RX"), QString(), QStringLiteral("frame"), 0, false,
                  QStringLiteral("单帧数据超过长度上限，已丢弃缓冲"), QString());
        emit statsUpdated(m_stats);
    }

    for (const QByteArray &frame : frames) {
        processFrame(sock, frame);
    }
}

void TcpCommServer::onClientDisconnected()
{
    auto *sock = qobject_cast<QTcpSocket*>(sender());
    if (!sock) return;

    const QString peer = QStringLiteral("%1:%2").arg(sock->peerAddress().toString()).arg(sock->peerPort());
    m_framers.remove(sock);

    // Mark all devices associated with this socket as offline
    QStringList affectedDevices;
    for (auto it = m_deviceSockets.begin(); it != m_deviceSockets.end(); ) {
        if (it.value() == sock) {
            affectedDevices.append(it.key());
            it = m_deviceSockets.erase(it);
        } else {
            ++it;
        }
    }

    for (const QString &devId : affectedDevices) {
        m_onlineDevices.remove(devId);
        m_deviceLastSeenMs.remove(devId);
        emit deviceOfflineDetected(devId, QStringLiteral("TCP连接已断开 (%1)").arg(peer));
    }

    m_stats.clientCount = m_framers.size();
    recordLog(QStringLiteral("SYS"), QString(), QStringLiteral("disconnect"), 0, true,
              QStringLiteral("客户端断开: %1 (关联 %2 台设备)").arg(peer).arg(affectedDevices.size()),
              QString());
    emit connectionCountChanged(m_stats.clientCount);
    emit statsUpdated(m_stats);

    sock->deleteLater();
}

void TcpCommServer::onWatchdogTick()
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    // 1. Check heartbeat offline timeout
    QStringList timedOutDevices;
    for (const QString &devId : std::as_const(m_onlineDevices)) {
        const qint64 lastSeen = m_deviceLastSeenMs.value(devId, 0);
        if (lastSeen > 0 && (nowMs - lastSeen) > m_offlineTimeoutMs) {
            timedOutDevices.append(devId);
        }
    }
    for (const QString &devId : timedOutDevices) {
        m_onlineDevices.remove(devId);
        recordLog(QStringLiteral("SYS"), devId, QStringLiteral("heartbeat"), 0, false,
                  QStringLiteral("心跳超时（超过 %1 ms），判定设备离线").arg(m_offlineTimeoutMs), QString());
        emit deviceOfflineDetected(devId, QStringLiteral("心跳超时离线"));
    }

    // 2. Check pending command timeout & auto retry
    QList<qint64> expiredSeqs;
    for (auto it = m_pendingCommands.begin(); it != m_pendingCommands.end(); ++it) {
        if ((nowMs - it.value().sentAtMs) >= m_commandTimeoutMs) {
            expiredSeqs.append(it.key());
        }
    }

    for (qint64 seq : expiredSeqs) {
        PendingCommand pending = m_pendingCommands.value(seq);
        QTcpSocket *sock = m_deviceSockets.value(pending.deviceId, nullptr);
        if (pending.retriesLeft > 0 && sock && sock->state() == QAbstractSocket::ConnectedState && m_onlineDevices.contains(pending.deviceId)) {
            pending.retriesLeft -= 1;
            pending.sentAtMs = nowMs;
            m_pendingCommands.insert(seq, pending);

            const ProtocolMessage retryMsg = ProtocolMessage::makeCommand(pending.deviceId, seq, pending.command, pending.params);
            writeMessageToSocket(sock, retryMsg, QStringLiteral("命令超时自动重试 (%1)").arg(pending.command));
        } else {
            m_pendingCommands.remove(seq);
            ++m_stats.timeoutCount;
            const QString err = QStringLiteral("等待设备ACK超时（%1 ms）").arg(m_commandTimeoutMs);
            recordLog(QStringLiteral("SYS"), pending.deviceId, QStringLiteral("timeout"), seq, false, err, QString());
            emit statsUpdated(m_stats);
            emit commandResult(seq, pending.deviceId, QStringLiteral("timeout"), err, {});
        }
    }
}

void TcpCommServer::processFrame(QTcpSocket *socket, const QByteArray &frame)
{
    const QString rawText = QString::fromUtf8(frame);
    ProtocolMessage msg;
    QString errMsg;
    if (!ProtocolMessage::fromJsonBytes(frame, msg, &errMsg)) {
        ++m_stats.invalidCount;
        recordLog(QStringLiteral("RX"), QString(), QStringLiteral("invalid"), 0, false, errMsg, rawText);
        emit statsUpdated(m_stats);
        return;
    }

    // Deduplicate based on device_id + msg_type + seq (skip ack dedup only if not seen yet)
    const QString dedupKey = QStringLiteral("%1|%2|%3").arg(msg.deviceId, msg.msgType).arg(msg.seq);
    if (isDuplicate(dedupKey)) {
        ++m_stats.duplicateCount;
        recordLog(QStringLiteral("RX"), msg.deviceId, msg.msgType, msg.seq, false,
                  QStringLiteral("检测到重复消息序号，已去重丢弃"), rawText);
        emit statsUpdated(m_stats);
        return;
    }

    ++m_stats.rxCount;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    m_deviceSockets.insert(msg.deviceId, socket);
    m_deviceLastSeenMs.insert(msg.deviceId, nowMs);
    m_onlineDevices.insert(msg.deviceId);

    recordLog(QStringLiteral("RX"), msg.deviceId, msg.msgType, msg.seq, true,
              QStringLiteral("解析成功"), rawText);
    emit statsUpdated(m_stats);

    if (msg.msgType == QStringLiteral("ack")) {
        if (m_pendingCommands.contains(msg.seq)) {
            m_pendingCommands.remove(msg.seq);
        }
        const QString status = msg.payload.value(QStringLiteral("status")).toString(QStringLiteral("ok"));
        const QString err = msg.payload.value(QStringLiteral("error_msg")).toString();
        const QJsonObject currentState = msg.payload.value(QStringLiteral("current_state")).toObject();
        emit commandResult(msg.seq, msg.deviceId, status, err, currentState);
    }

    emit messageReceived(msg);
}

bool TcpCommServer::isDuplicate(const QString &key)
{
    if (m_recentKeySet.contains(key)) {
        return true;
    }
    m_recentKeySet.insert(key);
    m_recentKeyQueue.enqueue(key);
    constexpr int kMaxDedupWindow = 2048;
    while (m_recentKeyQueue.size() > kMaxDedupWindow) {
        m_recentKeySet.remove(m_recentKeyQueue.dequeue());
    }
    return false;
}

bool TcpCommServer::writeMessageToSocket(QTcpSocket *socket, const ProtocolMessage &msg, const QString &note)
{
    const QByteArray bytes = msg.toNdjsonLine();
    const qint64 written = socket->write(bytes);
    socket->flush();
    if (written <= 0) {
        recordLog(QStringLiteral("TX"), msg.deviceId, msg.msgType, msg.seq, false,
                  QStringLiteral("发送失败: %1").arg(socket->errorString()),
                  QString::fromUtf8(bytes.trimmed()));
        return false;
    }
    ++m_stats.txCount;
    recordLog(QStringLiteral("TX"), msg.deviceId, msg.msgType, msg.seq, true,
              note, QString::fromUtf8(bytes.trimmed()));
    emit statsUpdated(m_stats);
    return true;
}

void TcpCommServer::recordLog(const QString &dir,
                              const QString &deviceId,
                              const QString &msgType,
                              qint64 seq,
                              bool valid,
                              const QString &note,
                              const QString &rawJson)
{
    CommLogEntry entry;
    entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
    entry.direction = dir;
    entry.deviceId = deviceId;
    entry.msgType = msgType;
    entry.seq = seq;
    entry.valid = valid;
    entry.note = note;
    entry.rawJson = rawJson;
    emit commLogRecorded(entry);
}

} // namespace SmartHome
