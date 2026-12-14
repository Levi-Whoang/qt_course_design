#include "simulator/SimulatorWindow.h"
#include "common/AppInfo.h"

#include <QDateTime>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QSplitter>
#include <QVBoxLayout>
#include <QWidget>

using namespace SmartHome;

SimulatorWindow::SimulatorWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("智能家居设备模拟器与可视化调试端 v%1").arg(kAppVersion));
    resize(1180, 760);

    setupUi();

    connect(&m_engine, &SimulatorEngine::connectionStateChanged, this, &SimulatorWindow::onConnectionStateChanged);
    connect(&m_engine, &SimulatorEngine::devicesUpdated, this, &SimulatorWindow::refreshDeviceTable);
    connect(&m_engine, &SimulatorEngine::logGenerated, this, &SimulatorWindow::appendLog);

    refreshDeviceTable();
}

void SimulatorWindow::setupUi()
{
    auto *central = new QWidget(this);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // 1. Top Connection Toolbar
    auto *connBox = new QGroupBox(QStringLiteral("TCP 通信连接配置"), central);
    auto *connLayout = new QHBoxLayout(connBox);

    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), connBox);
    m_hostEdit->setMaximumWidth(140);
    m_portSpin = new QSpinBox(connBox);
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(kDefaultTcpPort);

    m_intervalSpin = new QSpinBox(connBox);
    m_intervalSpin->setRange(500, 15000);
    m_intervalSpin->setSingleStep(500);
    m_intervalSpin->setSuffix(QStringLiteral(" ms"));
    m_intervalSpin->setValue(2000);

    m_autoReconnectCheck = new QCheckBox(QStringLiteral("断线自动重连"), connBox);
    m_autoReconnectCheck->setChecked(true);

    m_connectBtn = new QPushButton(QStringLiteral("连接监控端"), connBox);
    m_disconnectBtn = new QPushButton(QStringLiteral("断开连接"), connBox);
    m_disconnectBtn->setEnabled(false);

    m_statusLabel = new QLabel(QStringLiteral("未连接"), connBox);
    m_statusLabel->setStyleSheet(QStringLiteral("font-weight: bold; color: #b45309;"));

    connLayout->addWidget(new QLabel(QStringLiteral("主机:"), connBox));
    connLayout->addWidget(m_hostEdit);
    connLayout->addWidget(new QLabel(QStringLiteral("端口:"), connBox));
    connLayout->addWidget(m_portSpin);
    connLayout->addWidget(new QLabel(QStringLiteral("上报周期:"), connBox));
    connLayout->addWidget(m_intervalSpin);
    connLayout->addWidget(m_autoReconnectCheck);
    connLayout->addWidget(m_connectBtn);
    connLayout->addWidget(m_disconnectBtn);
    connLayout->addStretch();
    connLayout->addWidget(m_statusLabel);
    root->addWidget(connBox);

    // 2. Manual Parameter Override Bar
    auto *overrideBox = new QGroupBox(QStringLiteral("传感器与安防事件手动模拟触发"), central);
    auto *ovLayout = new QHBoxLayout(overrideBox);

    m_envDeviceCombo = new QComboBox(overrideBox);
    m_envDeviceCombo->addItem(QStringLiteral("客厅环境 (env_living_01)"), QStringLiteral("env_living_01"));
    m_envDeviceCombo->addItem(QStringLiteral("卧室环境 (env_bedroom_01)"), QStringLiteral("env_bedroom_01"));
    m_envDeviceCombo->addItem(QStringLiteral("书房环境 (env_study_01)"), QStringLiteral("env_study_01"));

    m_tempSpin = new QDoubleSpinBox(overrideBox);
    m_tempSpin->setRange(-10.0, 60.0);
    m_tempSpin->setValue(29.5);
    m_tempSpin->setSuffix(QStringLiteral(" ℃"));

    m_humSpin = new QDoubleSpinBox(overrideBox);
    m_humSpin->setRange(0.0, 100.0);
    m_humSpin->setValue(55.0);
    m_humSpin->setSuffix(QStringLiteral(" %"));

    m_luxSpin = new QDoubleSpinBox(overrideBox);
    m_luxSpin->setRange(0.0, 2000.0);
    m_luxSpin->setValue(120.0);
    m_luxSpin->setSuffix(QStringLiteral(" lx"));

    m_powerSpin = new QDoubleSpinBox(overrideBox);
    m_powerSpin->setRange(0.0, 5000.0);
    m_powerSpin->setValue(2400.0);
    m_powerSpin->setSuffix(QStringLiteral(" W"));

    auto *applyEnvBtn = new QPushButton(QStringLiteral("立即上报环境值"), overrideBox);
    auto *overloadBtn = new QPushButton(QStringLiteral("触发客厅过载功率"), overrideBox);
    auto *doorTriggerBtn = new QPushButton(QStringLiteral("触发门磁开门"), overrideBox);
    auto *pirTriggerBtn = new QPushButton(QStringLiteral("触发PIR移动"), overrideBox);
    auto *dishesLoadedChk = new QCheckBox(QStringLiteral("洗碗机已放入碗筷"), overrideBox);

    ovLayout->addWidget(m_envDeviceCombo);
    ovLayout->addWidget(new QLabel(QStringLiteral("温:"), overrideBox));
    ovLayout->addWidget(m_tempSpin);
    ovLayout->addWidget(new QLabel(QStringLiteral("湿:"), overrideBox));
    ovLayout->addWidget(m_humSpin);
    ovLayout->addWidget(new QLabel(QStringLiteral("光:"), overrideBox));
    ovLayout->addWidget(m_luxSpin);
    ovLayout->addWidget(applyEnvBtn);
    ovLayout->addSpacing(8);
    ovLayout->addWidget(m_powerSpin);
    ovLayout->addWidget(overloadBtn);
    ovLayout->addWidget(doorTriggerBtn);
    ovLayout->addWidget(pirTriggerBtn);
    ovLayout->addWidget(dishesLoadedChk);
    root->addWidget(overrideBox);

    // 2.5 Fault Injection & Recording/Playback Bar (Topic 12)
    auto *faultBox = new QGroupBox(QStringLiteral("异常故障注入与协议录制回放（用于测试监控端容错与恢复能力）"), central);
    auto *fLayout = new QHBoxLayout(faultBox);

    m_dropAckChk = new QCheckBox(QStringLiteral("丢弃ACK(测超时)"), faultBox);
    m_forceBusyChk = new QCheckBox(QStringLiteral("强制设备忙碌"), faultBox);
    m_pauseHbChk = new QCheckBox(QStringLiteral("暂停心跳(测离线)"), faultBox);

    m_delaySpin = new QSpinBox(faultBox);
    m_delaySpin->setRange(0, 6000);
    m_delaySpin->setSingleStep(500);
    m_delaySpin->setSuffix(QStringLiteral(" ms"));

    auto *badJsonBtn = new QPushButton(QStringLiteral("发非法JSON"), faultBox);
    auto *oobBtn = new QPushButton(QStringLiteral("发越界温度"), faultBox);
    auto *dupBtn = new QPushButton(QStringLiteral("重发重复seq"), faultBox);
    m_recordBtn = new QPushButton(QStringLiteral("开始录制"), faultBox);
    m_playbackBtn = new QPushButton(QStringLiteral("回放报文(0)"), faultBox);

    fLayout->addWidget(m_dropAckChk);
    fLayout->addWidget(m_forceBusyChk);
    fLayout->addWidget(m_pauseHbChk);
    fLayout->addWidget(new QLabel(QStringLiteral("响应延迟:"), faultBox));
    fLayout->addWidget(m_delaySpin);
    fLayout->addWidget(badJsonBtn);
    fLayout->addWidget(oobBtn);
    fLayout->addWidget(dupBtn);
    fLayout->addSpacing(8);
    fLayout->addWidget(m_recordBtn);
    fLayout->addWidget(m_playbackBtn);
    fLayout->addStretch();
    root->addWidget(faultBox);

    // 3. Main Splitter: Virtual Devices Table + Live Protocol Logs
    auto *splitter = new QSplitter(Qt::Vertical, central);

    m_deviceTable = new QTableWidget(splitter);
    m_deviceTable->setColumnCount(6);
    m_deviceTable->setHorizontalHeaderLabels({
        QStringLiteral("启用"), QStringLiteral("设备ID"), QStringLiteral("名称"),
        QStringLiteral("房间"), QStringLiteral("类型"), QStringLiteral("当前实时状态")
    });
    m_deviceTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_deviceTable->horizontalHeader()->setStretchLastSection(true);
    m_deviceTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_deviceTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_deviceTable->setAlternatingRowColors(true);
    m_deviceTable->setColumnWidth(0, 60);
    m_deviceTable->setColumnWidth(1, 150);
    m_deviceTable->setColumnWidth(2, 150);
    m_deviceTable->setColumnWidth(3, 85);
    m_deviceTable->setColumnWidth(4, 130);

    auto *logBox = new QGroupBox(QStringLiteral("实时通信报文日志（NDJSON）"), splitter);
    auto *logLayout = new QVBoxLayout(logBox);
    m_logView = new QPlainTextEdit(logBox);
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(400);
    logLayout->addWidget(m_logView);

    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    setCentralWidget(central);

    connect(m_connectBtn, &QPushButton::clicked, this, &SimulatorWindow::onConnectClicked);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &SimulatorWindow::onDisconnectClicked);
    connect(m_intervalSpin, qOverload<int>(&QSpinBox::valueChanged), &m_engine, &SimulatorEngine::setTelemetryIntervalMs);
    connect(m_autoReconnectCheck, &QCheckBox::toggled, &m_engine, &SimulatorEngine::setAutoReconnect);
    connect(applyEnvBtn, &QPushButton::clicked, this, &SimulatorWindow::onApplySensorOverride);

    connect(overloadBtn, &QPushButton::clicked, this, [this]() {
        const double pw = m_powerSpin->value();
        m_engine.setDeviceStateValue(QStringLiteral("power_living_01"), QStringLiteral("power_w"), pw, false);
        m_engine.setDeviceStateValue(QStringLiteral("power_living_01"), QStringLiteral("current_a"), qRound((pw / 220.0) * 100.0) / 100.0, true);
    });
    connect(doorTriggerBtn, &QPushButton::clicked, this, [this]() {
        m_engine.triggerSecurityEvent(QStringLiteral("door_living_01"), true);
    });
    connect(pirTriggerBtn, &QPushButton::clicked, this, [this]() {
        m_engine.triggerSecurityEvent(QStringLiteral("pir_bedroom_01"), true);
    });
    connect(dishesLoadedChk, &QCheckBox::toggled, this, [this](bool loaded) {
        m_engine.setDeviceStateValue(QStringLiteral("dishwasher_kitchen_01"), QStringLiteral("dishes_loaded"), loaded, true);
    });

    connect(m_dropAckChk, &QCheckBox::toggled, this, &SimulatorWindow::onFaultConfigChanged);
    connect(m_forceBusyChk, &QCheckBox::toggled, this, &SimulatorWindow::onFaultConfigChanged);
    connect(m_pauseHbChk, &QCheckBox::toggled, this, &SimulatorWindow::onFaultConfigChanged);
    connect(m_delaySpin, qOverload<int>(&QSpinBox::valueChanged), this, &SimulatorWindow::onFaultConfigChanged);

    connect(badJsonBtn, &QPushButton::clicked, this, [this]() {
        m_engine.sendRawInvalidJson(QStringLiteral("{broken_json_frame: missing_quotes, seq: ???"));
    });
    connect(oobBtn, &QPushButton::clicked, this, [this]() {
        m_engine.sendRawInvalidJson(
            QStringLiteral("{\"device_id\":\"env_living_01\",\"msg_type\":\"telemetry\",\"timestamp\":1796040000,\"seq\":99999,\"payload\":{\"temperature\":999.9}}"));
    });
    connect(dupBtn, &QPushButton::clicked, &m_engine, &SimulatorEngine::resendLastTelemetryDuplicate);

    connect(m_recordBtn, &QPushButton::clicked, this, [this]() {
        const bool next = !m_engine.isRecording();
        m_engine.setRecording(next);
        m_recordBtn->setText(next ? QStringLiteral("停止录制") : QStringLiteral("开始录制"));
        m_playbackBtn->setText(QStringLiteral("回放报文(%1)").arg(m_engine.recordedCount()));
    });
    connect(m_playbackBtn, &QPushButton::clicked, &m_engine, &SimulatorEngine::playbackRecorded);
}

void SimulatorWindow::onConnectClicked()
{
    m_engine.setAutoReconnect(m_autoReconnectCheck->isChecked());
    m_engine.setTelemetryIntervalMs(m_intervalSpin->value());
    m_engine.connectToServer(m_hostEdit->text(), static_cast<quint16>(m_portSpin->value()));
}

void SimulatorWindow::onDisconnectClicked()
{
    m_engine.disconnectFromServer();
}

void SimulatorWindow::onConnectionStateChanged(bool connected, const QString &info)
{
    m_statusLabel->setText(info);
    m_statusLabel->setStyleSheet(connected
        ? QStringLiteral("font-weight: bold; color: #15803d;")
        : QStringLiteral("font-weight: bold; color: #b45309;"));
    m_connectBtn->setEnabled(!connected);
    m_disconnectBtn->setEnabled(connected);
}

void SimulatorWindow::refreshDeviceTable()
{
    const auto &devs = m_engine.devices();
    if (m_deviceTable->rowCount() != devs.size()) {
        m_deviceTable->setRowCount(devs.size());
        for (int i = 0; i < devs.size(); ++i) {
            const auto &d = devs.at(i);
            auto *chk = new QCheckBox(m_deviceTable);
            chk->setChecked(d.enabled);
            const QString id = d.deviceId;
            connect(chk, &QCheckBox::toggled, this, [this, id](bool on) {
                m_engine.setDeviceEnabled(id, on);
            });
            m_deviceTable->setCellWidget(i, 0, chk);
            m_deviceTable->setItem(i, 1, new QTableWidgetItem(d.deviceId));
            m_deviceTable->setItem(i, 2, new QTableWidgetItem(d.name));
            m_deviceTable->setItem(i, 3, new QTableWidgetItem(d.room));
            m_deviceTable->setItem(i, 4, new QTableWidgetItem(deviceTypeDisplayName(d.type)));
            m_deviceTable->setItem(i, 5, new QTableWidgetItem());
        }
    }

    for (int i = 0; i < devs.size(); ++i) {
        const auto &d = devs.at(i);
        DeviceInfo tmp;
        tmp.type = d.type;
        tmp.state = d.state;
        tmp.runtimeHours = d.state.value(QStringLiteral("runtime_hours")).toDouble();
        QString txt = tmp.summaryText();
        if (!d.enabled) {
            txt = QStringLiteral("[已禁用/离线] ") + txt;
        } else if (d.busy) {
            txt = QStringLiteral("[忙碌中] ") + txt;
        }
        if (auto *item = m_deviceTable->item(i, 5)) {
            item->setText(txt);
        }
    }
}

void SimulatorWindow::appendLog(const CommLogEntry &entry)
{
    const QString ts = QDateTime::fromMSecsSinceEpoch(entry.timestampMs).toString(QStringLiteral("HH:mm:ss.zzz"));
    const QString line = QStringLiteral("[%1] [%2] [%3 #%4] %5 | %6")
                             .arg(ts, entry.direction, entry.msgType)
                             .arg(entry.seq)
                             .arg(entry.note, entry.rawJson.left(180));
    m_logView->appendPlainText(line);
    if (m_engine.isRecording() && m_playbackBtn) {
        m_playbackBtn->setText(QStringLiteral("回放报文(%1)").arg(m_engine.recordedCount()));
    }
}

void SimulatorWindow::onFaultConfigChanged()
{
    FaultInjectionConfig cfg;
    cfg.dropAck = m_dropAckChk->isChecked();
    cfg.forceBusy = m_forceBusyChk->isChecked();
    cfg.pauseHeartbeat = m_pauseHbChk->isChecked();
    cfg.extraDelayMs = m_delaySpin->value();
    m_engine.setFaultConfig(cfg);
}

void SimulatorWindow::onApplySensorOverride()
{
    const QString devId = m_envDeviceCombo->currentData().toString();
    m_engine.setDeviceStateValue(devId, QStringLiteral("temperature"), m_tempSpin->value(), false);
    m_engine.setDeviceStateValue(devId, QStringLiteral("humidity"), m_humSpin->value(), false);
    m_engine.setDeviceStateValue(devId, QStringLiteral("illuminance"), m_luxSpin->value(), true);
}
