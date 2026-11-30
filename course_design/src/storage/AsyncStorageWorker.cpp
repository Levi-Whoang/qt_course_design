#include "storage/AsyncStorageWorker.h"

namespace SmartHome {

AsyncStorageWorker::AsyncStorageWorker(QObject *parent)
    : QObject(parent)
    , m_db(QStringLiteral("smarthome_async_worker"))
{
}

AsyncStorageWorker::~AsyncStorageWorker()
{
    shutdown();
}

void AsyncStorageWorker::initialize(const QString &dbPath)
{
    QString err;
    const bool ok = m_db.open(dbPath, &err);
    if (ok && !m_flushTimer) {
        m_flushTimer = new QTimer(this);
        m_flushTimer->setInterval(1200);
        connect(m_flushTimer, &QTimer::timeout, this, &AsyncStorageWorker::flushNow);
        m_flushTimer->start();
    }
    emit ready(ok, err);
}

void AsyncStorageWorker::enqueueTelemetry(const TelemetryRecord &record)
{
    m_buffer.append(record);
    if (m_buffer.size() >= 25) {
        flushNow();
    }
}

void AsyncStorageWorker::flushNow()
{
    if (m_buffer.isEmpty() || !m_db.isOpen()) return;
    const QList<TelemetryRecord> batch = m_buffer;
    m_buffer.clear();
    if (m_db.insertTelemetryBatch(batch)) {
        m_totalPersisted += batch.size();
        emit batchFlushed(batch.size(), m_totalPersisted);
    }
}

void AsyncStorageWorker::exportAsync(const QString &filePath,
                                     bool isJson,
                                     const QString &roomFilter,
                                     qint64 startMs,
                                     qint64 endMs)
{
    flushNow();
    QString err;
    const bool ok = isJson
                        ? m_db.exportTelemetryJson(filePath, roomFilter, startMs, endMs, &err)
                        : m_db.exportTelemetryCsv(filePath, roomFilter, startMs, endMs, &err);
    emit exportFinished(ok, ok ? QStringLiteral("异步导出完成：%1").arg(filePath)
                               : QStringLiteral("导出失败：%1").arg(err));
}

void AsyncStorageWorker::shutdown()
{
    if (m_flushTimer) {
        m_flushTimer->stop();
    }
    flushNow();
    m_db.close();
}

} // namespace SmartHome
