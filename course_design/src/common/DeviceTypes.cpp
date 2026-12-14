#include "common/DeviceTypes.h"

namespace SmartHome {

QString deviceTypeToKey(DeviceType type)
{
    switch (type) {
    case DeviceType::Light: return QStringLiteral("light");
    case DeviceType::Curtain: return QStringLiteral("curtain");
    case DeviceType::AirConditioner: return QStringLiteral("ac");
    case DeviceType::Fan: return QStringLiteral("fan");
    case DeviceType::EnvSensor: return QStringLiteral("env_sensor");
    case DeviceType::DoorSensor: return QStringLiteral("door_sensor");
    case DeviceType::PirSensor: return QStringLiteral("pir_sensor");
    case DeviceType::PowerMeter: return QStringLiteral("power_meter");
    case DeviceType::PlantMonitor: return QStringLiteral("plant_monitor");
    case DeviceType::WaterTank: return QStringLiteral("water_tank");
    case DeviceType::PetFeeder: return QStringLiteral("pet_feeder");
    case DeviceType::Dishwasher: return QStringLiteral("dishwasher");
    case DeviceType::RiceCooker: return QStringLiteral("rice_cooker");
    case DeviceType::Fridge: return QStringLiteral("fridge");
    default: return QStringLiteral("unknown");
    }
}

DeviceType deviceTypeFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    if (k == QStringLiteral("light")) return DeviceType::Light;
    if (k == QStringLiteral("curtain")) return DeviceType::Curtain;
    if (k == QStringLiteral("ac")) return DeviceType::AirConditioner;
    if (k == QStringLiteral("fan")) return DeviceType::Fan;
    if (k == QStringLiteral("env_sensor")) return DeviceType::EnvSensor;
    if (k == QStringLiteral("door_sensor")) return DeviceType::DoorSensor;
    if (k == QStringLiteral("pir_sensor")) return DeviceType::PirSensor;
    if (k == QStringLiteral("power_meter")) return DeviceType::PowerMeter;
    if (k == QStringLiteral("plant_monitor")) return DeviceType::PlantMonitor;
    if (k == QStringLiteral("water_tank")) return DeviceType::WaterTank;
    if (k == QStringLiteral("pet_feeder")) return DeviceType::PetFeeder;
    if (k == QStringLiteral("dishwasher")) return DeviceType::Dishwasher;
    if (k == QStringLiteral("rice_cooker")) return DeviceType::RiceCooker;
    if (k == QStringLiteral("fridge")) return DeviceType::Fridge;
    return DeviceType::Unknown;
}

QString deviceTypeDisplayName(DeviceType type)
{
    switch (type) {
    case DeviceType::Light: return QStringLiteral("智能照明");
    case DeviceType::Curtain: return QStringLiteral("智能窗帘");
    case DeviceType::AirConditioner: return QStringLiteral("智能空调");
    case DeviceType::Fan: return QStringLiteral("智能风扇");
    case DeviceType::EnvSensor: return QStringLiteral("环境传感器");
    case DeviceType::DoorSensor: return QStringLiteral("门窗传感器");
    case DeviceType::PirSensor: return QStringLiteral("人体感应(PIR)");
    case DeviceType::PowerMeter: return QStringLiteral("用电监测仪");
    case DeviceType::PlantMonitor: return QStringLiteral("植物养护灌溉");
    case DeviceType::WaterTank: return QStringLiteral("水箱水位水泵");
    case DeviceType::PetFeeder: return QStringLiteral("智能宠物喂食器");
    case DeviceType::Dishwasher: return QStringLiteral("智能洗碗机");
    case DeviceType::RiceCooker: return QStringLiteral("智能电饭煲");
    case DeviceType::Fridge: return QStringLiteral("智能冰箱");
    default: return QStringLiteral("未知设备");
    }
}

QString deviceStatusToKey(DeviceStatus status)
{
    switch (status) {
    case DeviceStatus::Online: return QStringLiteral("online");
    case DeviceStatus::Busy: return QStringLiteral("busy");
    case DeviceStatus::Alert: return QStringLiteral("alert");
    default: return QStringLiteral("offline");
    }
}

DeviceStatus deviceStatusFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    if (k == QStringLiteral("online")) return DeviceStatus::Online;
    if (k == QStringLiteral("busy")) return DeviceStatus::Busy;
    if (k == QStringLiteral("alert")) return DeviceStatus::Alert;
    return DeviceStatus::Offline;
}

QString deviceStatusDisplayName(DeviceStatus status)
{
    switch (status) {
    case DeviceStatus::Online: return QStringLiteral("在线");
    case DeviceStatus::Busy: return QStringLiteral("忙碌中");
    case DeviceStatus::Alert: return QStringLiteral("告警");
    default: return QStringLiteral("离线");
    }
}

QString alertLevelToKey(AlertLevel level)
{
    switch (level) {
    case AlertLevel::Info: return QStringLiteral("info");
    case AlertLevel::Critical: return QStringLiteral("critical");
    default: return QStringLiteral("warning");
    }
}

AlertLevel alertLevelFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    if (k == QStringLiteral("info")) return AlertLevel::Info;
    if (k == QStringLiteral("critical")) return AlertLevel::Critical;
    return AlertLevel::Warning;
}

QString alertLevelDisplayName(AlertLevel level)
{
    switch (level) {
    case AlertLevel::Info: return QStringLiteral("信息");
    case AlertLevel::Critical: return QStringLiteral("严重");
    default: return QStringLiteral("警告");
    }
}

QString alertStatusToKey(AlertStatus status)
{
    switch (status) {
    case AlertStatus::Acknowledged: return QStringLiteral("acknowledged");
    case AlertStatus::Closed: return QStringLiteral("closed");
    default: return QStringLiteral("active");
    }
}

AlertStatus alertStatusFromKey(const QString &key)
{
    const QString k = key.trimmed().toLower();
    if (k == QStringLiteral("acknowledged")) return AlertStatus::Acknowledged;
    if (k == QStringLiteral("closed")) return AlertStatus::Closed;
    return AlertStatus::Active;
}

QString alertStatusDisplayName(AlertStatus status)
{
    switch (status) {
    case AlertStatus::Acknowledged: return QStringLiteral("已确认");
    case AlertStatus::Closed: return QStringLiteral("已关闭");
    default: return QStringLiteral("待处理");
    }
}

bool DeviceInfo::isControllableAppliance() const
{
    switch (type) {
    case DeviceType::Light:
    case DeviceType::Curtain:
    case DeviceType::AirConditioner:
    case DeviceType::Fan:
    case DeviceType::PlantMonitor:
    case DeviceType::WaterTank:
    case DeviceType::PetFeeder:
    case DeviceType::Dishwasher:
    case DeviceType::RiceCooker:
    case DeviceType::Fridge:
        return true;
    default:
        return false;
    }
}

bool DeviceInfo::isApplianceOn() const
{
    if (status == DeviceStatus::Offline) return false;
    switch (type) {
    case DeviceType::Light:
    case DeviceType::AirConditioner:
    case DeviceType::Fan:
    case DeviceType::Dishwasher:
    case DeviceType::RiceCooker:
    case DeviceType::Fridge:
        return state.value(QStringLiteral("power")).toBool(false);
    case DeviceType::Curtain:
        return state.value(QStringLiteral("position")).toInt(0) > 0
            || state.value(QStringLiteral("motor_state")).toString() == QStringLiteral("moving");
    case DeviceType::PlantMonitor:
    case DeviceType::WaterTank:
        return state.value(QStringLiteral("pump_on")).toBool(false);
    case DeviceType::PetFeeder:
        return state.value(QStringLiteral("power")).toBool(false)
            || state.value(QStringLiteral("feed_count_today")).toInt(0) > 0;
    default:
        return false;
    }
}

QString DeviceInfo::powerStateText() const
{
    if (!isControllableAppliance()) {
        return status == DeviceStatus::Offline ? QStringLiteral("离线") : QStringLiteral("监测中");
    }
    if (status == DeviceStatus::Offline) {
        return QStringLiteral("关闭(离线)");
    }
    const bool on = isApplianceOn();
    if (!on) {
        return QStringLiteral("关闭");
    }
    if (type == DeviceType::Dishwasher) {
        return QStringLiteral("开启(清洗中)");
    }
    if (type == DeviceType::RiceCooker) {
        const QString stage = state.value(QStringLiteral("stage")).toString(QStringLiteral("heating"));
        return stage == QStringLiteral("keep_warm") ? QStringLiteral("开启(保温中)") : QStringLiteral("开启(加热中)");
    }
    return QStringLiteral("开启");
}

QString DeviceInfo::summaryText() const
{
    switch (type) {
    case DeviceType::Light: {
        const bool on = state.value(QStringLiteral("power")).toBool(false);
        const int brightness = state.value(QStringLiteral("brightness")).toInt(0);
        return on ? QStringLiteral("开启 | 亮度 %1% | 运行 %2h")
                        .arg(brightness)
                        .arg(runtimeHours, 0, 'f', 1)
                  : QStringLiteral("关闭 | 累计 %1h").arg(runtimeHours, 0, 'f', 1);
    }
    case DeviceType::Curtain: {
        const int pos = state.value(QStringLiteral("position")).toInt(0);
        const QString motor = state.value(QStringLiteral("motor_state")).toString(QStringLiteral("idle"));
        return QStringLiteral("开度 %1% | 状态 %2").arg(pos).arg(motor);
    }
    case DeviceType::AirConditioner: {
        const bool on = state.value(QStringLiteral("power")).toBool(false);
        const double target = state.value(QStringLiteral("target_temp")).toDouble(25.0);
        const QString mode = state.value(QStringLiteral("mode")).toString(QStringLiteral("cool"));
        return on ? QStringLiteral("开启 | %1 | 设定 %2℃").arg(mode).arg(target, 0, 'f', 1)
                  : QStringLiteral("待机");
    }
    case DeviceType::Fan: {
        const bool on = state.value(QStringLiteral("power")).toBool(false);
        const int speed = state.value(QStringLiteral("speed")).toInt(0);
        return on ? QStringLiteral("开启 | %1 档").arg(speed) : QStringLiteral("关闭");
    }
    case DeviceType::EnvSensor: {
        const double t = state.value(QStringLiteral("temperature")).toDouble(0.0);
        const double h = state.value(QStringLiteral("humidity")).toDouble(0.0);
        const double lux = state.value(QStringLiteral("illuminance")).toDouble(0.0);
        return QStringLiteral("%1℃ | %2%RH | %3 lx")
            .arg(t, 0, 'f', 1).arg(h, 0, 'f', 1).arg(lux, 0, 'f', 0);
    }
    case DeviceType::DoorSensor: {
        const bool open = state.value(QStringLiteral("door_open")).toBool(false);
        return open ? QStringLiteral("门窗已打开") : QStringLiteral("门窗已闭合");
    }
    case DeviceType::PirSensor: {
        const bool motion = state.value(QStringLiteral("motion")).toBool(false);
        return motion ? QStringLiteral("检测到人员移动") : QStringLiteral("无人活动");
    }
    case DeviceType::PowerMeter: {
        const double p = state.value(QStringLiteral("power_w")).toDouble(0.0);
        const double v = state.value(QStringLiteral("voltage_v")).toDouble(220.0);
        const double c = state.value(QStringLiteral("current_a")).toDouble(0.0);
        return QStringLiteral("%1 W | %2 V | %3 A")
            .arg(p, 0, 'f', 1).arg(v, 0, 'f', 1).arg(c, 0, 'f', 2);
    }
    case DeviceType::PlantMonitor: {
        const double soil = state.value(QStringLiteral("soil_moisture")).toDouble(0.0);
        const bool pump = state.value(QStringLiteral("pump_on")).toBool(false);
        return QStringLiteral("土壤湿度 %1% | 水泵%2")
            .arg(soil, 0, 'f', 1).arg(pump ? QStringLiteral("运行中") : QStringLiteral("停止"));
    }
    case DeviceType::WaterTank: {
        const double level = state.value(QStringLiteral("water_level")).toDouble(0.0);
        const bool pump = state.value(QStringLiteral("pump_on")).toBool(false);
        return QStringLiteral("水位 %1% | 补水泵%2")
            .arg(level, 0, 'f', 1).arg(pump ? QStringLiteral("运行中") : QStringLiteral("停止"));
    }
    case DeviceType::PetFeeder: {
        const double food = state.value(QStringLiteral("pet_food_level")).toDouble(0.0);
        const int count = state.value(QStringLiteral("feed_count_today")).toInt(0);
        return QStringLiteral("余粮 %1% | 今日投喂 %2 次").arg(food, 0, 'f', 0).arg(count);
    }
    case DeviceType::Dishwasher: {
        const bool loaded = state.value(QStringLiteral("dishes_loaded")).toBool(false);
        const bool on = state.value(QStringLiteral("power")).toBool(false);
        const QString mode = state.value(QStringLiteral("mode")).toString(QStringLiteral("standard"));
        const int rem = state.value(QStringLiteral("remaining_min")).toInt(0);
        if (on) {
            return QStringLiteral("清洗中(%1) | 剩余 %2 min").arg(mode).arg(rem);
        }
        return loaded ? QStringLiteral("已放碗(待启动) | 待机") : QStringLiteral("未放碗 | 待机");
    }
    case DeviceType::RiceCooker: {
        const bool on = state.value(QStringLiteral("power")).toBool(false);
        const QString stage = state.value(QStringLiteral("stage")).toString(QStringLiteral("idle"));
        const double temp = state.value(QStringLiteral("inner_temp")).toDouble(26.0);
        const int rem = state.value(QStringLiteral("remaining_min")).toInt(0);
        if (!on) {
            return QStringLiteral("待机 | 锅温 %1℃").arg(temp, 0, 'f', 1);
        }
        if (stage == QStringLiteral("keep_warm")) {
            return QStringLiteral("保温中 | 锅温 %1℃").arg(temp, 0, 'f', 1);
        }
        return QStringLiteral("加热煮饭中 | 锅温 %1℃ | 剩余 %2 min").arg(temp, 0, 'f', 1).arg(rem);
    }
    case DeviceType::Fridge: {
        const bool on = state.value(QStringLiteral("power")).toBool(true);
        const double ft = state.value(QStringLiteral("fridge_temp")).toDouble(4.0);
        const double frz = state.value(QStringLiteral("freezer_temp")).toDouble(-18.0);
        const QString mode = state.value(QStringLiteral("mode")).toString(QStringLiteral("smart"));
        return on ? QStringLiteral("冷藏 %1℃ | 冷冻 %2℃ | %3")
                        .arg(ft, 0, 'f', 1).arg(frz, 0, 'f', 1).arg(mode)
                  : QStringLiteral("已关闭");
    }
    default:
        return QStringLiteral("-");
    }
}

QJsonObject SceneAction::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("device_id"), deviceId);
    obj.insert(QStringLiteral("command"), command);
    obj.insert(QStringLiteral("params"), params);
    return obj;
}

SceneAction SceneAction::fromJson(const QJsonObject &obj)
{
    SceneAction action;
    action.deviceId = obj.value(QStringLiteral("device_id")).toString();
    action.command = obj.value(QStringLiteral("command")).toString();
    action.params = obj.value(QStringLiteral("params")).toObject();
    return action;
}

QJsonArray SceneConfig::actionsToJson() const
{
    QJsonArray arr;
    for (const auto &action : actions) {
        arr.append(action.toJson());
    }
    return arr;
}

QList<SceneAction> SceneConfig::actionsFromJson(const QJsonArray &arr)
{
    QList<SceneAction> list;
    for (const auto &val : arr) {
        if (val.isObject()) {
            list.append(SceneAction::fromJson(val.toObject()));
        }
    }
    return list;
}

} // namespace SmartHome
