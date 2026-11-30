#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace SmartHome {

struct ProtocolMessage {
    QString deviceId;
    QString msgType;     // register / heartbeat / telemetry / event / command / ack
    qint64 timestamp = 0; // Unix epoch ms
    qint64 seq = 0;
    QJsonObject payload;

    QJsonObject toJson() const;
    QByteArray toNdjsonLine() const;

    static bool fromJsonBytes(const QByteArray &rawBytes, ProtocolMessage &outMsg, QString *errorOut = nullptr);
    static bool validatePayload(const ProtocolMessage &msg, QString *errorOut = nullptr);

    static ProtocolMessage makeRegister(const QString &deviceId,
                                        qint64 seq,
                                        const QString &name,
                                        const QString &room,
                                        const QString &deviceType,
                                        const QStringList &capabilities,
                                        const QJsonObject &initialState);
    static ProtocolMessage makeHeartbeat(const QString &deviceId, qint64 seq, int rssi, qint64 uptimeSec, const QString &status = QStringLiteral("online"));
    static ProtocolMessage makeTelemetry(const QString &deviceId, qint64 seq, const QJsonObject &payload);
    static ProtocolMessage makeEvent(const QString &deviceId, qint64 seq, const QString &eventType, const QString &level, const QString &message, const QJsonObject &extra = {});
    static ProtocolMessage makeCommand(const QString &deviceId, qint64 seq, const QString &command, const QJsonObject &params);
    static ProtocolMessage makeAck(const QString &deviceId, qint64 seq, const QString &status, int errorCode, const QString &errorMsg, const QJsonObject &currentState = {});
};

class NdjsonFramer {
public:
    static constexpr int kMaxLineBytes = 65536;

    QList<QByteArray> feed(const QByteArray &chunk, bool *overflowed = nullptr);
    void clear();

private:
    QByteArray m_buffer;
};

} // namespace SmartHome
