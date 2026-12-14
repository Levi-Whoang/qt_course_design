#include "simulator/SimulatorEngine.h"

#include <QDateTime>
#include <QRandomGenerator>

namespace SmartHome {

SimulatorEngine::SimulatorEngine(QObject *parent)
    : QObject(parent)
    , m_devices(VirtualDevice::createDefaultHomeDevices())
{
    connect(&m_socket, &QTcpSocket::connected, this, &SimulatorEngine::onSocketConnected);
    connect(&m_socket, &QTcpSocket::disconnected, this, &SimulatorEngine::onSocketDisconnected);
    connect(&m_socket, &QTcpSocket::errorOccurred, this, &SimulatorEngine::onSocketError);
    connect(&m_socket, &QTcpSocket::readyRead, this, &SimulatorEngine::onSocketReadyRead);

    m_telemetryTimer.setInterval(2000);
    connect(&m_telemetryTimer, &QTimer::timeout, this, &SimulatorEngine::onTelemetryTick);

    m_heartbeatTimer.setInterval(kHeartbeatIntervalMs);
    connect(&m_heartbeatTimer, &QTimer::timeout, this, &SimulatorEngine::onHeartbeatTick);

    m_reconnectTimer.setInterval(3000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &SimulatorEngine::onReconnectTick);
}

SimulatorEngine::~SimulatorEngine()
{
    disconnectFromServer();
}

void SimulatorEngine::connectToServer(const QString &host, quint16 port)
{
    m_host = host.trimmed();
    m_port = port;
    m_manualDisconnect = false;
    m_reconnectTimer.stop();
    m_framer.clear();

    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.abort();
    }
    emit connectionStateChanged(false, QStringLiteral("正在连接 %1:%2 ...").arg(m_host).arg(m_port));
    m_socket.connectToHost(m_host, m_port);
}

void SimulatorEngine::disconnectFromServer()
{
    m_manualDisconnect = true;
    m_reconnectTimer.stop();
    m_telemetryTimer.stop();
    m_heartbeatTimer.stop();
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.disconnectFromHost();
        if (m_socket.state() != QAbstractSocket::UnconnectedState) {
            m_socket.abort();
        }
    }
}

bool SimulatorEngine::isConnected() const
{
    return m_socket.state() == QAbstractSocket::ConnectedState;
}

void SimulatorEngine::setTelemetryIntervalMs(int ms)
{
    m_telemetryTimer.setInterval(qBound(500, ms, 30000));
}

void SimulatorEngine::setHeartbeatIntervalMs(int ms)
{
    m_heartbeatTimer.setInterval(qBound(1000, ms, 30000));
}

VirtualDevice *SimulatorEngine::findDevice(const QString &deviceId)
{
    for (auto &d : m_devices) {
        if (d.deviceId == deviceId) {
            return &d;
        }
    }
    return nullptr;
}

void SimulatorEngine::setDeviceEnabled(const QString &deviceId, bool enabled)
{
    if (auto *d = findDevice(deviceId)) {
        d->enabled = enabled;
        if (enabled && isConnected()) {
            sendMessage(ProtocolMessage::makeRegister(
                d->deviceId, ++m_nextSeq, d->name, d->room,
                deviceTypeToKey(d->type), d->capabilities, d->state),
                QStringLiteral("设备上线注册"));
        }
        emit devicesUpdated();
    }
}

void SimulatorEngine::setDeviceStateValue(const QString &deviceId, const QString &key, const QJsonValue &val, bool pushNow)
{
    if (auto *d = findDevice(deviceId)) {
        d->state.insert(key, val);
        if (d->type == DeviceType::PowerMeter && key == QStringLiteral("power_w")) {
            m_manualPowerHoldUntilMs.insert(deviceId, QDateTime::currentMSecsSinceEpoch() + 15000);
        }
        if (pushNow && d->enabled && isConnected()) {
            sendMessage(ProtocolMessage::makeTelemetry(d->deviceId, ++m_nextSeq, d->buildTelemetryPayload()),
                        QStringLiteral("手动调参上报"));
        }
        emit devicesUpdated();
    }
}

void SimulatorEngine::triggerSecurityEvent(const QString &deviceId, bool triggered)
{
    auto *d = findDevice(deviceId);
    if (!d || !d->enabled || !isConnected()) return;

    if (d->type == DeviceType::DoorSensor) {
        d->state.insert(QStringLiteral("door_open"), triggered);
        sendMessage(ProtocolMessage::makeTelemetry(d->deviceId, ++m_nextSeq, d->buildTelemetryPayload()),
                    QStringLiteral("门磁状态变化"));
        if (triggered) {
            sendMessage(ProtocolMessage::makeEvent(
                d->deviceId, ++m_nextSeq, QStringLiteral("door_opened"), QStringLiteral("critical"),
                QStringLiteral("%1 检测到异常开门事件").arg(d->name), d->state),
                QStringLiteral("门磁入侵事件"));
        }
    } else if (d->type == DeviceType::PirSensor) {
        d->state.insert(QStringLiteral("motion"), triggered);
        sendMessage(ProtocolMessage::makeTelemetry(d->deviceId, ++m_nextSeq, d->buildTelemetryPayload()),
                    QStringLiteral("人体感应变化"));
        if (triggered) {
            sendMessage(ProtocolMessage::makeEvent(
                d->deviceId, ++m_nextSeq, QStringLiteral("motion_detected"), QStringLiteral("critical"),
                QStringLiteral("%1 检测到人员闯入移动").arg(d->name), d->state),
                QStringLiteral("PIR移动事件"));
        }
    }
    emit devicesUpdated();
}

void SimulatorEngine::sendRawInvalidJson(const QString &rawText)
{
    if (!isConnected()) return;
    QByteArray data = rawText.toUtf8();
    if (!data.endsWith('\n')) data.append('\n');
    m_socket.write(data);
    m_socket.flush();

    CommLogEntry entry;
    entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
    entry.direction = QStringLiteral("TX");
    entry.msgType = QStringLiteral("fault_invalid");
    entry.valid = false;
    entry.note = QStringLiteral("故障注入：发送非法/缺字段JSON帧");
    entry.rawJson = rawText;
    emit logGenerated(entry);
}

void SimulatorEngine::resendLastTelemetryDuplicate()
{
    if (!isConnected() || m_lastSentTelemetryFrame.isEmpty()) return;
    m_socket.write(m_lastSentTelemetryFrame);
    m_socket.flush();

    CommLogEntry entry;
    entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
    entry.direction = QStringLiteral("TX");
    entry.msgType = QStringLiteral("fault_duplicate");
    entry.valid = false;
    entry.note = QStringLiteral("故障注入：重发上一条相同 seq 报文");
    entry.rawJson = QString::fromUtf8(m_lastSentTelemetryFrame.trimmed());
    emit logGenerated(entry);
}

void SimulatorEngine::setRecording(bool recording)
{
    m_recording = recording;
    if (recording) {
        m_recordedFrames.clear();
    }
}

void SimulatorEngine::playbackRecorded()
{
    if (!isConnected() || m_recordedFrames.isEmpty()) return;
    for (int i = 0; i < m_recordedFrames.size(); ++i) {
        const QByteArray raw = m_recordedFrames.at(i);
        QTimer::singleShot(i * 120, this, [this, raw]() {
            if (!isConnected()) return;
            ProtocolMessage msg;
            if (ProtocolMessage::fromJsonBytes(raw.trimmed(), msg)) {
                // Reassign fresh seq & timestamp so playback is accepted cleanly
                msg.seq = ++m_nextSeq;
                msg.timestamp = QDateTime::currentMSecsSinceEpoch();
                sendMessage(msg, QStringLiteral("录制报文回放"));
            }
        });
    }
}

void SimulatorEngine::onSocketConnected()
{
    m_reconnectTimer.stop();
    emit connectionStateChanged(true, QStringLiteral("已连接至 %1:%2").arg(m_host).arg(m_port));
    registerAllEnabledDevices();
    m_telemetryTimer.start();
    m_heartbeatTimer.start();
}

void SimulatorEngine::onSocketDisconnected()
{
    m_telemetryTimer.stop();
    m_heartbeatTimer.stop();
    emit connectionStateChanged(false, QStringLiteral("连接已断开"));
    if (m_autoReconnect && !m_manualDisconnect) {
        m_reconnectTimer.start();
    }
}

void SimulatorEngine::onSocketError(QAbstractSocket::SocketError)
{
    emit connectionStateChanged(false, QStringLiteral("连接异常: %1").arg(m_socket.errorString()));
    if (m_autoReconnect && !m_manualDisconnect && !m_reconnectTimer.isActive()) {
        m_reconnectTimer.start();
    }
}

void SimulatorEngine::onSocketReadyRead()
{
    const QList<QByteArray> frames = m_framer.feed(m_socket.readAll());
    for (const QByteArray &frame : frames) {
        ProtocolMessage msg;
        QString err;
        if (ProtocolMessage::fromJsonBytes(frame, msg, &err)) {
            CommLogEntry entry;
            entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
            entry.direction = QStringLiteral("RX");
            entry.deviceId = msg.deviceId;
            entry.msgType = msg.msgType;
            entry.seq = msg.seq;
            entry.valid = true;
            entry.note = QStringLiteral("收到控制端消息");
            entry.rawJson = QString::fromUtf8(frame);
            emit logGenerated(entry);

            if (msg.msgType == QStringLiteral("command")) {
                handleIncomingCommand(msg);
            }
        }
    }
}

void SimulatorEngine::onTelemetryTick()
{
    if (!isConnected()) return;
    const double deltaSec = m_telemetryTimer.interval() / 1000.0;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    for (auto &d : m_devices) {
        if (!d.enabled || d.type == DeviceType::PowerMeter) continue;
        d.checkTimedCompletion(nowMs);
        d.stepTelemetry(deltaSec);
    }
    recalculateRoomPowerMeters(deltaSec, QString(), false);

    for (const auto &d : std::as_const(m_devices)) {
        if (!d.enabled) continue;
        sendMessage(ProtocolMessage::makeTelemetry(d.deviceId, ++m_nextSeq, d.buildTelemetryPayload()),
                    QStringLiteral("周期遥测上报"));
    }
    emit devicesUpdated();
}

void SimulatorEngine::onHeartbeatTick()
{
    if (!isConnected() || m_fault.pauseHeartbeat) return;
    for (const auto &d : std::as_const(m_devices)) {
        if (!d.enabled) continue;
        const QString st = d.busy ? QStringLiteral("busy") : QStringLiteral("online");
        sendMessage(ProtocolMessage::makeHeartbeat(d.deviceId, ++m_nextSeq, d.rssi, d.uptimeSec, st),
                    QStringLiteral("周期心跳"));
    }
}

void SimulatorEngine::onReconnectTick()
{
    if (!isConnected() && !m_manualDisconnect) {
        emit connectionStateChanged(false, QStringLiteral("尝试重连 %1:%2 ...").arg(m_host).arg(m_port));
        m_socket.abort();
        m_socket.connectToHost(m_host, m_port);
    }
}

void SimulatorEngine::registerAllEnabledDevices()
{
    recalculateRoomPowerMeters(0.0, QString(), false);
    for (const auto &d : std::as_const(m_devices)) {
        if (!d.enabled) continue;
        sendMessage(ProtocolMessage::makeRegister(
            d.deviceId, ++m_nextSeq, d.name, d.room,
            deviceTypeToKey(d.type), d.capabilities, d.state),
            QStringLiteral("设备上电注册"));
    }
}

void SimulatorEngine::recalculateRoomPowerMeters(double deltaSec, const QString &onlyRoom, bool pushImmediately)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    QHash<QString, double> roomPower;
    for (const auto &d : std::as_const(m_devices)) {
        if (!d.enabled || d.type == DeviceType::PowerMeter) continue;
        roomPower[d.room] += d.computeCurrentPowerW();
    }

    for (auto &pm : m_devices) {
        if (!pm.enabled || pm.type != DeviceType::PowerMeter) continue;
        if (!onlyRoom.isEmpty() && pm.room != onlyRoom) continue;
        if (m_manualPowerHoldUntilMs.value(pm.deviceId, 0) > nowMs) continue;

        // Small realistic room base standby load (router/gateway/outlets ~ 12W) + exact sum of room appliances
        const double jitter = (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * 1.2;
        const double totalW = qMax(5.0, qRound((12.0 + roomPower.value(pm.room, 0.0) + jitter) * 10.0) / 10.0);
        const double v = qBound(216.0, qRound((220.0 + (QRandomGenerator::global()->generateDouble() * 2.0 - 1.0) * 1.5) * 10.0) / 10.0, 224.0);
        const double c = qRound((totalW / v) * 100.0) / 100.0;
        double kwh = pm.state.value(QStringLiteral("energy_kwh")).toDouble(1.0);
        if (deltaSec > 0.0) {
            kwh += totalW * deltaSec / 3600000.0;
        }
        pm.state.insert(QStringLiteral("power_w"), totalW);
        pm.state.insert(QStringLiteral("voltage_v"), v);
        pm.state.insert(QStringLiteral("current_a"), c);
        pm.state.insert(QStringLiteral("energy_kwh"), qRound(kwh * 1000.0) / 1000.0);

        if (pushImmediately && isConnected()) {
            sendMessage(ProtocolMessage::makeTelemetry(pm.deviceId, ++m_nextSeq, pm.buildTelemetryPayload()),
                        QStringLiteral("电器开关联动实时功率上报"));
        }
    }
}

void SimulatorEngine::sendMessage(const ProtocolMessage &msg, const QString &note)
{
    if (!isConnected()) return;
    const QByteArray bytes = msg.toNdjsonLine();
    m_socket.write(bytes);
    m_socket.flush();

    if (msg.msgType == QStringLiteral("telemetry")) {
        m_lastSentTelemetryFrame = bytes;
    }
    if (m_recording && m_recordedFrames.size() < 200) {
        m_recordedFrames.append(bytes);
    }

    CommLogEntry entry;
    entry.timestampMs = msg.timestamp;
    entry.direction = QStringLiteral("TX");
    entry.deviceId = msg.deviceId;
    entry.msgType = msg.msgType;
    entry.seq = msg.seq;
    entry.valid = true;
    entry.note = note;
    entry.rawJson = QString::fromUtf8(bytes.trimmed());
    emit logGenerated(entry);
}

void SimulatorEngine::handleIncomingCommand(const ProtocolMessage &cmdMsg)
{
    if (m_fault.dropAck) {
        CommLogEntry entry;
        entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
        entry.direction = QStringLiteral("SYS");
        entry.deviceId = cmdMsg.deviceId;
        entry.msgType = QStringLiteral("fault_drop_ack");
        entry.seq = cmdMsg.seq;
        entry.valid = false;
        entry.note = QStringLiteral("故障注入：已丢弃 ACK 应答（测试超时）");
        emit logGenerated(entry);
        return;
    }

    const int delay = qMax(0, m_fault.extraDelayMs);
    auto processFn = [this, cmdMsg]() {
        if (!isConnected()) return;
        VirtualDevice *d = findDevice(cmdMsg.deviceId);
        if (!d || !d->enabled) {
            sendMessage(ProtocolMessage::makeAck(
                cmdMsg.deviceId, cmdMsg.seq, QStringLiteral("error"), 404,
                QStringLiteral("虚拟设备未找到或已禁用")),
                QStringLiteral("命令应答(设备不可用)"));
            return;
        }

        if (m_fault.forceBusy) {
            sendMessage(ProtocolMessage::makeAck(
                cmdMsg.deviceId, cmdMsg.seq, QStringLiteral("busy"), 503,
                QStringLiteral("故障注入：设备忙碌中"), d->state),
                QStringLiteral("命令应答(忙碌)"));
            return;
        }

        const QString cmdName = cmdMsg.payload.value(QStringLiteral("command")).toString();
        const QJsonObject params = cmdMsg.payload.value(QStringLiteral("params")).toObject();
        QString errMsg;
        const QString st = d->executeCommand(cmdName, params, QDateTime::currentMSecsSinceEpoch(), errMsg);
        const int code = (st == QStringLiteral("ok")) ? 0 : (st == QStringLiteral("busy") ? 503 : 400);
        sendMessage(ProtocolMessage::makeAck(d->deviceId, cmdMsg.seq, st, code, errMsg, d->state),
                    QStringLiteral("命令执行应答(%1)").arg(st));
        if (st == QStringLiteral("ok")) {
            sendMessage(ProtocolMessage::makeTelemetry(d->deviceId, ++m_nextSeq, d->buildTelemetryPayload()),
                        QStringLiteral("命令后状态同步"));
            recalculateRoomPowerMeters(0.0, d->room, true);
        }
        emit devicesUpdated();
    };

    if (delay > 0) {
        QTimer::singleShot(delay, this, processFn);
    } else {
        processFn();
    }
}

} // namespace SmartHome
