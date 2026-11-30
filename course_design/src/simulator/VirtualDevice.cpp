#include "simulator/VirtualDevice.h"

#include <QRandomGenerator>
#include <QtMath>

namespace SmartHome {

namespace {
double randDelta(double amplitude)
{
    const double u = QRandomGenerator::global()->generateDouble() * 2.0 - 1.0;
    return u * amplitude;
}
} // namespace

void VirtualDevice::stepTelemetry(double deltaSec)
{
    uptimeSec += static_cast<qint64>(qMax(1.0, deltaSec));
    rssi = qBound(-85, rssi + QRandomGenerator::global()->bounded(-2, 3), -38);

    if (!autoDrift) {
        return;
    }

    switch (type) {
    case DeviceType::EnvSensor: {
        double t = state.value(QStringLiteral("temperature")).toDouble(24.5) + randDelta(0.35);
        double h = state.value(QStringLiteral("humidity")).toDouble(52.0) + randDelta(0.8);
        double lux = state.value(QStringLiteral("illuminance")).toDouble(360.0) + randDelta(18.0);
        state.insert(QStringLiteral("temperature"), qBound(14.0, qRound(t * 10.0) / 10.0, 38.0));
        state.insert(QStringLiteral("humidity"), qBound(20.0, qRound(h * 10.0) / 10.0, 88.0));
        state.insert(QStringLiteral("illuminance"), qBound(10.0, static_cast<double>(qRound(lux)), 1200.0));
        break;
    }
    case DeviceType::PowerMeter: {
        double p = state.value(QStringLiteral("power_w")).toDouble(240.0) + randDelta(16.0);
        p = qBound(15.0, qRound(p * 10.0) / 10.0, 3500.0);
        double v = qBound(212.0, 220.0 + randDelta(2.2), 229.0);
        double c = qRound((p / v) * 100.0) / 100.0;
        double kwh = state.value(QStringLiteral("energy_kwh")).toDouble(1.2) + (p * deltaSec / 3600000.0);
        state.insert(QStringLiteral("power_w"), p);
        state.insert(QStringLiteral("voltage_v"), qRound(v * 10.0) / 10.0);
        state.insert(QStringLiteral("current_a"), c);
        state.insert(QStringLiteral("energy_kwh"), qRound(kwh * 1000.0) / 1000.0);
        break;
    }
    case DeviceType::Light: {
        if (state.value(QStringLiteral("power")).toBool(false)) {
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            int br = state.value(QStringLiteral("brightness")).toInt(60);
            double powerW = 2.0 + 0.18 * br;
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
            state.insert(QStringLiteral("power_w"), qRound(powerW * 10.0) / 10.0);
        } else {
            state.insert(QStringLiteral("power_w"), 0.5);
        }
        break;
    }
    case DeviceType::AirConditioner: {
        if (state.value(QStringLiteral("power")).toBool(false)) {
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
            state.insert(QStringLiteral("power_w"), qRound((850.0 + randDelta(45.0)) * 10.0) / 10.0);
        } else {
            state.insert(QStringLiteral("power_w"), 3.0);
        }
        break;
    }
    case DeviceType::Fan: {
        if (state.value(QStringLiteral("power")).toBool(false)) {
            int spd = qBound(1, state.value(QStringLiteral("speed")).toInt(2), 3);
            state.insert(QStringLiteral("power_w"), 18.0 * spd);
        } else {
            state.insert(QStringLiteral("power_w"), 1.0);
        }
        break;
    }
    case DeviceType::PlantMonitor: {
        bool pump = state.value(QStringLiteral("pump_on")).toBool(false);
        double soil = state.value(QStringLiteral("soil_moisture")).toDouble(42.0);
        soil += pump ? 2.5 : -0.45 + randDelta(0.15);
        state.insert(QStringLiteral("soil_moisture"), qBound(5.0, qRound(soil * 10.0) / 10.0, 95.0));
        break;
    }
    case DeviceType::WaterTank: {
        bool pump = state.value(QStringLiteral("pump_on")).toBool(false);
        double lvl = state.value(QStringLiteral("water_level")).toDouble(62.0);
        lvl += pump ? 2.2 : -0.35 + randDelta(0.1);
        state.insert(QStringLiteral("water_level"), qBound(0.0, qRound(lvl * 10.0) / 10.0, 100.0));
        break;
    }
    case DeviceType::PetFeeder: {
        double food = state.value(QStringLiteral("pet_food_level")).toDouble(76.0);
        state.insert(QStringLiteral("pet_food_level"), qBound(0.0, food, 100.0));
        break;
    }
    default:
        break;
    }
}

QString VirtualDevice::executeCommand(const QString &command,
                                      const QJsonObject &params,
                                      qint64 nowMs,
                                      QString &errorMsgOut)
{
    if (busy && nowMs < busyUntilMs) {
        errorMsgOut = QStringLiteral("设备正在执行动作，当前处于忙碌状态");
        return QStringLiteral("busy");
    }

    if (command == QStringLiteral("set_light") && type == DeviceType::Light) {
        if (params.contains(QStringLiteral("power"))) {
            state.insert(QStringLiteral("power"), params.value(QStringLiteral("power")).toBool());
        }
        if (params.contains(QStringLiteral("brightness"))) {
            const int br = qBound(0, params.value(QStringLiteral("brightness")).toInt(50), 100);
            state.insert(QStringLiteral("brightness"), br);
            if (br > 0 && !params.contains(QStringLiteral("power"))) {
                state.insert(QStringLiteral("power"), true);
            }
        }
        if (params.contains(QStringLiteral("color_temp"))) {
            state.insert(QStringLiteral("color_temp"), qBound(2700, params.value(QStringLiteral("color_temp")).toInt(4000), 6500));
        }
        if (params.contains(QStringLiteral("timer_min"))) {
            state.insert(QStringLiteral("timer_min"), qBound(0, params.value(QStringLiteral("timer_min")).toInt(0), 720));
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_position") && type == DeviceType::Curtain) {
        const int pos = qBound(0, params.value(QStringLiteral("position")).toInt(0), 100);
        const int cur = state.value(QStringLiteral("position")).toInt(0);
        targetPosition = pos;
        const int diff = qAbs(pos - cur);
        if (diff > 5) {
            busy = true;
            busyUntilMs = nowMs + qBound(1200, diff * 25, 2500);
            state.insert(QStringLiteral("motor_state"), QStringLiteral("moving"));
            state.insert(QStringLiteral("target_position"), pos);
        } else {
            state.insert(QStringLiteral("position"), pos);
            state.insert(QStringLiteral("motor_state"), QStringLiteral("idle"));
        }
        if (params.contains(QStringLiteral("source"))) {
            state.insert(QStringLiteral("last_source"), params.value(QStringLiteral("source")).toString());
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_ac") && type == DeviceType::AirConditioner) {
        if (params.contains(QStringLiteral("power"))) {
            state.insert(QStringLiteral("power"), params.value(QStringLiteral("power")).toBool());
        }
        if (params.contains(QStringLiteral("target_temp"))) {
            state.insert(QStringLiteral("target_temp"), qBound(16.0, params.value(QStringLiteral("target_temp")).toDouble(25.0), 31.0));
        }
        if (params.contains(QStringLiteral("mode"))) {
            state.insert(QStringLiteral("mode"), params.value(QStringLiteral("mode")).toString(QStringLiteral("cool")));
        }
        if (params.contains(QStringLiteral("fan_speed"))) {
            state.insert(QStringLiteral("fan_speed"), params.value(QStringLiteral("fan_speed")).toString(QStringLiteral("auto")));
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_fan") && type == DeviceType::Fan) {
        if (params.contains(QStringLiteral("power"))) {
            state.insert(QStringLiteral("power"), params.value(QStringLiteral("power")).toBool());
        }
        if (params.contains(QStringLiteral("speed"))) {
            state.insert(QStringLiteral("speed"), qBound(0, params.value(QStringLiteral("speed")).toInt(1), 3));
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("irrigate") && type == DeviceType::PlantMonitor) {
        const bool startPump = params.value(QStringLiteral("pump_on")).toBool(true);
        const int durSec = qBound(2, params.value(QStringLiteral("duration_sec")).toInt(4), 30);
        state.insert(QStringLiteral("pump_on"), startPump);
        if (startPump) {
            busy = true;
            busyUntilMs = nowMs + durSec * 1000;
        } else {
            busy = false;
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_pump") && type == DeviceType::WaterTank) {
        const bool on = params.value(QStringLiteral("pump_on")).toBool(false);
        const double lvl = state.value(QStringLiteral("water_level")).toDouble(50.0);
        if (on && lvl >= 98.0) {
            errorMsgOut = QStringLiteral("水箱已满(>=98%)，禁止启动补水泵");
            return QStringLiteral("error");
        }
        state.insert(QStringLiteral("pump_on"), on);
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("feed") && type == DeviceType::PetFeeder) {
        const int grams = qBound(10, params.value(QStringLiteral("grams")).toInt(30), 150);
        double food = state.value(QStringLiteral("pet_food_level")).toDouble(75.0);
        if (food < 5.0) {
            errorMsgOut = QStringLiteral("余粮不足(<5%)，无法执行投喂");
            return QStringLiteral("error");
        }
        food = qMax(0.0, food - grams * 0.15);
        state.insert(QStringLiteral("pet_food_level"), qRound(food * 10.0) / 10.0);
        state.insert(QStringLiteral("feed_count_today"), state.value(QStringLiteral("feed_count_today")).toInt(0) + 1);
        state.insert(QStringLiteral("last_feed_grams"), grams);
        return QStringLiteral("ok");
    }

    errorMsgOut = QStringLiteral("设备不支持命令: %1").arg(command);
    return QStringLiteral("error");
}

bool VirtualDevice::checkTimedCompletion(qint64 nowMs)
{
    if (!busy || nowMs < busyUntilMs) {
        return false;
    }
    busy = false;
    if (type == DeviceType::Curtain) {
        state.insert(QStringLiteral("position"), targetPosition);
        state.insert(QStringLiteral("motor_state"), QStringLiteral("idle"));
        return true;
    }
    if (type == DeviceType::PlantMonitor) {
        state.insert(QStringLiteral("pump_on"), false);
        double soil = qMin(85.0, state.value(QStringLiteral("soil_moisture")).toDouble(40.0) + 12.0);
        state.insert(QStringLiteral("soil_moisture"), qRound(soil * 10.0) / 10.0);
        return true;
    }
    return false;
}

QJsonObject VirtualDevice::buildTelemetryPayload() const
{
    return state;
}

QList<VirtualDevice> VirtualDevice::createDefaultHomeDevices()
{
    QList<VirtualDevice> list;

    auto add = [&](const QString &id, const QString &name, const QString &room,
                   DeviceType t, const QStringList &caps, const QJsonObject &init) {
        VirtualDevice d;
        d.deviceId = id;
        d.name = name;
        d.room = room;
        d.type = t;
        d.capabilities = caps;
        d.state = init;
        list.append(d);
    };

    // 客厅
    add(QStringLiteral("light_living_01"), QStringLiteral("客厅主灯"), QStringLiteral("客厅"), DeviceType::Light,
        {QStringLiteral("power"), QStringLiteral("brightness"), QStringLiteral("color_temp"), QStringLiteral("timer")},
        {{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 75}, {QStringLiteral("color_temp"), 4200}, {QStringLiteral("runtime_hours"), 14.5}, {QStringLiteral("power_w"), 15.5}});

    add(QStringLiteral("curtain_living_01"), QStringLiteral("客厅电动窗帘"), QStringLiteral("客厅"), DeviceType::Curtain,
        {QStringLiteral("position"), QStringLiteral("state_machine")},
        {{QStringLiteral("position"), 60}, {QStringLiteral("motor_state"), QStringLiteral("idle")}});

    add(QStringLiteral("ac_living_01"), QStringLiteral("客厅变频空调"), QStringLiteral("客厅"), DeviceType::AirConditioner,
        {QStringLiteral("power"), QStringLiteral("target_temp"), QStringLiteral("mode"), QStringLiteral("fan_speed")},
        {{QStringLiteral("power"), false}, {QStringLiteral("target_temp"), 25.0}, {QStringLiteral("mode"), QStringLiteral("cool")}, {QStringLiteral("fan_speed"), QStringLiteral("auto")}, {QStringLiteral("runtime_hours"), 22.0}, {QStringLiteral("power_w"), 3.0}});

    add(QStringLiteral("env_living_01"), QStringLiteral("客厅环境传感器"), QStringLiteral("客厅"), DeviceType::EnvSensor,
        {QStringLiteral("temperature"), QStringLiteral("humidity"), QStringLiteral("illuminance")},
        {{QStringLiteral("temperature"), 25.4}, {QStringLiteral("humidity"), 53.5}, {QStringLiteral("illuminance"), 380.0}});

    add(QStringLiteral("door_living_01"), QStringLiteral("入户门磁传感器"), QStringLiteral("客厅"), DeviceType::DoorSensor,
        {QStringLiteral("door_open")},
        {{QStringLiteral("door_open"), false}});

    add(QStringLiteral("power_living_01"), QStringLiteral("客厅用电监测仪"), QStringLiteral("客厅"), DeviceType::PowerMeter,
        {QStringLiteral("power_w"), QStringLiteral("voltage_v"), QStringLiteral("current_a")},
        {{QStringLiteral("power_w"), 310.0}, {QStringLiteral("voltage_v"), 221.4}, {QStringLiteral("current_a"), 1.40}, {QStringLiteral("energy_kwh"), 3.45}});

    // 卧室
    add(QStringLiteral("light_bedroom_01"), QStringLiteral("卧室吸顶灯"), QStringLiteral("卧室"), DeviceType::Light,
        {QStringLiteral("power"), QStringLiteral("brightness"), QStringLiteral("timer")},
        {{QStringLiteral("power"), false}, {QStringLiteral("brightness"), 40}, {QStringLiteral("color_temp"), 3500}, {QStringLiteral("runtime_hours"), 8.2}, {QStringLiteral("power_w"), 0.5}});

    add(QStringLiteral("env_bedroom_01"), QStringLiteral("卧室环境传感器"), QStringLiteral("卧室"), DeviceType::EnvSensor,
        {QStringLiteral("temperature"), QStringLiteral("humidity"), QStringLiteral("illuminance")},
        {{QStringLiteral("temperature"), 23.8}, {QStringLiteral("humidity"), 57.0}, {QStringLiteral("illuminance"), 190.0}});

    add(QStringLiteral("pir_bedroom_01"), QStringLiteral("卧室人体感应PIR"), QStringLiteral("卧室"), DeviceType::PirSensor,
        {QStringLiteral("motion")},
        {{QStringLiteral("motion"), false}});

    add(QStringLiteral("power_bedroom_01"), QStringLiteral("卧室用电监测仪"), QStringLiteral("卧室"), DeviceType::PowerMeter,
        {QStringLiteral("power_w"), QStringLiteral("voltage_v"), QStringLiteral("current_a")},
        {{QStringLiteral("power_w"), 125.0}, {QStringLiteral("voltage_v"), 220.6}, {QStringLiteral("current_a"), 0.57}, {QStringLiteral("energy_kwh"), 1.82}});

    // 书房
    add(QStringLiteral("light_study_01"), QStringLiteral("书房护眼台灯"), QStringLiteral("书房"), DeviceType::Light,
        {QStringLiteral("power"), QStringLiteral("brightness")},
        {{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 85}, {QStringLiteral("color_temp"), 5000}, {QStringLiteral("runtime_hours"), 19.4}, {QStringLiteral("power_w"), 17.3}});

    add(QStringLiteral("fan_study_01"), QStringLiteral("书房空气循环扇"), QStringLiteral("书房"), DeviceType::Fan,
        {QStringLiteral("power"), QStringLiteral("speed")},
        {{QStringLiteral("power"), true}, {QStringLiteral("speed"), 2}, {QStringLiteral("power_w"), 36.0}});

    add(QStringLiteral("env_study_01"), QStringLiteral("书房环境传感器"), QStringLiteral("书房"), DeviceType::EnvSensor,
        {QStringLiteral("temperature"), QStringLiteral("humidity"), QStringLiteral("illuminance")},
        {{QStringLiteral("temperature"), 24.9}, {QStringLiteral("humidity"), 49.5}, {QStringLiteral("illuminance"), 460.0}});

    add(QStringLiteral("power_study_01"), QStringLiteral("书房用电监测仪"), QStringLiteral("书房"), DeviceType::PowerMeter,
        {QStringLiteral("power_w"), QStringLiteral("voltage_v"), QStringLiteral("current_a")},
        {{QStringLiteral("power_w"), 215.0}, {QStringLiteral("voltage_v"), 220.1}, {QStringLiteral("current_a"), 0.98}, {QStringLiteral("energy_kwh"), 2.31}});

    // 阳台（拓展专题设备：植物养护灌溉 + 水箱水位水泵）
    add(QStringLiteral("plant_balcony_01"), QStringLiteral("阳台盆栽灌溉节点"), QStringLiteral("阳台"), DeviceType::PlantMonitor,
        {QStringLiteral("soil_moisture"), QStringLiteral("irrigate")},
        {{QStringLiteral("soil_moisture"), 42.0}, {QStringLiteral("pump_on"), false}, {QStringLiteral("plant_profile"), QStringLiteral("绿萝/观叶")}});

    add(QStringLiteral("water_balcony_01"), QStringLiteral("阳台蓄水箱水泵"), QStringLiteral("阳台"), DeviceType::WaterTank,
        {QStringLiteral("water_level"), QStringLiteral("set_pump")},
        {{QStringLiteral("water_level"), 64.0}, {QStringLiteral("pump_on"), false}, {QStringLiteral("low_threshold"), 25.0}, {QStringLiteral("high_threshold"), 90.0}});

    // 餐厅（拓展专题设备：智能宠物喂食器）
    add(QStringLiteral("pet_dining_01"), QStringLiteral("智能宠物喂食器"), QStringLiteral("餐厅"), DeviceType::PetFeeder,
        {QStringLiteral("pet_food_level"), QStringLiteral("feed")},
        {{QStringLiteral("pet_food_level"), 78.0}, {QStringLiteral("feed_count_today"), 1}, {QStringLiteral("pet_name"), QStringLiteral("咪咪")}});

    return list;
}

} // namespace SmartHome
