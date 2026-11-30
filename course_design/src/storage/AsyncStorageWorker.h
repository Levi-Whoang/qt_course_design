#pragma once

#include "common/DeviceTypes.h"
#include "storage/DatabaseManager.h"

#include <QList>
#include <QObject>
#include <QTimer>

namespace SmartHome {

class AsyncStorageWorker : public QObject {
    Q_OBJECT
public:
    explicit AsyncStorageWorker(QObject *parent = nullptr);
    ~AsyncStorageWorker() override;

public slots:
    void initialize(const QString &dbPath);
    void enqueueTelemetry(const SmartHome::TelemetryRecord &record);
    void flushNow();
    void exportAsync(const QString &filePath,
                     bool isJson,
                     const QString &roomFilter,
                     qint64 startMs,
                     qint64 endMs);
    void shutdown();

signals:
    void ready(bool ok, const QString &error);
    void batchFlushed(int count, qint64 totalPersisted);
    void exportFinished(bool ok, const QString &message);

private:
    DatabaseManager m_db;
    QList<TelemetryRecord> m_buffer;
    QTimer *m_flushTimer = nullptr;
    qint64 m_totalPersisted = 0;
};

} // namespace SmartHome
