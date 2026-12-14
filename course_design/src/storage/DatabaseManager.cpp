#include "storage/DatabaseManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextStream>
#include <QVariant>

namespace SmartHome {

DatabaseManager::DatabaseManager(const QString &connectionName)
    : m_connectionName(connectionName)
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::open(const QString &dbPath, QString *errorOut)
{
    close();

    QFileInfo fi(dbPath);
    if (!fi.dir().exists()) {
        fi.dir().mkpath(QStringLiteral("."));
    }

    QSqlDatabase db = QSqlDatabase::contains(m_connectionName)
                          ? QSqlDatabase::database(m_connectionName)
                          : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(dbPath);
    if (!db.open()) {
        if (errorOut) *errorOut = db.lastError().text();
        return false;
    }

    m_dbPath = dbPath;

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    pragma.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    pragma.exec(QStringLiteral("PRAGMA busy_timeout=3000;"));

    return initSchema(errorOut);
}

void DatabaseManager::close()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool DatabaseManager::isOpen() const
{
    if (!QSqlDatabase::contains(m_connectionName)) {
        return false;
    }
    return QSqlDatabase::database(m_connectionName, false).isOpen();
}

bool DatabaseManager::initSchema(QString *errorOut)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);

    const QStringList statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS devices ("
            "  device_id TEXT PRIMARY KEY,"
            "  name TEXT NOT NULL,"
            "  room TEXT NOT NULL,"
            "  device_type TEXT NOT NULL,"
            "  capabilities_json TEXT,"
            "  state_json TEXT,"
            "  last_seen_ms INTEGER DEFAULT 0,"
            "  runtime_hours REAL DEFAULT 0.0,"
            "  energy_kwh REAL DEFAULT 0.0"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS telemetry_history ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  device_id TEXT NOT NULL,"
            "  room TEXT NOT NULL,"
            "  timestamp_ms INTEGER NOT NULL,"
            "  temperature REAL,"
            "  humidity REAL,"
            "  illuminance REAL,"
            "  power_w REAL,"
            "  voltage_v REAL,"
            "  current_a REAL,"
            "  soil_moisture REAL,"
            "  water_level REAL,"
            "  pet_food_level REAL,"
            "  raw_json TEXT"
            ");"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_telemetry_room_time ON telemetry_history(room, timestamp_ms);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_telemetry_dev_time ON telemetry_history(device_id, timestamp_ms);"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS alerts ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  device_id TEXT,"
            "  device_name TEXT,"
            "  room TEXT,"
            "  level TEXT NOT NULL,"
            "  status TEXT NOT NULL,"
            "  category TEXT,"
            "  title TEXT NOT NULL,"
            "  message TEXT,"
            "  remark TEXT,"
            "  created_at_ms INTEGER NOT NULL,"
            "  updated_at_ms INTEGER NOT NULL"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS command_logs ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  seq INTEGER NOT NULL,"
            "  device_id TEXT NOT NULL,"
            "  command TEXT NOT NULL,"
            "  params_json TEXT,"
            "  status TEXT NOT NULL,"
            "  error_msg TEXT,"
            "  sent_at_ms INTEGER NOT NULL,"
            "  ack_at_ms INTEGER DEFAULT 0"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS scenes ("
            "  scene_id TEXT PRIMARY KEY,"
            "  name TEXT NOT NULL,"
            "  description TEXT,"
            "  built_in INTEGER DEFAULT 0,"
            "  actions_json TEXT NOT NULL"
            ");"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS automation_rules ("
            "  rule_id TEXT PRIMARY KEY,"
            "  name TEXT NOT NULL,"
            "  enabled INTEGER DEFAULT 1,"
            "  trigger_type TEXT NOT NULL,"
            "  room TEXT,"
            "  source_device_id TEXT,"
            "  metric TEXT,"
            "  op TEXT,"
            "  threshold REAL DEFAULT 0.0,"
            "  schedule_time TEXT,"
            "  cooldown_sec INTEGER DEFAULT 30,"
            "  target_device_id TEXT,"
            "  target_command TEXT,"
            "  target_params_json TEXT"
            ");")
    };

    for (const auto &sql : statements) {
        if (!q.exec(sql)) {
            if (errorOut) *errorOut = q.lastError().text();
            return false;
        }
    }
    // Migrate legacy dining-room pet feeder record and overly-frequent irrigation rule on existing DBs
    q.exec(QStringLiteral("DELETE FROM devices WHERE device_id = 'pet_dining_01' AND room = '餐厅';"));
    q.exec(QStringLiteral(
        "UPDATE automation_rules "
        "SET name = '阳台盆栽每日定时灌溉（一天一次）', trigger_type = 'schedule', "
        "    schedule_time = '08:00', cooldown_sec = 86400 "
        "WHERE rule_id = 'rule_plant_dry' AND cooldown_sec <= 60;"));
    return true;
}

bool DatabaseManager::upsertDevice(const DeviceInfo &device)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO devices (device_id, name, room, device_type, capabilities_json, state_json, last_seen_ms, runtime_hours, energy_kwh) "
        "VALUES (:id, :name, :room, :type, :caps, :state, :seen, :rt, :kwh) "
        "ON CONFLICT(device_id) DO UPDATE SET "
        "  name=excluded.name, room=excluded.room, device_type=excluded.device_type, "
        "  capabilities_json=excluded.capabilities_json, state_json=excluded.state_json, "
        "  last_seen_ms=excluded.last_seen_ms, runtime_hours=excluded.runtime_hours, energy_kwh=excluded.energy_kwh;"));

    QJsonArray caps;
    for (const auto &c : device.capabilities) caps.append(c);

    q.bindValue(QStringLiteral(":id"), device.deviceId);
    q.bindValue(QStringLiteral(":name"), device.name);
    q.bindValue(QStringLiteral(":room"), device.room);
    q.bindValue(QStringLiteral(":type"), deviceTypeToKey(device.type));
    q.bindValue(QStringLiteral(":caps"), QString::fromUtf8(QJsonDocument(caps).toJson(QJsonDocument::Compact)));
    q.bindValue(QStringLiteral(":state"), QString::fromUtf8(QJsonDocument(device.state).toJson(QJsonDocument::Compact)));
    q.bindValue(QStringLiteral(":seen"), device.lastSeenMs);
    q.bindValue(QStringLiteral(":rt"), device.runtimeHours);
    q.bindValue(QStringLiteral(":kwh"), device.energyKwh);
    return q.exec();
}

QList<DeviceInfo> DatabaseManager::loadAllDevices()
{
    QList<DeviceInfo> list;
    if (!isOpen()) return list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (!q.exec(QStringLiteral("SELECT device_id, name, room, device_type, capabilities_json, state_json, last_seen_ms, runtime_hours, energy_kwh FROM devices ORDER BY room, device_id;"))) {
        return list;
    }
    while (q.next()) {
        DeviceInfo d;
        d.deviceId = q.value(0).toString();
        d.name = q.value(1).toString();
        d.room = q.value(2).toString();
        d.type = deviceTypeFromKey(q.value(3).toString());
        d.status = DeviceStatus::Offline;
        const QJsonArray capsArr = QJsonDocument::fromJson(q.value(4).toString().toUtf8()).array();
        for (const auto &v : capsArr) d.capabilities.append(v.toString());
        d.state = QJsonDocument::fromJson(q.value(5).toString().toUtf8()).object();
        d.lastSeenMs = q.value(6).toLongLong();
        d.runtimeHours = q.value(7).toDouble();
        d.energyKwh = q.value(8).toDouble();
        list.append(d);
    }
    return list;
}

bool DatabaseManager::insertTelemetry(const TelemetryRecord &record)
{
    return insertTelemetryBatch({record});
}

bool DatabaseManager::insertTelemetryBatch(const QList<TelemetryRecord> &records)
{
    if (!isOpen() || records.isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    db.transaction();
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO telemetry_history "
        "(device_id, room, timestamp_ms, temperature, humidity, illuminance, power_w, voltage_v, current_a, soil_moisture, water_level, pet_food_level, raw_json) "
        "VALUES (:dev, :room, :ts, :temp, :hum, :lux, :pw, :vv, :ca, :soil, :water, :pet, :raw);"));

    auto optDouble = [](double v) -> QVariant {
        return (v <= -900.0) ? QVariant() : QVariant(v);
    };

    for (const auto &r : records) {
        q.bindValue(QStringLiteral(":dev"), r.deviceId);
        q.bindValue(QStringLiteral(":room"), r.room);
        q.bindValue(QStringLiteral(":ts"), r.timestampMs);
        q.bindValue(QStringLiteral(":temp"), optDouble(r.temperature));
        q.bindValue(QStringLiteral(":hum"), optDouble(r.humidity));
        q.bindValue(QStringLiteral(":lux"), optDouble(r.illuminance));
        q.bindValue(QStringLiteral(":pw"), optDouble(r.powerW));
        q.bindValue(QStringLiteral(":vv"), optDouble(r.voltageV));
        q.bindValue(QStringLiteral(":ca"), optDouble(r.currentA));
        q.bindValue(QStringLiteral(":soil"), optDouble(r.soilMoisture));
        q.bindValue(QStringLiteral(":water"), optDouble(r.waterLevel));
        q.bindValue(QStringLiteral(":pet"), optDouble(r.petFoodLevel));
        q.bindValue(QStringLiteral(":raw"), QString::fromUtf8(QJsonDocument(r.rawPayload).toJson(QJsonDocument::Compact)));
        if (!q.exec()) {
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QList<TelemetryRecord> DatabaseManager::queryTelemetry(const QString &roomFilter,
                                                       const QString &deviceIdFilter,
                                                       qint64 startMs,
                                                       qint64 endMs,
                                                       int limit)
{
    QList<TelemetryRecord> result;
    if (!isOpen()) return result;

    QString sql = QStringLiteral(
        "SELECT id, device_id, room, timestamp_ms, temperature, humidity, illuminance, "
        "power_w, voltage_v, current_a, soil_moisture, water_level, pet_food_level, raw_json "
        "FROM telemetry_history WHERE timestamp_ms >= :start AND timestamp_ms <= :end ");
    if (!roomFilter.isEmpty() && roomFilter != QStringLiteral("全部房间")) {
        sql += QStringLiteral("AND room = :room ");
    }
    if (!deviceIdFilter.isEmpty()) {
        sql += QStringLiteral("AND device_id = :dev ");
    }
    sql += QStringLiteral("ORDER BY timestamp_ms DESC LIMIT :lim;");

    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(sql);
    q.bindValue(QStringLiteral(":start"), startMs);
    q.bindValue(QStringLiteral(":end"), endMs);
    if (!roomFilter.isEmpty() && roomFilter != QStringLiteral("全部房间")) {
        q.bindValue(QStringLiteral(":room"), roomFilter);
    }
    if (!deviceIdFilter.isEmpty()) {
        q.bindValue(QStringLiteral(":dev"), deviceIdFilter);
    }
    q.bindValue(QStringLiteral(":lim"), limit);

    if (!q.exec()) return result;

    auto readOpt = [](const QVariant &v) -> double {
        return v.isNull() ? -999.0 : v.toDouble();
    };

    while (q.next()) {
        TelemetryRecord r;
        r.id = q.value(0).toLongLong();
        r.deviceId = q.value(1).toString();
        r.room = q.value(2).toString();
        r.timestampMs = q.value(3).toLongLong();
        r.temperature = readOpt(q.value(4));
        r.humidity = readOpt(q.value(5));
        r.illuminance = readOpt(q.value(6));
        r.powerW = readOpt(q.value(7));
        r.voltageV = readOpt(q.value(8));
        r.currentA = readOpt(q.value(9));
        r.soilMoisture = readOpt(q.value(10));
        r.waterLevel = readOpt(q.value(11));
        r.petFoodLevel = readOpt(q.value(12));
        r.rawPayload = QJsonDocument::fromJson(q.value(13).toString().toUtf8()).object();
        result.prepend(r); // Ascending by time for charts
    }
    return result;
}

QMap<QString, double> DatabaseManager::queryRoomAveragePower(qint64 startMs, qint64 endMs)
{
    QMap<QString, double> map;
    if (!isOpen()) return map;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT room, AVG(power_w) FROM telemetry_history "
        "WHERE power_w IS NOT NULL AND timestamp_ms >= :start AND timestamp_ms <= :end "
        "GROUP BY room ORDER BY AVG(power_w) DESC;"));
    q.bindValue(QStringLiteral(":start"), startMs);
    q.bindValue(QStringLiteral(":end"), endMs);
    if (q.exec()) {
        while (q.next()) {
            map.insert(q.value(0).toString(), q.value(1).toDouble());
        }
    }
    return map;
}

qint64 DatabaseManager::insertAlert(const AlertRecord &alert)
{
    if (!isOpen()) return -1;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO alerts (device_id, device_name, room, level, status, category, title, message, remark, created_at_ms, updated_at_ms) "
        "VALUES (:dev, :dname, :room, :lvl, :st, :cat, :title, :msg, :rem, :c, :u);"));
    q.bindValue(QStringLiteral(":dev"), alert.deviceId);
    q.bindValue(QStringLiteral(":dname"), alert.deviceName);
    q.bindValue(QStringLiteral(":room"), alert.room);
    q.bindValue(QStringLiteral(":lvl"), alertLevelToKey(alert.level));
    q.bindValue(QStringLiteral(":st"), alertStatusToKey(alert.status));
    q.bindValue(QStringLiteral(":cat"), alert.category);
    q.bindValue(QStringLiteral(":title"), alert.title);
    q.bindValue(QStringLiteral(":msg"), alert.message);
    q.bindValue(QStringLiteral(":rem"), alert.remark);
    q.bindValue(QStringLiteral(":c"), alert.createdAtMs);
    q.bindValue(QStringLiteral(":u"), alert.updatedAtMs);
    if (!q.exec()) return -1;
    return q.lastInsertId().toLongLong();
}

bool DatabaseManager::updateAlertStatus(qint64 alertId, AlertStatus status, const QString &remark)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("UPDATE alerts SET status = :st, remark = :rem, updated_at_ms = :u WHERE id = :id;"));
    q.bindValue(QStringLiteral(":st"), alertStatusToKey(status));
    q.bindValue(QStringLiteral(":rem"), remark);
    q.bindValue(QStringLiteral(":u"), QDateTime::currentMSecsSinceEpoch());
    q.bindValue(QStringLiteral(":id"), alertId);
    return q.exec();
}

int DatabaseManager::closeAllOpenAlerts(const QString &remark)
{
    if (!isOpen()) return 0;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "UPDATE alerts SET status = 'closed', remark = CASE WHEN remark IS NULL OR remark = '' THEN :rem ELSE remark END, "
        "updated_at_ms = :u WHERE status != 'closed';"));
    q.bindValue(QStringLiteral(":rem"), remark);
    q.bindValue(QStringLiteral(":u"), QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) return 0;
    return q.numRowsAffected();
}

QList<AlertRecord> DatabaseManager::loadAlerts(int limit)
{
    QList<AlertRecord> list;
    if (!isOpen()) return list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT id, device_id, device_name, room, level, status, category, title, message, remark, created_at_ms, updated_at_ms "
        "FROM alerts ORDER BY created_at_ms DESC LIMIT :lim;"));
    q.bindValue(QStringLiteral(":lim"), limit);
    if (q.exec()) {
        while (q.next()) {
            AlertRecord a;
            a.id = q.value(0).toLongLong();
            a.deviceId = q.value(1).toString();
            a.deviceName = q.value(2).toString();
            a.room = q.value(3).toString();
            a.level = alertLevelFromKey(q.value(4).toString());
            a.status = alertStatusFromKey(q.value(5).toString());
            a.category = q.value(6).toString();
            a.title = q.value(7).toString();
            a.message = q.value(8).toString();
            a.remark = q.value(9).toString();
            a.createdAtMs = q.value(10).toLongLong();
            a.updatedAtMs = q.value(11).toLongLong();
            list.append(a);
        }
    }
    return list;
}

qint64 DatabaseManager::insertCommandLog(const CommandLogRecord &log)
{
    if (!isOpen()) return -1;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO command_logs (seq, device_id, command, params_json, status, error_msg, sent_at_ms, ack_at_ms) "
        "VALUES (:seq, :dev, :cmd, :params, :st, :err, :sent, :ack);"));
    q.bindValue(QStringLiteral(":seq"), log.seq);
    q.bindValue(QStringLiteral(":dev"), log.deviceId);
    q.bindValue(QStringLiteral(":cmd"), log.command);
    q.bindValue(QStringLiteral(":params"), QString::fromUtf8(QJsonDocument(log.params).toJson(QJsonDocument::Compact)));
    q.bindValue(QStringLiteral(":st"), log.status);
    q.bindValue(QStringLiteral(":err"), log.errorMsg);
    q.bindValue(QStringLiteral(":sent"), log.sentAtMs);
    q.bindValue(QStringLiteral(":ack"), log.ackAtMs);
    if (!q.exec()) return -1;
    return q.lastInsertId().toLongLong();
}

bool DatabaseManager::updateCommandLogAck(qint64 seq, const QString &status, const QString &errorMsg, qint64 ackAtMs)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("UPDATE command_logs SET status = :st, error_msg = :err, ack_at_ms = :ack WHERE seq = :seq;"));
    q.bindValue(QStringLiteral(":st"), status);
    q.bindValue(QStringLiteral(":err"), errorMsg);
    q.bindValue(QStringLiteral(":ack"), ackAtMs);
    q.bindValue(QStringLiteral(":seq"), seq);
    return q.exec();
}

QList<CommandLogRecord> DatabaseManager::loadRecentCommandLogs(int limit)
{
    QList<CommandLogRecord> list;
    if (!isOpen()) return list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "SELECT id, seq, device_id, command, params_json, status, error_msg, sent_at_ms, ack_at_ms "
        "FROM command_logs ORDER BY sent_at_ms DESC LIMIT :lim;"));
    q.bindValue(QStringLiteral(":lim"), limit);
    if (q.exec()) {
        while (q.next()) {
            CommandLogRecord c;
            c.id = q.value(0).toLongLong();
            c.seq = q.value(1).toLongLong();
            c.deviceId = q.value(2).toString();
            c.command = q.value(3).toString();
            c.params = QJsonDocument::fromJson(q.value(4).toString().toUtf8()).object();
            c.status = q.value(5).toString();
            c.errorMsg = q.value(6).toString();
            c.sentAtMs = q.value(7).toLongLong();
            c.ackAtMs = q.value(8).toLongLong();
            list.append(c);
        }
    }
    return list;
}

bool DatabaseManager::upsertScene(const SceneConfig &scene)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO scenes (scene_id, name, description, built_in, actions_json) "
        "VALUES (:id, :name, :desc, :bi, :acts) "
        "ON CONFLICT(scene_id) DO UPDATE SET name=excluded.name, description=excluded.description, actions_json=excluded.actions_json;"));
    q.bindValue(QStringLiteral(":id"), scene.sceneId);
    q.bindValue(QStringLiteral(":name"), scene.name);
    q.bindValue(QStringLiteral(":desc"), scene.description);
    q.bindValue(QStringLiteral(":bi"), scene.builtIn ? 1 : 0);
    q.bindValue(QStringLiteral(":acts"), QString::fromUtf8(QJsonDocument(scene.actionsToJson()).toJson(QJsonDocument::Compact)));
    return q.exec();
}

bool DatabaseManager::deleteScene(const QString &sceneId)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("DELETE FROM scenes WHERE scene_id = :id;"));
    q.bindValue(QStringLiteral(":id"), sceneId);
    return q.exec();
}

QList<SceneConfig> DatabaseManager::loadAllScenes()
{
    QList<SceneConfig> list;
    if (!isOpen()) return list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (q.exec(QStringLiteral("SELECT scene_id, name, description, built_in, actions_json FROM scenes ORDER BY built_in DESC, scene_id;"))) {
        while (q.next()) {
            SceneConfig s;
            s.sceneId = q.value(0).toString();
            s.name = q.value(1).toString();
            s.description = q.value(2).toString();
            s.builtIn = q.value(3).toInt() != 0;
            s.actions = SceneConfig::actionsFromJson(QJsonDocument::fromJson(q.value(4).toString().toUtf8()).array());
            list.append(s);
        }
    }
    return list;
}

void DatabaseManager::ensureDefaultScenes()
{
    if (!loadAllScenes().isEmpty()) return;

    SceneConfig home;
    home.sceneId = QStringLiteral("scene_home");
    home.name = QStringLiteral("回家模式");
    home.description = QStringLiteral("打开客厅主灯(80%)、拉开客厅窗帘(80%)、客厅空调设为25℃");
    home.builtIn = true;
    home.actions = {
        {QStringLiteral("light_living_01"), QStringLiteral("set_light"), QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 80}}},
        {QStringLiteral("curtain_living_01"), QStringLiteral("set_position"), QJsonObject{{QStringLiteral("position"), 80}}},
        {QStringLiteral("ac_living_01"), QStringLiteral("set_ac"), QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("target_temp"), 25.0}, {QStringLiteral("mode"), QStringLiteral("cool")}}}
    };
    upsertScene(home);

    SceneConfig away;
    away.sceneId = QStringLiteral("scene_away");
    away.name = QStringLiteral("离家模式");
    away.description = QStringLiteral("关闭所有灯光与空调、拉合窗帘，保障离家节能与安全");
    away.builtIn = true;
    away.actions = {
        {QStringLiteral("light_living_01"), QStringLiteral("set_light"), QJsonObject{{QStringLiteral("power"), false}, {QStringLiteral("brightness"), 0}}},
        {QStringLiteral("light_bedroom_01"), QStringLiteral("set_light"), QJsonObject{{QStringLiteral("power"), false}, {QStringLiteral("brightness"), 0}}},
        {QStringLiteral("curtain_living_01"), QStringLiteral("set_position"), QJsonObject{{QStringLiteral("position"), 0}}},
        {QStringLiteral("ac_living_01"), QStringLiteral("set_ac"), QJsonObject{{QStringLiteral("power"), false}}}
    };
    upsertScene(away);

    SceneConfig sleep;
    sleep.sceneId = QStringLiteral("scene_sleep");
    sleep.name = QStringLiteral("睡眠模式");
    sleep.description = QStringLiteral("关闭客厅主灯、卧室灯光调至15%夜灯、拉合窗帘、空调设26℃静音");
    sleep.builtIn = true;
    sleep.actions = {
        {QStringLiteral("light_living_01"), QStringLiteral("set_light"), QJsonObject{{QStringLiteral("power"), false}, {QStringLiteral("brightness"), 0}}},
        {QStringLiteral("light_bedroom_01"), QStringLiteral("set_light"), QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 15}}},
        {QStringLiteral("curtain_living_01"), QStringLiteral("set_position"), QJsonObject{{QStringLiteral("position"), 0}}},
        {QStringLiteral("ac_living_01"), QStringLiteral("set_ac"), QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("target_temp"), 26.0}, {QStringLiteral("mode"), QStringLiteral("sleep")}}}
    };
    upsertScene(sleep);

    SceneConfig eco;
    eco.sceneId = QStringLiteral("scene_eco");
    eco.name = QStringLiteral("节能模式");
    eco.description = QStringLiteral("灯光调至40%并开启窗帘利用自然光，关闭高功率空调");
    eco.builtIn = true;
    eco.actions = {
        {QStringLiteral("light_living_01"), QStringLiteral("set_light"), QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 40}}},
        {QStringLiteral("curtain_living_01"), QStringLiteral("set_position"), QJsonObject{{QStringLiteral("position"), 100}}},
        {QStringLiteral("ac_living_01"), QStringLiteral("set_ac"), QJsonObject{{QStringLiteral("power"), false}}}
    };
    upsertScene(eco);
}

bool DatabaseManager::upsertRule(const AutomationRule &rule)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral(
        "INSERT INTO automation_rules "
        "(rule_id, name, enabled, trigger_type, room, source_device_id, metric, op, threshold, schedule_time, cooldown_sec, target_device_id, target_command, target_params_json) "
        "VALUES (:id, :name, :en, :tt, :room, :src, :met, :op, :thr, :st, :cd, :tdev, :tcmd, :tpar) "
        "ON CONFLICT(rule_id) DO UPDATE SET "
        "  name=excluded.name, enabled=excluded.enabled, trigger_type=excluded.trigger_type, room=excluded.room, "
        "  source_device_id=excluded.source_device_id, metric=excluded.metric, op=excluded.op, threshold=excluded.threshold, "
        "  schedule_time=excluded.schedule_time, cooldown_sec=excluded.cooldown_sec, target_device_id=excluded.target_device_id, "
        "  target_command=excluded.target_command, target_params_json=excluded.target_params_json;"));
    q.bindValue(QStringLiteral(":id"), rule.ruleId);
    q.bindValue(QStringLiteral(":name"), rule.name);
    q.bindValue(QStringLiteral(":en"), rule.enabled ? 1 : 0);
    q.bindValue(QStringLiteral(":tt"), rule.triggerType);
    q.bindValue(QStringLiteral(":room"), rule.room);
    q.bindValue(QStringLiteral(":src"), rule.sourceDeviceId);
    q.bindValue(QStringLiteral(":met"), rule.metric);
    q.bindValue(QStringLiteral(":op"), rule.op);
    q.bindValue(QStringLiteral(":thr"), rule.threshold);
    q.bindValue(QStringLiteral(":st"), rule.scheduleTime);
    q.bindValue(QStringLiteral(":cd"), rule.cooldownSec);
    q.bindValue(QStringLiteral(":tdev"), rule.targetDeviceId);
    q.bindValue(QStringLiteral(":tcmd"), rule.targetCommand);
    q.bindValue(QStringLiteral(":tpar"), QString::fromUtf8(QJsonDocument(rule.targetParams).toJson(QJsonDocument::Compact)));
    return q.exec();
}

bool DatabaseManager::deleteRule(const QString &ruleId)
{
    if (!isOpen()) return false;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    q.prepare(QStringLiteral("DELETE FROM automation_rules WHERE rule_id = :id;"));
    q.bindValue(QStringLiteral(":id"), ruleId);
    return q.exec();
}

QList<AutomationRule> DatabaseManager::loadAllRules()
{
    QList<AutomationRule> list;
    if (!isOpen()) return list;
    QSqlQuery q(QSqlDatabase::database(m_connectionName));
    if (q.exec(QStringLiteral(
            "SELECT rule_id, name, enabled, trigger_type, room, source_device_id, metric, op, threshold, "
            "schedule_time, cooldown_sec, target_device_id, target_command, target_params_json "
            "FROM automation_rules ORDER BY rule_id;"))) {
        while (q.next()) {
            AutomationRule r;
            r.ruleId = q.value(0).toString();
            r.name = q.value(1).toString();
            r.enabled = q.value(2).toInt() != 0;
            r.triggerType = q.value(3).toString();
            r.room = q.value(4).toString();
            r.sourceDeviceId = q.value(5).toString();
            r.metric = q.value(6).toString();
            r.op = q.value(7).toString();
            r.threshold = q.value(8).toDouble();
            r.scheduleTime = q.value(9).toString();
            r.cooldownSec = q.value(10).toInt();
            r.targetDeviceId = q.value(11).toString();
            r.targetCommand = q.value(12).toString();
            r.targetParams = QJsonDocument::fromJson(q.value(13).toString().toUtf8()).object();
            list.append(r);
        }
    }
    return list;
}

void DatabaseManager::ensureDefaultRules()
{
    if (!loadAllRules().isEmpty()) return;

    AutomationRule highTemp;
    highTemp.ruleId = QStringLiteral("rule_temp_high");
    highTemp.name = QStringLiteral("客厅高温自动制冷");
    highTemp.enabled = true;
    highTemp.triggerType = QStringLiteral("threshold");
    highTemp.room = QStringLiteral("客厅");
    highTemp.metric = QStringLiteral("temperature");
    highTemp.op = QStringLiteral(">");
    highTemp.threshold = 28.0;
    highTemp.cooldownSec = 20;
    highTemp.targetDeviceId = QStringLiteral("ac_living_01");
    highTemp.targetCommand = QStringLiteral("set_ac");
    highTemp.targetParams = QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("target_temp"), 24.0}, {QStringLiteral("mode"), QStringLiteral("cool")}};
    upsertRule(highTemp);

    AutomationRule lowLux;
    lowLux.ruleId = QStringLiteral("rule_lux_low");
    lowLux.name = QStringLiteral("客厅暗光自动补光");
    lowLux.enabled = true;
    lowLux.triggerType = QStringLiteral("threshold");
    lowLux.room = QStringLiteral("客厅");
    lowLux.metric = QStringLiteral("illuminance");
    lowLux.op = QStringLiteral("<");
    lowLux.threshold = 180.0;
    lowLux.cooldownSec = 20;
    lowLux.targetDeviceId = QStringLiteral("light_living_01");
    lowLux.targetCommand = QStringLiteral("set_light");
    lowLux.targetParams = QJsonObject{{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 70}};
    upsertRule(lowLux);

    AutomationRule highLuxCurtain;
    highLuxCurtain.ruleId = QStringLiteral("rule_lux_curtain");
    highLuxCurtain.name = QStringLiteral("强光自动遮阳拉合窗帘");
    highLuxCurtain.enabled = true;
    highLuxCurtain.triggerType = QStringLiteral("threshold");
    highLuxCurtain.room = QStringLiteral("客厅");
    highLuxCurtain.metric = QStringLiteral("illuminance");
    highLuxCurtain.op = QStringLiteral(">");
    highLuxCurtain.threshold = 750.0;
    highLuxCurtain.cooldownSec = 25;
    highLuxCurtain.targetDeviceId = QStringLiteral("curtain_living_01");
    highLuxCurtain.targetCommand = QStringLiteral("set_position");
    highLuxCurtain.targetParams = QJsonObject{{QStringLiteral("position"), 20}, {QStringLiteral("source"), QStringLiteral("auto")}};
    upsertRule(highLuxCurtain);

    AutomationRule dailyIrrigation;
    dailyIrrigation.ruleId = QStringLiteral("rule_plant_dry");
    dailyIrrigation.name = QStringLiteral("阳台盆栽每日定时灌溉（一天一次）");
    dailyIrrigation.enabled = true;
    dailyIrrigation.triggerType = QStringLiteral("schedule");
    dailyIrrigation.room = QStringLiteral("阳台");
    dailyIrrigation.scheduleTime = QStringLiteral("08:00");
    dailyIrrigation.cooldownSec = 86400;
    dailyIrrigation.targetDeviceId = QStringLiteral("plant_balcony_01");
    dailyIrrigation.targetCommand = QStringLiteral("irrigate");
    dailyIrrigation.targetParams = QJsonObject{{QStringLiteral("pump_on"), true}, {QStringLiteral("duration_sec"), 5}};
    upsertRule(dailyIrrigation);
}

bool DatabaseManager::exportTelemetryCsv(const QString &filePath,
                                         const QString &roomFilter,
                                         qint64 startMs,
                                         qint64 endMs,
                                         QString *errorOut)
{
    const auto rows = queryTelemetry(roomFilter, QString(), startMs, endMs, 5000);
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorOut) *errorOut = f.errorString();
        return false;
    }

    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    // Write UTF-8 BOM for clean Excel opening on Windows
    out << QChar(0xFEFF);
    out << "timestamp,device_id,room,temperature_C,humidity_pct,illuminance_lx,power_W,voltage_V,current_A,soil_moisture_pct,water_level_pct,pet_food_pct\n";

    auto fmt = [](double v) -> QString {
        return (v <= -900.0) ? QString() : QString::number(v, 'f', 2);
    };

    for (const auto &r : rows) {
        out << QDateTime::fromMSecsSinceEpoch(r.timestampMs).toString(Qt::ISODate) << ','
            << r.deviceId << ','
            << r.room << ','
            << fmt(r.temperature) << ','
            << fmt(r.humidity) << ','
            << fmt(r.illuminance) << ','
            << fmt(r.powerW) << ','
            << fmt(r.voltageV) << ','
            << fmt(r.currentA) << ','
            << fmt(r.soilMoisture) << ','
            << fmt(r.waterLevel) << ','
            << fmt(r.petFoodLevel) << '\n';
    }
    return true;
}

bool DatabaseManager::exportTelemetryJson(const QString &filePath,
                                          const QString &roomFilter,
                                          qint64 startMs,
                                          qint64 endMs,
                                          QString *errorOut)
{
    const auto rows = queryTelemetry(roomFilter, QString(), startMs, endMs, 5000);
    QJsonArray arr;
    for (const auto &r : rows) {
        QJsonObject obj;
        obj.insert(QStringLiteral("timestamp"), QDateTime::fromMSecsSinceEpoch(r.timestampMs).toString(Qt::ISODate));
        obj.insert(QStringLiteral("device_id"), r.deviceId);
        obj.insert(QStringLiteral("room"), r.room);
        obj.insert(QStringLiteral("payload"), r.rawPayload);
        arr.append(obj);
    }

    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorOut) *errorOut = f.errorString();
        return false;
    }
    f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    return true;
}

} // namespace SmartHome
