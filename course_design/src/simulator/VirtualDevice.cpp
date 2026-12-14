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
        // Actual power is aggregated by SimulatorEngine::recalculateRoomPowerMeters()
        break;
    }
    case DeviceType::Light: {
        if (state.value(QStringLiteral("power")).toBool(false)) {
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
        }
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::Curtain: {
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::AirConditioner: {
        if (state.value(QStringLiteral("power")).toBool(false)) {
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
        }
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::Fan: {
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::PlantMonitor: {
        bool pump = state.value(QStringLiteral("pump_on")).toBool(false);
        double soil = state.value(QStringLiteral("soil_moisture")).toDouble(48.0);
        // Gentle evaporation (~0.02% per tick) so daily watering is realistic
        soil += pump ? 2.5 : -0.02 + randDelta(0.015);
        state.insert(QStringLiteral("soil_moisture"), qBound(15.0, qRound(soil * 10.0) / 10.0, 95.0));
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::WaterTank: {
        bool pump = state.value(QStringLiteral("pump_on")).toBool(false);
        double lvl = state.value(QStringLiteral("water_level")).toDouble(62.0);
        lvl += pump ? 2.2 : -0.08 + randDelta(0.03);
        state.insert(QStringLiteral("water_level"), qBound(0.0, qRound(lvl * 10.0) / 10.0, 100.0));
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::PetFeeder: {
        double food = state.value(QStringLiteral("pet_food_level")).toDouble(76.0);
        state.insert(QStringLiteral("pet_food_level"), qBound(0.0, food, 100.0));
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::Dishwasher: {
        if (state.value(QStringLiteral("power")).toBool(false)) {
            int rem = state.value(QStringLiteral("remaining_min")).toInt(35);
            rem = qMax(0, rem - 1);
            state.insert(QStringLiteral("remaining_min"), rem);
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
            if (rem == 0) {
                state.insert(QStringLiteral("power"), false);
            }
        }
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::RiceCooker: {
        const bool on = state.value(QStringLiteral("power")).toBool(false);
        const QString stage = state.value(QStringLiteral("stage")).toString(QStringLiteral("idle"));
        double temp = state.value(QStringLiteral("inner_temp")).toDouble(26.0);
        if (on && stage == QStringLiteral("heating")) {
            temp = qMin(100.0, temp + 6.5 + randDelta(0.8));
            int rem = qMax(0, state.value(QStringLiteral("remaining_min")).toInt(30) - 1);
            state.insert(QStringLiteral("remaining_min"), rem);
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
            if (rem == 0) {
                state.insert(QStringLiteral("stage"), QStringLiteral("keep_warm"));
            }
        } else if (on && stage == QStringLiteral("keep_warm")) {
            temp = temp + (65.0 - temp) * 0.25 + randDelta(0.4);
        } else {
            temp = qMax(25.0, temp - 1.5);
        }
        state.insert(QStringLiteral("inner_temp"), qBound(20.0, qRound(temp * 10.0) / 10.0, 105.0));
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        break;
    }
    case DeviceType::Fridge: {
        if (state.value(QStringLiteral("power")).toBool(true)) {
            double rt = state.value(QStringLiteral("runtime_hours")).toDouble(0.0) + (deltaSec / 3600.0);
            state.insert(QStringLiteral("runtime_hours"), qRound(rt * 1000.0) / 1000.0);
        }
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_fan") && type == DeviceType::Fan) {
        if (params.contains(QStringLiteral("power"))) {
            state.insert(QStringLiteral("power"), params.value(QStringLiteral("power")).toBool());
        }
        if (params.contains(QStringLiteral("speed"))) {
            state.insert(QStringLiteral("speed"), qBound(0, params.value(QStringLiteral("speed")).toInt(1), 3));
        }
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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

    if (command == QStringLiteral("set_dishwasher") && type == DeviceType::Dishwasher) {
        if (params.contains(QStringLiteral("dishes_loaded"))) {
            const bool loaded = params.value(QStringLiteral("dishes_loaded")).toBool(false);
            state.insert(QStringLiteral("dishes_loaded"), loaded);
            if (!loaded && state.value(QStringLiteral("power")).toBool(false)) {
                state.insert(QStringLiteral("power"), false);
                state.insert(QStringLiteral("remaining_min"), 0);
                state.insert(QStringLiteral("power_w"), 2.0);
            }
        }
        if (params.contains(QStringLiteral("power"))) {
            const bool start = params.value(QStringLiteral("power")).toBool(false);
            if (start) {
                if (!state.value(QStringLiteral("dishes_loaded")).toBool(false)) {
                    errorMsgOut = QStringLiteral("未检测到已放入碗筷，请先放入碗筷后再远程启动洗碗机");
                    return QStringLiteral("error");
                }
                const QString mode = params.value(QStringLiteral("mode")).toString(
                    state.value(QStringLiteral("mode")).toString(QStringLiteral("standard")));
                int dur = 35;
                if (mode == QStringLiteral("quick")) dur = 20;
                else if (mode == QStringLiteral("heavy")) dur = 50;
                else if (mode == QStringLiteral("sanitize")) dur = 45;
                state.insert(QStringLiteral("mode"), mode);
                state.insert(QStringLiteral("power"), true);
                state.insert(QStringLiteral("remaining_min"), dur);
                state.insert(QStringLiteral("power_w"), 1150.0);
            } else {
                state.insert(QStringLiteral("power"), false);
                state.insert(QStringLiteral("remaining_min"), 0);
                state.insert(QStringLiteral("power_w"), 2.0);
            }
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_cooker") && type == DeviceType::RiceCooker) {
        const bool on = params.value(QStringLiteral("power")).toBool(false);
        if (on) {
            const QString mode = params.value(QStringLiteral("mode")).toString(QStringLiteral("cook"));
            state.insert(QStringLiteral("power"), true);
            state.insert(QStringLiteral("mode"), mode);
            if (mode == QStringLiteral("keep_warm")) {
                state.insert(QStringLiteral("stage"), QStringLiteral("keep_warm"));
                state.insert(QStringLiteral("remaining_min"), 0);
                state.insert(QStringLiteral("power_w"), 45.0);
            } else {
                int dur = 30;
                if (mode == QStringLiteral("quick_cook")) dur = 20;
                else if (mode == QStringLiteral("porridge")) dur = 45;
                state.insert(QStringLiteral("stage"), QStringLiteral("heating"));
                state.insert(QStringLiteral("remaining_min"), dur);
                state.insert(QStringLiteral("power_w"), 820.0);
            }
        } else {
            state.insert(QStringLiteral("power"), false);
            state.insert(QStringLiteral("stage"), QStringLiteral("idle"));
            state.insert(QStringLiteral("remaining_min"), 0);
            state.insert(QStringLiteral("power_w"), 1.5);
        }
        return QStringLiteral("ok");
    }

    if (command == QStringLiteral("set_fridge") && type == DeviceType::Fridge) {
        if (params.contains(QStringLiteral("power"))) {
            state.insert(QStringLiteral("power"), params.value(QStringLiteral("power")).toBool(true));
        }
        if (params.contains(QStringLiteral("fridge_temp"))) {
            state.insert(QStringLiteral("fridge_temp"), qBound(2.0, params.value(QStringLiteral("fridge_temp")).toDouble(4.0), 8.0));
        }
        if (params.contains(QStringLiteral("freezer_temp"))) {
            state.insert(QStringLiteral("freezer_temp"), qBound(-24.0, params.value(QStringLiteral("freezer_temp")).toDouble(-18.0), -16.0));
        }
        if (params.contains(QStringLiteral("mode"))) {
            const QString mode = params.value(QStringLiteral("mode")).toString(QStringLiteral("smart"));
            state.insert(QStringLiteral("mode"), mode);
            if (mode == QStringLiteral("quick_cool") && !params.contains(QStringLiteral("fridge_temp"))) {
                state.insert(QStringLiteral("fridge_temp"), 2.0);
            } else if (mode == QStringLiteral("holiday") && !params.contains(QStringLiteral("fridge_temp"))) {
                state.insert(QStringLiteral("fridge_temp"), 8.0);
            }
        }
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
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
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        return true;
    }
    if (type == DeviceType::PlantMonitor) {
        state.insert(QStringLiteral("pump_on"), false);
        double soil = qMin(85.0, state.value(QStringLiteral("soil_moisture")).toDouble(48.0) + 12.0);
        state.insert(QStringLiteral("soil_moisture"), qRound(soil * 10.0) / 10.0);
        state.insert(QStringLiteral("power_w"), computeCurrentPowerW());
        return true;
    }
    return false;
}

double VirtualDevice::computeCurrentPowerW() const
{
    if (!enabled) return 0.0;
    switch (type) {
    case DeviceType::Light: {
        if (!state.value(QStringLiteral("power")).toBool(false)) return 0.5;
        const int br = qBound(0, state.value(QStringLiteral("brightness")).toInt(60), 100);
        return qRound((3.0 + 0.32 * br) * 10.0) / 10.0; // up to ~35W
    }
    case DeviceType::Curtain:
        return state.value(QStringLiteral("motor_state")).toString() == QStringLiteral("moving") ? 45.0 : 1.0;
    case DeviceType::AirConditioner: {
        if (!state.value(QStringLiteral("power")).toBool(false)) return 2.5;
        const QString mode = state.value(QStringLiteral("mode")).toString(QStringLiteral("cool"));
        const double target = state.value(QStringLiteral("target_temp")).toDouble(25.0);
        if (mode == QStringLiteral("heat")) return 1180.0;
        if (mode == QStringLiteral("dry")) return 650.0;
        if (mode == QStringLiteral("sleep")) return 520.0;
        return qBound(600.0, qRound((920.0 + (26.0 - target) * 35.0) * 10.0) / 10.0, 1450.0);
    }
    case DeviceType::Fan: {
        if (!state.value(QStringLiteral("power")).toBool(false)) return 1.0;
        return 22.0 * qBound(1, state.value(QStringLiteral("speed")).toInt(1), 3);
    }
    case DeviceType::PlantMonitor:
        return state.value(QStringLiteral("pump_on")).toBool(false) ? 35.0 : 1.0;
    case DeviceType::WaterTank:
        return state.value(QStringLiteral("pump_on")).toBool(false) ? 120.0 : 1.5;
    case DeviceType::PetFeeder:
        return 3.0;
    case DeviceType::Dishwasher: {
        if (!state.value(QStringLiteral("power")).toBool(false)) return 2.0;
        const QString mode = state.value(QStringLiteral("mode")).toString(QStringLiteral("standard"));
        if (mode == QStringLiteral("quick")) return 950.0;
        if (mode == QStringLiteral("heavy")) return 1350.0;
        if (mode == QStringLiteral("sanitize")) return 1450.0;
        return 1150.0;
    }
    case DeviceType::RiceCooker: {
        if (!state.value(QStringLiteral("power")).toBool(false)) return 1.5;
        const QString stage = state.value(QStringLiteral("stage")).toString(QStringLiteral("heating"));
        return stage == QStringLiteral("keep_warm") ? 45.0 : 820.0;
    }
    case DeviceType::Fridge: {
        if (!state.value(QStringLiteral("power")).toBool(true)) return 2.0;
        const QString mode = state.value(QStringLiteral("mode")).toString(QStringLiteral("smart"));
        if (mode == QStringLiteral("eco")) return 55.0;
        if (mode == QStringLiteral("quick_cool")) return 155.0;
        if (mode == QStringLiteral("holiday")) return 40.0;
        return 88.0;
    }
    default:
        return 0.0;
    }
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

    add(QStringLiteral("ac_bedroom_01"), QStringLiteral("卧室变频空调"), QStringLiteral("卧室"), DeviceType::AirConditioner,
        {QStringLiteral("power"), QStringLiteral("target_temp"), QStringLiteral("mode"), QStringLiteral("fan_speed")},
        {{QStringLiteral("power"), false}, {QStringLiteral("target_temp"), 26.0}, {QStringLiteral("mode"), QStringLiteral("sleep")}, {QStringLiteral("fan_speed"), QStringLiteral("low")}, {QStringLiteral("runtime_hours"), 16.5}, {QStringLiteral("power_w"), 3.0}});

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

    add(QStringLiteral("ac_study_01"), QStringLiteral("书房变频空调"), QStringLiteral("书房"), DeviceType::AirConditioner,
        {QStringLiteral("power"), QStringLiteral("target_temp"), QStringLiteral("mode"), QStringLiteral("fan_speed")},
        {{QStringLiteral("power"), false}, {QStringLiteral("target_temp"), 25.0}, {QStringLiteral("mode"), QStringLiteral("cool")}, {QStringLiteral("fan_speed"), QStringLiteral("auto")}, {QStringLiteral("runtime_hours"), 11.2}, {QStringLiteral("power_w"), 3.0}});

    add(QStringLiteral("env_study_01"), QStringLiteral("书房环境传感器"), QStringLiteral("书房"), DeviceType::EnvSensor,
        {QStringLiteral("temperature"), QStringLiteral("humidity"), QStringLiteral("illuminance")},
        {{QStringLiteral("temperature"), 24.9}, {QStringLiteral("humidity"), 49.5}, {QStringLiteral("illuminance"), 460.0}});

    add(QStringLiteral("power_study_01"), QStringLiteral("书房用电监测仪"), QStringLiteral("书房"), DeviceType::PowerMeter,
        {QStringLiteral("power_w"), QStringLiteral("voltage_v"), QStringLiteral("current_a")},
        {{QStringLiteral("power_w"), 215.0}, {QStringLiteral("voltage_v"), 220.1}, {QStringLiteral("current_a"), 0.98}, {QStringLiteral("energy_kwh"), 2.31}});

    // 阳台（植物养护灌溉 + 水箱水位水泵 + 智能宠物喂食器 + 用电监测仪）
    add(QStringLiteral("plant_balcony_01"), QStringLiteral("阳台盆栽灌溉节点"), QStringLiteral("阳台"), DeviceType::PlantMonitor,
        {QStringLiteral("soil_moisture"), QStringLiteral("irrigate")},
        {{QStringLiteral("soil_moisture"), 48.0}, {QStringLiteral("pump_on"), false}, {QStringLiteral("plant_profile"), QStringLiteral("绿萝/观叶")}, {QStringLiteral("power_w"), 1.0}});

    add(QStringLiteral("water_balcony_01"), QStringLiteral("阳台蓄水箱水泵"), QStringLiteral("阳台"), DeviceType::WaterTank,
        {QStringLiteral("water_level"), QStringLiteral("set_pump")},
        {{QStringLiteral("water_level"), 64.0}, {QStringLiteral("pump_on"), false}, {QStringLiteral("low_threshold"), 25.0}, {QStringLiteral("high_threshold"), 90.0}, {QStringLiteral("power_w"), 1.5}});

    add(QStringLiteral("pet_balcony_01"), QStringLiteral("阳台智能宠物喂食器"), QStringLiteral("阳台"), DeviceType::PetFeeder,
        {QStringLiteral("pet_food_level"), QStringLiteral("feed")},
        {{QStringLiteral("pet_food_level"), 78.0}, {QStringLiteral("feed_count_today"), 1}, {QStringLiteral("pet_name"), QStringLiteral("咪咪")}, {QStringLiteral("power_w"), 3.0}});

    add(QStringLiteral("power_balcony_01"), QStringLiteral("阳台用电监测仪"), QStringLiteral("阳台"), DeviceType::PowerMeter,
        {QStringLiteral("power_w"), QStringLiteral("voltage_v"), QStringLiteral("current_a")},
        {{QStringLiteral("power_w"), 15.5}, {QStringLiteral("voltage_v"), 220.4}, {QStringLiteral("current_a"), 0.07}, {QStringLiteral("energy_kwh"), 0.42}});

    // 厨房（智能洗碗机 + 智能电饭煲 + 智能冰箱 + 用电监测仪）
    add(QStringLiteral("dishwasher_kitchen_01"), QStringLiteral("厨房智能洗碗机"), QStringLiteral("厨房"), DeviceType::Dishwasher,
        {QStringLiteral("dishes_loaded"), QStringLiteral("power"), QStringLiteral("mode"), QStringLiteral("set_dishwasher")},
        {{QStringLiteral("dishes_loaded"), false}, {QStringLiteral("power"), false}, {QStringLiteral("mode"), QStringLiteral("standard")}, {QStringLiteral("remaining_min"), 0}, {QStringLiteral("runtime_hours"), 6.5}, {QStringLiteral("power_w"), 2.0}});

    add(QStringLiteral("rice_cooker_kitchen_01"), QStringLiteral("厨房智能电饭煲"), QStringLiteral("厨房"), DeviceType::RiceCooker,
        {QStringLiteral("power"), QStringLiteral("mode"), QStringLiteral("stage"), QStringLiteral("set_cooker")},
        {{QStringLiteral("power"), false}, {QStringLiteral("mode"), QStringLiteral("cook")}, {QStringLiteral("stage"), QStringLiteral("idle")}, {QStringLiteral("inner_temp"), 26.5}, {QStringLiteral("remaining_min"), 0}, {QStringLiteral("runtime_hours"), 9.8}, {QStringLiteral("power_w"), 1.5}});

    add(QStringLiteral("fridge_kitchen_01"), QStringLiteral("厨房智能冰箱"), QStringLiteral("厨房"), DeviceType::Fridge,
        {QStringLiteral("power"), QStringLiteral("fridge_temp"), QStringLiteral("freezer_temp"), QStringLiteral("mode"), QStringLiteral("set_fridge")},
        {{QStringLiteral("power"), true}, {QStringLiteral("fridge_temp"), 4.0}, {QStringLiteral("freezer_temp"), -18.0}, {QStringLiteral("mode"), QStringLiteral("smart")}, {QStringLiteral("runtime_hours"), 128.0}, {QStringLiteral("power_w"), 88.0}});

    add(QStringLiteral("power_kitchen_01"), QStringLiteral("厨房用电监测仪"), QStringLiteral("厨房"), DeviceType::PowerMeter,
        {QStringLiteral("power_w"), QStringLiteral("voltage_v"), QStringLiteral("current_a")},
        {{QStringLiteral("power_w"), 109.5}, {QStringLiteral("voltage_v"), 221.0}, {QStringLiteral("current_a"), 0.50}, {QStringLiteral("energy_kwh"), 4.12}});

    return list;
}

} // namespace SmartHome
