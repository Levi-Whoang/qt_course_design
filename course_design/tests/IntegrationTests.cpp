#include "core/SmartHomeController.h"
#include "simulator/SimulatorEngine.h"
#include "storage/AsyncStorageWorker.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

using namespace SmartHome;

class SmartHomeIntegrationTests : public QObject {
    Q_OBJECT

private slots:
    void T01_deviceRegistrationAndTelemetry();
    void T02_remoteControlAndAck();
    void T03_sceneBatchExecution();
    void T04_automationAndSecurityAlert();
    void T05_historyQueryAndExport();
    void T06_invalidJsonAndDuplicateDedup();
    void T07_commandTimeoutAndBusyFeedback();
    void T08_disconnectOfflineAndReconnectRecovery();
};

void SmartHomeIntegrationTests::T01_deviceRegistrationAndTelemetry()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QString err;
    QVERIFY2(ctrl.initialize(tmpDir.filePath(QStringLiteral("t01.db")), 0, &err), qPrintable(err));
    const quint16 port = ctrl.commServer()->listeningPort();
    QVERIFY(port > 0);

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(500);
    sim.connectToServer(QStringLiteral("127.0.0.1"), port);

    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));
    QVERIFY(QTest::qWaitFor([&]() {
        const auto recs = ctrl.database()->queryTelemetry(QStringLiteral("全部房间"), QString(), 0, QDateTime::currentMSecsSinceEpoch() + 60000, 100);
        return recs.size() >= 5;
    }, 3000));

    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T02_remoteControlAndAck()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QVERIFY(ctrl.initialize(tmpDir.filePath(QStringLiteral("t02.db")), 0));

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(5000);
    sim.connectToServer(QStringLiteral("127.0.0.1"), ctrl.commServer()->listeningPort());
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    QSignalSpy fbSpy(&ctrl, &SmartHomeController::commandFeedback);
    ctrl.sendDeviceCommand(QStringLiteral("light_living_01"), QStringLiteral("set_light"),
                           {{QStringLiteral("power"), true}, {QStringLiteral("brightness"), 42}});
    ctrl.sendDeviceCommand(QStringLiteral("ac_living_01"), QStringLiteral("set_ac"),
                           {{QStringLiteral("power"), true}, {QStringLiteral("target_temp"), 23.5}, {QStringLiteral("mode"), QStringLiteral("cool")}});

    // Kitchen dishwasher safety check (reject before dishes loaded, allow after loading) & rice cooker remote heating
    QString dishErrStatus;
    connect(&ctrl, &SmartHomeController::commandFeedback, this,
            [&](qint64, const QString &devId, const QString &st, const QString &) {
                if (devId == QStringLiteral("dishwasher_kitchen_01") && st == QStringLiteral("error")) {
                    dishErrStatus = st;
                }
            });
    ctrl.sendDeviceCommand(QStringLiteral("dishwasher_kitchen_01"), QStringLiteral("set_dishwasher"),
                           {{QStringLiteral("power"), true}, {QStringLiteral("mode"), QStringLiteral("standard")}});
    QVERIFY(QTest::qWaitFor([&]() { return dishErrStatus == QStringLiteral("error"); }, 2500));

    const double powerBefore = ctrl.totalCurrentPowerW();

    ctrl.sendDeviceCommand(QStringLiteral("dishwasher_kitchen_01"), QStringLiteral("set_dishwasher"),
                           {{QStringLiteral("dishes_loaded"), true}, {QStringLiteral("power"), true}, {QStringLiteral("mode"), QStringLiteral("quick")}});
    ctrl.sendDeviceCommand(QStringLiteral("rice_cooker_kitchen_01"), QStringLiteral("set_cooker"),
                           {{QStringLiteral("power"), true}, {QStringLiteral("mode"), QStringLiteral("cook")}});
    ctrl.sendDeviceCommand(QStringLiteral("fridge_kitchen_01"), QStringLiteral("set_fridge"),
                           {{QStringLiteral("power"), true}, {QStringLiteral("fridge_temp"), 2.5}, {QStringLiteral("freezer_temp"), -20.0}, {QStringLiteral("mode"), QStringLiteral("quick_cool")}});

    QVERIFY(QTest::qWaitFor([&]() {
        const auto light = ctrl.deviceById(QStringLiteral("light_living_01"));
        const auto ac = ctrl.deviceById(QStringLiteral("ac_living_01"));
        const auto dish = ctrl.deviceById(QStringLiteral("dishwasher_kitchen_01"));
        const auto cooker = ctrl.deviceById(QStringLiteral("rice_cooker_kitchen_01"));
        const auto fridge = ctrl.deviceById(QStringLiteral("fridge_kitchen_01"));
        return light.state.value(QStringLiteral("brightness")).toInt() == 42
               && qFuzzyCompare(ac.state.value(QStringLiteral("target_temp")).toDouble(), 23.5)
               && dish.isApplianceOn()
               && cooker.isApplianceOn()
               && cooker.state.value(QStringLiteral("stage")).toString() == QStringLiteral("heating")
               && fridge.isApplianceOn()
               && qFuzzyCompare(fridge.state.value(QStringLiteral("fridge_temp")).toDouble(), 2.5)
               && ctrl.totalCurrentPowerW() > powerBefore + 1200.0;
    }, 3000));

    // Verify updated room assignments: bedroom AC, study AC, balcony pet feeder, kitchen appliances (including fridge)
    QCOMPARE(ctrl.deviceById(QStringLiteral("ac_bedroom_01")).room, QStringLiteral("卧室"));
    QCOMPARE(ctrl.deviceById(QStringLiteral("ac_study_01")).room, QStringLiteral("书房"));
    QCOMPARE(ctrl.deviceById(QStringLiteral("pet_balcony_01")).room, QStringLiteral("阳台"));
    QCOMPARE(ctrl.deviceById(QStringLiteral("dishwasher_kitchen_01")).room, QStringLiteral("厨房"));
    QCOMPARE(ctrl.deviceById(QStringLiteral("rice_cooker_kitchen_01")).room, QStringLiteral("厨房"));
    QCOMPARE(ctrl.deviceById(QStringLiteral("fridge_kitchen_01")).room, QStringLiteral("厨房"));

    const auto cmdLogs = ctrl.database()->loadRecentCommandLogs(20);
    QVERIFY(cmdLogs.size() >= 2);
    QVERIFY(fbSpy.count() >= 2);

    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T03_sceneBatchExecution()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QVERIFY(ctrl.initialize(tmpDir.filePath(QStringLiteral("t03.db")), 0));

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(5000);
    sim.connectToServer(QStringLiteral("127.0.0.1"), ctrl.commServer()->listeningPort());
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    bool sceneDone = false;
    QString finalSummary;
    connect(&ctrl, &SmartHomeController::sceneExecutionUpdated, this,
            [&](const QString &, const QString &summary, bool finished) {
                if (finished) {
                    sceneDone = true;
                    finalSummary = summary;
                }
            });

    ctrl.executeScene(QStringLiteral("scene_home"));
    QVERIFY2(QTest::qWaitFor([&]() { return sceneDone; }, 4000), qPrintable(finalSummary));
    QVERIFY2(finalSummary.contains(QStringLiteral("3/3 成功")), qPrintable(finalSummary));

    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T04_automationAndSecurityAlert()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QVERIFY(ctrl.initialize(tmpDir.filePath(QStringLiteral("t04.db")), 0));

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(5000);
    sim.connectToServer(QStringLiteral("127.0.0.1"), ctrl.commServer()->listeningPort());
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    // 1. Trigger high temperature rule (>28C -> turns AC on to 24C)
    QSignalSpy ruleSpy(&ctrl, &SmartHomeController::ruleTriggered);
    sim.setDeviceStateValue(QStringLiteral("env_living_01"), QStringLiteral("temperature"), 31.2, true);
    QVERIFY(QTest::qWaitFor([&]() {
        const auto ac = ctrl.deviceById(QStringLiteral("ac_living_01"));
        return ruleSpy.count() >= 1 && ac.state.value(QStringLiteral("power")).toBool();
    }, 3000));

    // 2. Arm security, turn living light off first, then trigger door sensor -> critical alert + light linkage 100%
    ctrl.sendDeviceCommand(QStringLiteral("light_living_01"), QStringLiteral("set_light"),
                           {{QStringLiteral("power"), false}, {QStringLiteral("brightness"), 0}});
    QVERIFY(QTest::qWaitFor([&]() {
        return !ctrl.deviceById(QStringLiteral("light_living_01")).state.value(QStringLiteral("power")).toBool(true);
    }, 2000));

    ctrl.setSecurityArmed(true);
    ctrl.setSecurityLinkLight(true);
    sim.triggerSecurityEvent(QStringLiteral("door_living_01"), true);

    QVERIFY(QTest::qWaitFor([&]() {
        bool hasCrit = false;
        for (const auto &a : ctrl.allAlerts()) {
            if (a.level == AlertLevel::Critical && a.category == QStringLiteral("security")) {
                hasCrit = true;
                break;
            }
        }
        const auto light = ctrl.deviceById(QStringLiteral("light_living_01"));
        return hasCrit && light.state.value(QStringLiteral("power")).toBool()
               && light.state.value(QStringLiteral("brightness")).toInt() == 100;
    }, 3000));

    // Acknowledge and close alert
    const qint64 alertId = ctrl.allAlerts().first().id;
    QVERIFY(ctrl.updateAlert(alertId, AlertStatus::Closed, QStringLiteral("测试已确认闭环")));
    QCOMPARE(ctrl.allAlerts().first().status, AlertStatus::Closed);

    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T05_historyQueryAndExport()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    const QString dbPath = tmpDir.filePath(QStringLiteral("t05.db"));
    QVERIFY(ctrl.initialize(dbPath, 0));

    // Attach QThread async worker to verify background batch persistence too!
    QThread workerThread;
    auto *worker = new AsyncStorageWorker();
    worker->moveToThread(&workerThread);
    connect(&workerThread, &QThread::finished, worker, &QObject::deleteLater);
    workerThread.start();
    QMetaObject::invokeMethod(worker, "initialize", Qt::BlockingQueuedConnection, Q_ARG(QString, dbPath));
    ctrl.attachAsyncStorage(worker);

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(500);
    sim.connectToServer(QStringLiteral("127.0.0.1"), ctrl.commServer()->listeningPort());
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));
    QTest::qWait(800);
    QMetaObject::invokeMethod(worker, "flushNow", Qt::BlockingQueuedConnection);

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch() + 5000;
    const auto rows = ctrl.database()->queryTelemetry(QStringLiteral("全部房间"), QString(), 0, nowMs, 200);
    QVERIFY(rows.size() >= 10);

    const auto powerMap = ctrl.database()->queryRoomAveragePower(0, nowMs);
    QVERIFY(!powerMap.isEmpty());

    const QString csvPath = tmpDir.filePath(QStringLiteral("export.csv"));
    const QString jsonPath = tmpDir.filePath(QStringLiteral("export.json"));
    QString err;
    QVERIFY2(ctrl.database()->exportTelemetryCsv(csvPath, QStringLiteral("全部房间"), 0, nowMs, &err), qPrintable(err));
    QVERIFY2(ctrl.database()->exportTelemetryJson(jsonPath, QStringLiteral("全部房间"), 0, nowMs, &err), qPrintable(err));
    QVERIFY(QFileInfo(csvPath).size() > 100);
    QVERIFY(QFileInfo(jsonPath).size() > 100);

    ctrl.attachAsyncStorage(nullptr);
    QMetaObject::invokeMethod(worker, "shutdown", Qt::BlockingQueuedConnection);
    workerThread.quit();
    workerThread.wait(3000);
    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T06_invalidJsonAndDuplicateDedup()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QVERIFY(ctrl.initialize(tmpDir.filePath(QStringLiteral("t06.db")), 0));

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(5000);
    sim.connectToServer(QStringLiteral("127.0.0.1"), ctrl.commServer()->listeningPort());
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    // Inject broken JSON + out-of-range temperature
    sim.sendRawInvalidJson(QStringLiteral("{broken_json_no_closing_brace"));
    sim.sendRawInvalidJson(QStringLiteral("{\"device_id\":\"env_living_01\",\"msg_type\":\"telemetry\",\"timestamp\":1796040000,\"seq\":88888,\"payload\":{\"temperature\":999.9}}"));

    // Send a valid telemetry then resend exact same seq duplicate
    sim.setDeviceStateValue(QStringLiteral("env_living_01"), QStringLiteral("temperature"), 25.0, true);
    QTest::qWait(150);
    sim.resendLastTelemetryDuplicate();

    QVERIFY(QTest::qWaitFor([&]() {
        const auto s = ctrl.commServer()->stats();
        return s.invalidCount >= 2 && s.duplicateCount >= 1;
    }, 3000));

    // Verify device state was not polluted by 999.9
    const double curTemp = ctrl.deviceById(QStringLiteral("env_living_01")).state.value(QStringLiteral("temperature")).toDouble();
    QVERIFY(curTemp < 100.0);

    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T07_commandTimeoutAndBusyFeedback()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QVERIFY(ctrl.initialize(tmpDir.filePath(QStringLiteral("t07.db")), 0));
    ctrl.commServer()->setCommandTimeoutMs(350);

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(5000);
    sim.connectToServer(QStringLiteral("127.0.0.1"), ctrl.commServer()->listeningPort());
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    // 1. Force dropAck -> expect timeout
    FaultInjectionConfig fault;
    fault.dropAck = true;
    sim.setFaultConfig(fault);

    QString lastStatus;
    connect(&ctrl, &SmartHomeController::commandFeedback, this,
            [&](qint64, const QString &, const QString &st, const QString &) {
                if (st != QStringLiteral("pending")) lastStatus = st;
            });

    ctrl.sendDeviceCommand(QStringLiteral("light_living_01"), QStringLiteral("set_light"),
                           {{QStringLiteral("power"), false}}, 0);
    QVERIFY(QTest::qWaitFor([&]() { return lastStatus == QStringLiteral("timeout"); }, 2500));
    QVERIFY(ctrl.commServer()->stats().timeoutCount >= 1);

    // 2. Force busy -> expect busy status
    fault.dropAck = false;
    fault.forceBusy = true;
    sim.setFaultConfig(fault);
    lastStatus.clear();

    ctrl.sendDeviceCommand(QStringLiteral("curtain_living_01"), QStringLiteral("set_position"),
                           {{QStringLiteral("position"), 10}}, 0);
    QVERIFY(QTest::qWaitFor([&]() { return lastStatus == QStringLiteral("busy"); }, 2500));

    sim.disconnectFromServer();
    ctrl.shutdown();
}

void SmartHomeIntegrationTests::T08_disconnectOfflineAndReconnectRecovery()
{
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    SmartHomeController ctrl;
    QVERIFY(ctrl.initialize(tmpDir.filePath(QStringLiteral("t08.db")), 0));
    const quint16 port = ctrl.commServer()->listeningPort();

    SimulatorEngine sim;
    sim.setTelemetryIntervalMs(5000);
    sim.connectToServer(QStringLiteral("127.0.0.1"), port);
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    // Disconnect -> all devices go offline and offline alerts are created
    sim.disconnectFromServer();
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() == 0; }, 3000));

    bool hasOfflineAlert = false;
    for (const auto &a : ctrl.allAlerts()) {
        if (a.category == QStringLiteral("offline")) {
            hasOfflineAlert = true;
            break;
        }
    }
    QVERIFY(hasOfflineAlert);

    // Reconnect -> devices recover online cleanly
    sim.connectToServer(QStringLiteral("127.0.0.1"), port);
    QVERIFY(QTest::qWaitFor([&]() { return ctrl.onlineDeviceCount() >= 17; }, 3000));

    sim.disconnectFromServer();
    ctrl.shutdown();
}

QTEST_MAIN(SmartHomeIntegrationTests)
#include "IntegrationTests.moc"
