#include "common/ProtocolMessage.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>

namespace SmartHome {

namespace {

bool checkRange(const QJsonObject &obj, const QString &key, double minVal, double maxVal, QString *err)
{
    if (!obj.contains(key)) {
        return true;
    }
    const QJsonValue v = obj.value(key);
    if (!v.isDouble()) {
        if (err) *err = QStringLiteral("字段 %1 不是有效数值").arg(key);
        return false;
    }
    const double d = v.toDouble();
    if (d < minVal || d > maxVal) {
        if (err) *err = QStringLiteral("字段 %1 数值 %2 超出允许范围 [%3, %4]")
                            .arg(key).arg(d).arg(minVal).arg(maxVal);
        return false;
    }
    return true;
}

} // namespace

QJsonObject ProtocolMessage::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("device_id"), deviceId);
    obj.insert(QStringLiteral("msg_type"), msgType);
    obj.insert(QStringLiteral("timestamp"), timestamp);
    obj.insert(QStringLiteral("seq"), seq);
    obj.insert(QStringLiteral("payload"), payload);
    return obj;
}

QByteArray ProtocolMessage::toNdjsonLine() const
{
    QByteArray bytes = QJsonDocument(toJson()).toJson(QJsonDocument::Compact);
    bytes.append('\n');
    return bytes;
}

bool ProtocolMessage::fromJsonBytes(const QByteArray &rawBytes, ProtocolMessage &outMsg, QString *errorOut)
{
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(rawBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = QStringLiteral("JSON解析失败: %1").arg(parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("device_id")).isString() || root.value(QStringLiteral("device_id")).toString().trimmed().isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("缺少有效的 device_id 字段");
        return false;
    }
    if (!root.value(QStringLiteral("msg_type")).isString()) {
        if (errorOut) *errorOut = QStringLiteral("缺少有效的 msg_type 字段");
        return false;
    }
    if (!root.contains(QStringLiteral("seq")) || !root.value(QStringLiteral("seq")).isDouble()) {
        if (errorOut) *errorOut = QStringLiteral("缺少有效的 seq 序号字段");
        return false;
    }
    if (!root.contains(QStringLiteral("payload")) || !root.value(QStringLiteral("payload")).isObject()) {
        if (errorOut) *errorOut = QStringLiteral("缺少有效的 payload 对象字段");
        return false;
    }

    static const QSet<QString> kValidTypes = {
        QStringLiteral("register"),
        QStringLiteral("heartbeat"),
        QStringLiteral("telemetry"),
        QStringLiteral("event"),
        QStringLiteral("command"),
        QStringLiteral("ack")
    };

    const QString type = root.value(QStringLiteral("msg_type")).toString().trimmed().toLower();
    if (!kValidTypes.contains(type)) {
        if (errorOut) *errorOut = QStringLiteral("不支持的 msg_type: %1").arg(type);
        return false;
    }

    ProtocolMessage msg;
    msg.deviceId = root.value(QStringLiteral("device_id")).toString().trimmed();
    msg.msgType = type;
    msg.timestamp = root.contains(QStringLiteral("timestamp"))
                        ? static_cast<qint64>(root.value(QStringLiteral("timestamp")).toDouble())
                        : QDateTime::currentMSecsSinceEpoch();
    msg.seq = static_cast<qint64>(root.value(QStringLiteral("seq")).toDouble());
    msg.payload = root.value(QStringLiteral("payload")).toObject();

    if (!validatePayload(msg, errorOut)) {
        return false;
    }

    outMsg = msg;
    return true;
}

bool ProtocolMessage::validatePayload(const ProtocolMessage &msg, QString *errorOut)
{
    const QJsonObject &p = msg.payload;
    if (msg.msgType == QStringLiteral("register")) {
        if (p.value(QStringLiteral("name")).toString().trimmed().isEmpty()
            || p.value(QStringLiteral("room")).toString().trimmed().isEmpty()
            || p.value(QStringLiteral("device_type")).toString().trimmed().isEmpty()) {
            if (errorOut) *errorOut = QStringLiteral("register 报文缺少 name/room/device_type");
            return false;
        }
    } else if (msg.msgType == QStringLiteral("command")) {
        if (p.value(QStringLiteral("command")).toString().trimmed().isEmpty()) {
            if (errorOut) *errorOut = QStringLiteral("command 报文缺少 command 字段");
            return false;
        }
    } else if (msg.msgType == QStringLiteral("ack")) {
        if (p.value(QStringLiteral("status")).toString().trimmed().isEmpty()) {
            if (errorOut) *errorOut = QStringLiteral("ack 报文缺少 status 字段");
            return false;
        }
    } else if (msg.msgType == QStringLiteral("telemetry")) {
        if (!checkRange(p, QStringLiteral("temperature"), -40.0, 100.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("humidity"), 0.0, 100.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("illuminance"), 0.0, 100000.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("power_w"), 0.0, 50000.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("voltage_v"), 0.0, 400.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("current_a"), 0.0, 200.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("brightness"), 0.0, 100.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("position"), 0.0, 100.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("soil_moisture"), 0.0, 100.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("water_level"), 0.0, 100.0, errorOut)) return false;
        if (!checkRange(p, QStringLiteral("pet_food_level"), 0.0, 100.0, errorOut)) return false;
    }
    return true;
}

ProtocolMessage ProtocolMessage::makeRegister(const QString &deviceId,
                                              qint64 seq,
                                              const QString &name,
                                              const QString &room,
                                              const QString &deviceType,
                                              const QStringList &capabilities,
                                              const QJsonObject &initialState)
{
    ProtocolMessage msg;
    msg.deviceId = deviceId;
    msg.msgType = QStringLiteral("register");
    msg.timestamp = QDateTime::currentMSecsSinceEpoch();
    msg.seq = seq;

    QJsonArray capArr;
    for (const auto &c : capabilities) {
        capArr.append(c);
    }
    QJsonObject p;
    p.insert(QStringLiteral("name"), name);
    p.insert(QStringLiteral("room"), room);
    p.insert(QStringLiteral("device_type"), deviceType);
    p.insert(QStringLiteral("capabilities"), capArr);
    p.insert(QStringLiteral("state"), initialState);
    msg.payload = p;
    return msg;
}

ProtocolMessage ProtocolMessage::makeHeartbeat(const QString &deviceId, qint64 seq, int rssi, qint64 uptimeSec, const QString &status)
{
    ProtocolMessage msg;
    msg.deviceId = deviceId;
    msg.msgType = QStringLiteral("heartbeat");
    msg.timestamp = QDateTime::currentMSecsSinceEpoch();
    msg.seq = seq;

    QJsonObject p;
    p.insert(QStringLiteral("status"), status);
    p.insert(QStringLiteral("rssi"), rssi);
    p.insert(QStringLiteral("uptime_sec"), uptimeSec);
    msg.payload = p;
    return msg;
}

ProtocolMessage ProtocolMessage::makeTelemetry(const QString &deviceId, qint64 seq, const QJsonObject &payload)
{
    ProtocolMessage msg;
    msg.deviceId = deviceId;
    msg.msgType = QStringLiteral("telemetry");
    msg.timestamp = QDateTime::currentMSecsSinceEpoch();
    msg.seq = seq;
    msg.payload = payload;
    return msg;
}

ProtocolMessage ProtocolMessage::makeEvent(const QString &deviceId, qint64 seq, const QString &eventType, const QString &level, const QString &message, const QJsonObject &extra)
{
    ProtocolMessage msg;
    msg.deviceId = deviceId;
    msg.msgType = QStringLiteral("event");
    msg.timestamp = QDateTime::currentMSecsSinceEpoch();
    msg.seq = seq;

    QJsonObject p = extra;
    p.insert(QStringLiteral("event_type"), eventType);
    p.insert(QStringLiteral("level"), level);
    p.insert(QStringLiteral("message"), message);
    msg.payload = p;
    return msg;
}

ProtocolMessage ProtocolMessage::makeCommand(const QString &deviceId, qint64 seq, const QString &command, const QJsonObject &params)
{
    ProtocolMessage msg;
    msg.deviceId = deviceId;
    msg.msgType = QStringLiteral("command");
    msg.timestamp = QDateTime::currentMSecsSinceEpoch();
    msg.seq = seq;

    QJsonObject p;
    p.insert(QStringLiteral("command"), command);
    p.insert(QStringLiteral("params"), params);
    msg.payload = p;
    return msg;
}

ProtocolMessage ProtocolMessage::makeAck(const QString &deviceId, qint64 seq, const QString &status, int errorCode, const QString &errorMsg, const QJsonObject &currentState)
{
    ProtocolMessage msg;
    msg.deviceId = deviceId;
    msg.msgType = QStringLiteral("ack");
    msg.timestamp = QDateTime::currentMSecsSinceEpoch();
    msg.seq = seq;

    QJsonObject p;
    p.insert(QStringLiteral("status"), status);
    p.insert(QStringLiteral("error_code"), errorCode);
    p.insert(QStringLiteral("error_msg"), errorMsg);
    if (!currentState.isEmpty()) {
        p.insert(QStringLiteral("current_state"), currentState);
    }
    msg.payload = p;
    return msg;
}

QList<QByteArray> NdjsonFramer::feed(const QByteArray &chunk, bool *overflowed)
{
    if (overflowed) *overflowed = false;
    QList<QByteArray> frames;
    m_buffer.append(chunk);

    int newlineIdx = m_buffer.indexOf('\n');
    while (newlineIdx >= 0) {
        QByteArray line = m_buffer.left(newlineIdx).trimmed();
        m_buffer.remove(0, newlineIdx + 1);
        if (!line.isEmpty()) {
            frames.append(line);
        }
        newlineIdx = m_buffer.indexOf('\n');
    }

    if (m_buffer.size() > kMaxLineBytes) {
        m_buffer.clear();
        if (overflowed) *overflowed = true;
    }
    return frames;
}

void NdjsonFramer::clear()
{
    m_buffer.clear();
}

} // namespace SmartHome
