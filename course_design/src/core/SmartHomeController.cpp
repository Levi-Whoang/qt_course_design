#include "core/SmartHomeController.h"

#include <QDateTime>
#include <QJsonArray>
#include <QSet>

namespace SmartHome {

SmartHomeController::SmartHomeController(QObject *parent)
    : QObject(parent)
    , m_db(QStringLiteral("smarthome_ctrl_main"))
{
    connect(&m_commServer, &TcpCommServer::messageReceived, this, &SmartHomeController::onMessageReceived);
    connect(&m_commServer, &TcpCommServer::deviceOfflineDetected, this, &SmartHomeController::onDeviceOfflineDetected);
    connect(&m_commServer, &TcpCommServer::commandResult, this, &SmartHomeController::onCommandResult);
    connect(&m_commServer, &TcpCommServer::commLogRecorded, this, &SmartHomeController::commLogAdded);
    connect(&m_commServer, &TcpCommServer::statsUpdated, this, &SmartHomeController::commStatsChanged);

    m_scheduleTimer.setInterval(15000);
    connect(&m_scheduleTimer, &QTimer::timeout, this, &SmartHomeController::onScheduleTick);
}

SmartHomeController::~SmartHomeController()
{
    shutdown();
}

bool SmartHomeController::initialize(const QString &dbPath, quint16 tcpPort, QString *errorOut)
{
    if (!m_db.open(dbPath, errorOut)) {
        return false;
    }

    m_db.ensureDefaultScenes();
    m_db.ensureDefaultRules();

    m_devices.clear();
    for (const auto &d : m_db.loadAllDevices()) {
        m_devices.insert(d.deviceId, d);
    }
    m_alerts = m_db.loadAlerts(200);
    m_scenes = m_db.loadAllScenes();
    m_rules = m_db.loadAllRules();

    emit devicesChanged();
    emit alertsChanged();
    emit scenesChanged();
    emit rulesChanged();

    if (!m_commServer.start(tcpPort, errorOut)) {
        return false;
    }

    m_scheduleTimer.start();
    return true;
}

void SmartHomeController::shutdown()
{
    m_scheduleTimer.stop();
    m_commServer.stop();
    m_db.close();
}

void SmartHomeController::attachAsyncStorage(AsyncStorageWorker *worker)
{
    m_asyncStorage = worker;
}

QList<DeviceInfo> SmartHomeController::allDevices() const
{
    QList<DeviceInfo> list = m_devices.values();
    std::sort(list.begin(), list.end(), [](const DeviceInfo &a, const DeviceInfo &b) {
        if (a.room != b.room) return a.room < b.room;
        return a.deviceId < b.deviceId;
    });
    return list;
}

DeviceInfo SmartHomeController::deviceById(const QString &deviceId) const
{
    return m_devices.value(deviceId);
}

QStringList SmartHomeController::allRooms() const
{
    QSet<QString> rooms;
    for (const auto &d : m_devices) {
        if (!d.room.isEmpty()) rooms.insert(d.room);
    }
    QStringList list = rooms.values();
    list.sort();
    return list;
}

qint64 SmartHomeController::sendDeviceCommand(const QString &deviceId,
                                              const QString &command,
                                              const QJsonObject &params,
                                              int maxRetries)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    // Respect manual priority on curtain control
    if (command == QStringLiteral("set_position")
        && params.value(QStringLiteral("source")).toString() == QStringLiteral("manual")) {
        m_manualCurtainOverrideUntilMs.insert(deviceId, nowMs + m_manualCurtainPrioritySec * 1000LL);
    }

    const qint64 seq = m_commServer.sendCommand(deviceId, command, params, maxRetries);

    CommandLogRecord log;
    log.seq = seq;
    log.deviceId = deviceId;
    log.command = command;
    log.params = params;
    log.status = QStringLiteral("pending");
    log.sentAtMs = nowMs;
    m_db.insertCommandLog(log);

    emit commandFeedback(seq, deviceId, QStringLiteral("pending"),
                         QStringLiteral("已下发命令 %1 (seq=%2)，等待设备应答...").arg(command).arg(seq));
    return seq;
}

bool SmartHomeController::saveScene(const SceneConfig &scene)
{
    if (!m_db.upsertScene(scene)) return false;
    m_scenes = m_db.loadAllScenes();
    emit scenesChanged();
    return true;
}

bool SmartHomeController::deleteScene(const QString &sceneId)
{
    if (!m_db.deleteScene(sceneId)) return false;
    m_scenes = m_db.loadAllScenes();
    emit scenesChanged();
    return true;
}

void SmartHomeController::executeScene(const QString &sceneId)
{
    const SceneConfig *found = nullptr;
    for (const auto &s : std::as_const(m_scenes)) {
        if (s.sceneId == sceneId) {
            found = &s;
            break;
        }
    }
    if (!found || found->actions.isEmpty()) {
        emit sceneExecutionUpdated(sceneId, QStringLiteral("场景不存在或未配置动作"), true);
        return;
    }

    SceneExecutionReceipt receipt;
    receipt.sceneId = found->sceneId;
    receipt.sceneName = found->name;
    receipt.totalCount = found->actions.size();

    for (const auto &action : found->actions) {
        const qint64 seq = sendDeviceCommand(action.deviceId, action.command, action.params, 1);
        receipt.seqToDevice.insert(seq, action.deviceId);
        m_seqToSceneId.insert(seq, found->sceneId);
    }

    m_activeSceneReceipts.insert(found->sceneId, receipt);
    emit sceneExecutionUpdated(
        found->name,
        QStringLiteral("正在执行场景【%1】，已下发 %2 条设备指令...").arg(found->name).arg(receipt.totalCount),
        false);
}

bool SmartHomeController::saveRule(const AutomationRule &rule)
{
    if (!m_db.upsertRule(rule)) return false;
    m_rules = m_db.loadAllRules();
    emit rulesChanged();
    return true;
}

bool SmartHomeController::deleteRule(const QString &ruleId)
{
    if (!m_db.deleteRule(ruleId)) return false;
    m_rules = m_db.loadAllRules();
    emit rulesChanged();
    return true;
}

void SmartHomeController::setRuleEnabled(const QString &ruleId, bool enabled)
{
    for (auto &r : m_rules) {
        if (r.ruleId == ruleId) {
            r.enabled = enabled;
            m_db.upsertRule(r);
            emit rulesChanged();
            return;
        }
    }
}

void SmartHomeController::setSecurityArmed(bool armed)
{
    if (m_securityArmed == armed) return;
    m_securityArmed = armed;
    emit securityStateChanged(armed);
    raiseAlert(QStringLiteral("system_security"), QStringLiteral("家居安防系统"), QStringLiteral("全屋"),
               AlertLevel::Info, QStringLiteral("security"),
               armed ? QStringLiteral("全屋安防已布防") : QStringLiteral("全屋安防已撤防"),
               armed ? QStringLiteral("门磁与人体感应入侵监控已开启") : QStringLiteral("安防入侵告警已暂停"));
}

int SmartHomeController::activeAlertCount() const
{
    int count = 0;
    for (const auto &a : m_alerts) {
        if (a.status == AlertStatus::Active) ++count;
    }
    return count;
}

bool SmartHomeController::updateAlert(qint64 alertId, AlertStatus status, const QString &remark)
{
    if (!m_db.updateAlertStatus(alertId, status, remark)) return false;
    for (auto &a : m_alerts) {
        if (a.id == alertId) {
            a.status = status;
            a.remark = remark;
            a.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
            break;
        }
    }
    emit alertsChanged();
    return true;
}

int SmartHomeController::resolveAllAlerts(const QString &remark)
{
    const int affected = m_db.closeAllOpenAlerts(remark);
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    int memUpdated = 0;
    for (auto &a : m_alerts) {
        if (a.status != AlertStatus::Closed) {
            a.status = AlertStatus::Closed;
            if (a.remark.isEmpty()) a.remark = remark;
            a.updatedAtMs = nowMs;
            ++memUpdated;
        }
    }

    bool devChanged = false;
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        if (it.value().status == DeviceStatus::Alert) {
            it.value().status = DeviceStatus::Online;
            devChanged = true;
            emit deviceUpdated(it.value());
        }
    }
    if (devChanged) {
        emit devicesChanged();
    }
    emit alertsChanged();
    return qMax(affected, memUpdated);
}

double SmartHomeController::totalCurrentPowerW() const
{
    double sum = 0.0;
    for (const auto &d : m_devices) {
        if (d.status == DeviceStatus::Offline) continue;
        if (d.type == DeviceType::PowerMeter) {
            sum += d.state.value(QStringLiteral("power_w")).toDouble(0.0);
        }
    }
    return sum;
}

double SmartHomeController::averageTemperature() const
{
    double sum = 0.0;
    int cnt = 0;
    for (const auto &d : m_devices) {
        if (d.status == DeviceStatus::Offline) continue;
        if (d.type == DeviceType::EnvSensor && d.state.contains(QStringLiteral("temperature"))) {
            sum += d.state.value(QStringLiteral("temperature")).toDouble();
            ++cnt;
        }
    }
    return cnt > 0 ? sum / cnt : 0.0;
}

double SmartHomeController::averageHumidity() const
{
    double sum = 0.0;
    int cnt = 0;
    for (const auto &d : m_devices) {
        if (d.status == DeviceStatus::Offline) continue;
        if (d.type == DeviceType::EnvSensor && d.state.contains(QStringLiteral("humidity"))) {
            sum += d.state.value(QStringLiteral("humidity")).toDouble();
            ++cnt;
        }
    }
    return cnt > 0 ? sum / cnt : 0.0;
}

int SmartHomeController::onlineDeviceCount() const
{
    int cnt = 0;
    for (const auto &d : m_devices) {
        if (d.status != DeviceStatus::Offline) ++cnt;
    }
    return cnt;
}

void SmartHomeController::onMessageReceived(const ProtocolMessage &msg)
{
    if (msg.msgType == QStringLiteral("register")) {
        handleRegister(msg);
    } else if (msg.msgType == QStringLiteral("heartbeat")) {
        handleHeartbeat(msg);
    } else if (msg.msgType == QStringLiteral("telemetry")) {
        handleTelemetry(msg);
    } else if (msg.msgType == QStringLiteral("event")) {
        handleEvent(msg);
    }
}

void SmartHomeController::onDeviceOfflineDetected(const QString &deviceId, const QString &reason)
{
    if (!m_devices.contains(deviceId)) return;
    DeviceInfo &d = m_devices[deviceId];
    d.status = DeviceStatus::Offline;
    d.healthScore = qMax(20, d.healthScore - 25);
    m_db.upsertDevice(d);

    emit deviceUpdated(d);
    emit devicesChanged();

    raiseAlert(d.deviceId, d.name, d.room, AlertLevel::Warning, QStringLiteral("offline"),
               QStringLiteral("设备离线告警: %1").arg(d.name), reason);
}

void SmartHomeController::onCommandResult(qint64 seq,
                                          const QString &deviceId,
                                          const QString &status,
                                          const QString &errorMsg,
                                          const QJsonObject &currentState)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    m_db.updateCommandLogAck(seq, status, errorMsg, nowMs);

    if (m_devices.contains(deviceId) && !currentState.isEmpty()) {
        DeviceInfo &d = m_devices[deviceId];
        for (auto it = currentState.begin(); it != currentState.end(); ++it) {
            d.state.insert(it.key(), it.value());
        }
        if (status == QStringLiteral("busy") || d.state.value(QStringLiteral("motor_state")).toString() == QStringLiteral("moving")) {
            d.status = DeviceStatus::Busy;
        } else if (d.status != DeviceStatus::Offline) {
            d.status = DeviceStatus::Online;
        }
        d.lastSeenMs = nowMs;
        m_db.upsertDevice(d);
        emit deviceUpdated(d);
        emit devicesChanged();
    }

    QString humanMsg;
    if (status == QStringLiteral("ok")) {
        humanMsg = QStringLiteral("设备 %1 命令执行成功 (seq=%2)").arg(deviceId).arg(seq);
    } else if (status == QStringLiteral("busy")) {
        humanMsg = QStringLiteral("设备 %1 当前忙碌: %2 (seq=%3)").arg(deviceId, errorMsg).arg(seq);
    } else if (status == QStringLiteral("timeout")) {
        humanMsg = QStringLiteral("设备 %1 命令应答超时: %2 (seq=%3)").arg(deviceId, errorMsg).arg(seq);
        if (m_devices.contains(deviceId)) {
            m_devices[deviceId].healthScore = qMax(30, m_devices[deviceId].healthScore - 10);
            emit deviceUpdated(m_devices[deviceId]);
        }
    } else {
        humanMsg = QStringLiteral("设备 %1 命令失败 (%2): %3").arg(deviceId, status, errorMsg);
    }
    emit commandFeedback(seq, deviceId, status, humanMsg);

    // Track multi-device scene execution receipt
    if (m_seqToSceneId.contains(seq)) {
        const QString sceneId = m_seqToSceneId.take(seq);
        if (m_activeSceneReceipts.contains(sceneId)) {
            SceneExecutionReceipt &rec = m_activeSceneReceipts[sceneId];
            if (status == QStringLiteral("ok")) {
                ++rec.okCount;
                rec.details.append(QStringLiteral("%1: 成功").arg(deviceId));
            } else {
                ++rec.failCount;
                rec.details.append(QStringLiteral("%1: %2").arg(deviceId, status));
            }
            const bool done = (rec.okCount + rec.failCount) >= rec.totalCount;
            const QString summary = QStringLiteral("场景【%1】执行%2：%3/%4 成功，%5 失败（%6）")
                                        .arg(rec.sceneName,
                                             done ? QStringLiteral("完成") : QStringLiteral("中"))
                                        .arg(rec.okCount)
                                        .arg(rec.totalCount)
                                        .arg(rec.failCount)
                                        .arg(rec.details.join(QStringLiteral("; ")));
            emit sceneExecutionUpdated(rec.sceneName, summary, done);
            if (done) {
                m_activeSceneReceipts.remove(sceneId);
            }
        }
    }
}

void SmartHomeController::onScheduleTick()
{
    const QDateTime now = QDateTime::currentDateTime();
    const QString hhmm = now.toString(QStringLiteral("HH:mm"));
    if (hhmm == m_lastCheckedMinute) return;
    m_lastCheckedMinute = hhmm;

    const qint64 nowMs = now.toMSecsSinceEpoch();
    for (auto &rule : m_rules) {
        if (!rule.enabled || rule.triggerType != QStringLiteral("schedule")) continue;
        if (rule.lastTriggeredMs > 0 && (nowMs - rule.lastTriggeredMs) < qMax(60, rule.cooldownSec) * 1000LL) {
            continue;
        }
        if (rule.scheduleTime == hhmm) {
            rule.lastTriggeredMs = nowMs;
            sendDeviceCommand(rule.targetDeviceId, rule.targetCommand, rule.targetParams, 1);
            emit ruleTriggered(rule.name, QStringLiteral("定时任务 %1 触发 → %2").arg(hhmm, rule.targetDeviceId));
        }
    }
}

void SmartHomeController::handleRegister(const ProtocolMessage &msg)
{
    const QJsonObject &p = msg.payload;
    DeviceInfo d = m_devices.value(msg.deviceId);
    d.deviceId = msg.deviceId;
    d.name = p.value(QStringLiteral("name")).toString(d.name);
    d.room = p.value(QStringLiteral("room")).toString(d.room);
    d.type = deviceTypeFromKey(p.value(QStringLiteral("device_type")).toString());
    d.status = DeviceStatus::Online;
    d.lastSeenMs = QDateTime::currentMSecsSinceEpoch();
    d.healthScore = 100;

    d.capabilities.clear();
    const QJsonArray caps = p.value(QStringLiteral("capabilities")).toArray();
    for (const auto &v : caps) d.capabilities.append(v.toString());

    const QJsonObject initState = p.value(QStringLiteral("state")).toObject();
    for (auto it = initState.begin(); it != initState.end(); ++it) {
        d.state.insert(it.key(), it.value());
    }
    if (d.state.contains(QStringLiteral("runtime_hours"))) {
        d.runtimeHours = d.state.value(QStringLiteral("runtime_hours")).toDouble();
    }
    if (d.state.contains(QStringLiteral("energy_kwh"))) {
        d.energyKwh = d.state.value(QStringLiteral("energy_kwh")).toDouble();
    }

    m_devices.insert(d.deviceId, d);
    m_db.upsertDevice(d);
    emit deviceUpdated(d);
    emit devicesChanged();
}

void SmartHomeController::handleHeartbeat(const ProtocolMessage &msg)
{
    if (!m_devices.contains(msg.deviceId)) return;
    DeviceInfo &d = m_devices[msg.deviceId];
    d.lastSeenMs = QDateTime::currentMSecsSinceEpoch();
    d.rssi = msg.payload.value(QStringLiteral("rssi")).toInt(d.rssi);
    const QString st = msg.payload.value(QStringLiteral("status")).toString(QStringLiteral("online"));
    d.status = (st == QStringLiteral("busy")) ? DeviceStatus::Busy : DeviceStatus::Online;
    d.healthScore = qMin(100, d.healthScore + 5);
    emit deviceUpdated(d);
}

void SmartHomeController::handleTelemetry(const ProtocolMessage &msg)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    DeviceInfo d = m_devices.value(msg.deviceId);
    if (d.deviceId.isEmpty()) {
        d.deviceId = msg.deviceId;
        d.name = msg.deviceId;
        d.room = QStringLiteral("未分组");
    }

    const QJsonObject &p = msg.payload;
    for (auto it = p.begin(); it != p.end(); ++it) {
        d.state.insert(it.key(), it.value());
    }
    d.lastSeenMs = nowMs;
    if (d.state.value(QStringLiteral("motor_state")).toString() == QStringLiteral("moving")) {
        d.status = DeviceStatus::Busy;
    } else {
        d.status = DeviceStatus::Online;
    }
    if (p.contains(QStringLiteral("runtime_hours"))) {
        d.runtimeHours = p.value(QStringLiteral("runtime_hours")).toDouble();
    }
    if (p.contains(QStringLiteral("energy_kwh"))) {
        d.energyKwh = p.value(QStringLiteral("energy_kwh")).toDouble();
    }

    m_devices.insert(d.deviceId, d);

    TelemetryRecord rec;
    rec.deviceId = d.deviceId;
    rec.room = d.room;
    rec.timestampMs = msg.timestamp > 0 ? msg.timestamp : nowMs;
    rec.rawPayload = p;
    if (p.contains(QStringLiteral("temperature"))) rec.temperature = p.value(QStringLiteral("temperature")).toDouble();
    if (p.contains(QStringLiteral("humidity"))) rec.humidity = p.value(QStringLiteral("humidity")).toDouble();
    if (p.contains(QStringLiteral("illuminance"))) rec.illuminance = p.value(QStringLiteral("illuminance")).toDouble();
    if (p.contains(QStringLiteral("power_w"))) rec.powerW = p.value(QStringLiteral("power_w")).toDouble();
    if (p.contains(QStringLiteral("voltage_v"))) rec.voltageV = p.value(QStringLiteral("voltage_v")).toDouble();
    if (p.contains(QStringLiteral("current_a"))) rec.currentA = p.value(QStringLiteral("current_a")).toDouble();
    if (p.contains(QStringLiteral("soil_moisture"))) rec.soilMoisture = p.value(QStringLiteral("soil_moisture")).toDouble();
    if (p.contains(QStringLiteral("water_level"))) rec.waterLevel = p.value(QStringLiteral("water_level")).toDouble();
    if (p.contains(QStringLiteral("pet_food_level"))) rec.petFoodLevel = p.value(QStringLiteral("pet_food_level")).toDouble();

    // Check electrical overload safety alert
    if (d.type == DeviceType::PowerMeter && rec.powerW > m_overloadThresholdW) {
        d.status = DeviceStatus::Alert;
        m_devices.insert(d.deviceId, d);
        raiseAlert(d.deviceId, d.name, d.room, AlertLevel::Critical, QStringLiteral("overload"),
                   QStringLiteral("用电过载告警: %1").arg(d.room),
                   QStringLiteral("当前功率 %1 W 超过安全阈值 %2 W，请及时排查高功率电器")
                       .arg(rec.powerW, 0, 'f', 1).arg(m_overloadThresholdW, 0, 'f', 0));
    }

    // Specialized device threshold alerts (plant / water tank / pet feeder)
    if (d.type == DeviceType::PlantMonitor && rec.soilMoisture > -900.0 && rec.soilMoisture < 25.0) {
        raiseAlert(d.deviceId, d.name, d.room, AlertLevel::Warning, QStringLiteral("threshold"),
                   QStringLiteral("植物缺水提醒: %1").arg(d.name),
                   QStringLiteral("土壤湿度降至 %1%，建议立即灌溉").arg(rec.soilMoisture, 0, 'f', 1));
    }
    if (d.type == DeviceType::WaterTank && rec.waterLevel > -900.0) {
        if (rec.waterLevel < 20.0) {
            raiseAlert(d.deviceId, d.name, d.room, AlertLevel::Warning, QStringLiteral("threshold"),
                       QStringLiteral("水箱低水位告警: %1").arg(d.name),
                       QStringLiteral("当前水位 %1% 低于20%，请注意补水防干转").arg(rec.waterLevel, 0, 'f', 1));
        } else if (rec.waterLevel > 95.0 && d.state.value(QStringLiteral("pump_on")).toBool(false)) {
            sendDeviceCommand(d.deviceId, QStringLiteral("set_pump"), {{QStringLiteral("pump_on"), false}}, 1);
        }
    }
    if (d.type == DeviceType::PetFeeder && rec.petFoodLevel > -900.0 && rec.petFoodLevel < 15.0) {
        raiseAlert(d.deviceId, d.name, d.room, AlertLevel::Warning, QStringLiteral("threshold"),
                   QStringLiteral("宠物余粮不足: %1").arg(d.name),
                   QStringLiteral("当前余粮仅剩 %1%，请及时补充").arg(rec.petFoodLevel, 0, 'f', 1));
    }

    persistTelemetry(rec);
    emit deviceUpdated(d);
    emit telemetryReceived(rec);

    evaluateThresholdRules(d, rec);
}

void SmartHomeController::handleEvent(const ProtocolMessage &msg)
{
    const DeviceInfo d = m_devices.value(msg.deviceId);
    const QString eventType = msg.payload.value(QStringLiteral("event_type")).toString();
    const QString levelKey = msg.payload.value(QStringLiteral("level")).toString(QStringLiteral("warning"));
    const QString message = msg.payload.value(QStringLiteral("message")).toString(QStringLiteral("收到设备事件"));

    if (eventType == QStringLiteral("door_opened") || eventType == QStringLiteral("motion_detected")) {
        if (!m_securityArmed) {
            raiseAlert(msg.deviceId, d.name.isEmpty() ? msg.deviceId : d.name, d.room,
                       AlertLevel::Info, QStringLiteral("security"),
                       QStringLiteral("安防传感器动态（撤防中）"), message);
            return;
        }
        if (m_devices.contains(msg.deviceId)) {
            m_devices[msg.deviceId].status = DeviceStatus::Alert;
            emit deviceUpdated(m_devices[msg.deviceId]);
        }
        raiseAlert(msg.deviceId, d.name.isEmpty() ? msg.deviceId : d.name, d.room,
                   AlertLevel::Critical, QStringLiteral("security"),
                   QStringLiteral("安防入侵告警: %1").arg(d.name.isEmpty() ? msg.deviceId : d.name),
                   message);

        // Linkage: turn on living room light on security alarm
        if (m_securityLinkLight && m_devices.contains(QStringLiteral("light_living_01"))) {
            sendDeviceCommand(QStringLiteral("light_living_01"), QStringLiteral("set_light"),
                              {{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 100}}, 1);
            emit ruleTriggered(QStringLiteral("安防联动照明"), QStringLiteral("入侵告警自动开启客厅主灯至100%"));
        }
        return;
    }

    raiseAlert(msg.deviceId, d.name.isEmpty() ? msg.deviceId : d.name, d.room,
               alertLevelFromKey(levelKey), QStringLiteral("device"),
               QStringLiteral("设备事件: %1").arg(eventType), message);
}

void SmartHomeController::evaluateThresholdRules(const DeviceInfo &device, const TelemetryRecord &rec)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    for (auto &rule : m_rules) {
        if (!rule.enabled || rule.triggerType != QStringLiteral("threshold")) continue;
        if (!rule.sourceDeviceId.isEmpty() && rule.sourceDeviceId != device.deviceId) continue;
        if (!rule.room.isEmpty() && rule.room != QStringLiteral("全部房间") && rule.room != device.room) continue;
        if (nowMs - rule.lastTriggeredMs < rule.cooldownSec * 1000LL) continue;

        double val = -999.0;
        if (rule.metric == QStringLiteral("temperature")) val = rec.temperature;
        else if (rule.metric == QStringLiteral("humidity")) val = rec.humidity;
        else if (rule.metric == QStringLiteral("illuminance")) val = rec.illuminance;
        else if (rule.metric == QStringLiteral("power_w")) val = rec.powerW;
        else if (rule.metric == QStringLiteral("soil_moisture")) val = rec.soilMoisture;
        else if (rule.metric == QStringLiteral("water_level")) val = rec.waterLevel;
        if (val <= -900.0) continue;

        bool matched = false;
        if (rule.op == QStringLiteral(">")) matched = val > rule.threshold;
        else if (rule.op == QStringLiteral(">=")) matched = val >= rule.threshold;
        else if (rule.op == QStringLiteral("<")) matched = val < rule.threshold;
        else if (rule.op == QStringLiteral("<=")) matched = val <= rule.threshold;
        else if (rule.op == QStringLiteral("==")) matched = qFuzzyCompare(val, rule.threshold);

        if (!matched) continue;

        // Manual curtain priority check
        if (rule.targetCommand == QStringLiteral("set_position")
            && m_manualCurtainOverrideUntilMs.value(rule.targetDeviceId, 0) > nowMs) {
            continue;
        }

        rule.lastTriggeredMs = nowMs;
        sendDeviceCommand(rule.targetDeviceId, rule.targetCommand, rule.targetParams, 1);
        emit ruleTriggered(rule.name,
                           QStringLiteral("%1(%2 %3 %4) 触发 → %5:%6")
                               .arg(device.room)
                               .arg(val, 0, 'f', 1)
                               .arg(rule.op)
                               .arg(rule.threshold, 0, 'f', 1)
                               .arg(rule.targetDeviceId, rule.targetCommand));
    }
}

void SmartHomeController::raiseAlert(const QString &deviceId,
                                     const QString &deviceName,
                                     const QString &room,
                                     AlertLevel level,
                                     const QString &category,
                                     const QString &title,
                                     const QString &message)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const QString key = QStringLiteral("%1|%2|%3").arg(deviceId, category, title);
    if (category != QStringLiteral("security") && (nowMs - m_alertDedupCooldownMs.value(key, 0) < 15000)) {
        return;
    }
    m_alertDedupCooldownMs.insert(key, nowMs);

    AlertRecord a;
    a.deviceId = deviceId;
    a.deviceName = deviceName;
    a.room = room;
    a.level = level;
    a.status = AlertStatus::Active;
    a.category = category;
    a.title = title;
    a.message = message;
    a.createdAtMs = nowMs;
    a.updatedAtMs = nowMs;
    a.id = m_db.insertAlert(a);

    m_alerts.prepend(a);
    if (m_alerts.size() > 300) {
        m_alerts.removeLast();
    }
    emit alertRaised(a);
    emit alertsChanged();
}

void SmartHomeController::persistTelemetry(const TelemetryRecord &record)
{
    if (m_asyncStorage) {
        // Connected dynamically in AsyncStorageWorker (Milestone 17)
        QMetaObject::invokeMethod(reinterpret_cast<QObject*>(m_asyncStorage),
                                  "enqueueTelemetry",
                                  Qt::QueuedConnection,
                                  Q_ARG(SmartHome::TelemetryRecord, record));
    } else {
        m_db.insertTelemetry(record);
    }
}

} // namespace SmartHome
