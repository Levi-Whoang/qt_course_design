#pragma once

#include "common/DeviceTypes.h"
#include "common/ProtocolMessage.h"

#include <QJsonObject>
#include <QObject>
#include <QString>

namespace SmartHome {

struct CommStats {
    int clientCount = 0;
    qint64 rxCount = 0;
    qint64 txCount = 0;
    qint64 invalidCount = 0;
    qint64 duplicateCount = 0;
    qint64 timeoutCount = 0;
};

class ICommAdapter : public QObject {
    Q_OBJECT
public:
    explicit ICommAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~ICommAdapter() override = default;

    virtual bool start(quint16 port, QString *errorOut = nullptr) = 0;
    virtual void stop() = 0;
    virtual bool isRunning() const = 0;
    virtual quint16 listeningPort() const = 0;
    virtual qint64 sendCommand(const QString &deviceId,
                               const QString &command,
                               const QJsonObject &params,
                               int maxRetries = 1) = 0;
    virtual CommStats stats() const = 0;

signals:
    void listeningStateChanged(bool running, quint16 port);
    void connectionCountChanged(int count);
    void messageReceived(const SmartHome::ProtocolMessage &msg);
    void deviceOfflineDetected(const QString &deviceId, const QString &reason);
    void commandResult(qint64 seq,
                       const QString &deviceId,
                       const QString &status,
                       const QString &errorMsg,
                       const QJsonObject &currentState);
    void commLogRecorded(const SmartHome::CommLogEntry &entry);
    void statsUpdated(const SmartHome::CommStats &stats);
};

} // namespace SmartHome

Q_DECLARE_METATYPE(SmartHome::CommStats)
