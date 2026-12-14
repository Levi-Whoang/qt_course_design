#include "ui/DeviceControlPage.h"
#include "ui/StatusIndicator.h"

#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QSplitter>
#include <QVBoxLayout>

namespace SmartHome {

DeviceControlPage::DeviceControlPage(SmartHomeController *controller, QWidget *parent)
    : QWidget(parent)
    , m_controller(controller)
{
    m_proxyModel.setSourceModel(&m_model);
    setupUi();

    connect(m_controller, &SmartHomeController::devicesChanged, this, &DeviceControlPage::syncAllDevices);
    connect(m_controller, &SmartHomeController::deviceUpdated, this, &DeviceControlPage::onDeviceUpdated);
    connect(m_controller, &SmartHomeController::commandFeedback, this, &DeviceControlPage::onCommandFeedback);

    syncAllDevices();
}

void DeviceControlPage::selectRoomFilter(const QString &room)
{
    refreshRoomCombo();
    const int idx = m_roomFilter->findText(room);
    if (idx >= 0) {
        m_roomFilter->setCurrentIndex(idx);
    }
}

void DeviceControlPage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(12);

    // 1. Multi-dimensional Filter Bar
    auto *filterCard = new QFrame(this);
    filterCard->setProperty("card", true);
    auto *fLay = new QHBoxLayout(filterCard);
    fLay->setContentsMargins(14, 10, 14, 10);
    fLay->setSpacing(10);

    m_roomFilter = new QComboBox(filterCard);
    m_roomFilter->addItem(QStringLiteral("全部房间"));

    m_typeFilter = new QComboBox(filterCard);
    m_typeFilter->addItem(QStringLiteral("全部类型"), QStringLiteral("all"));
    m_typeFilter->addItem(QStringLiteral("智能照明"), QStringLiteral("light"));
    m_typeFilter->addItem(QStringLiteral("智能窗帘"), QStringLiteral("curtain"));
    m_typeFilter->addItem(QStringLiteral("智能空调"), QStringLiteral("ac"));
    m_typeFilter->addItem(QStringLiteral("智能风扇"), QStringLiteral("fan"));
    m_typeFilter->addItem(QStringLiteral("环境传感器"), QStringLiteral("env_sensor"));
    m_typeFilter->addItem(QStringLiteral("门窗传感器"), QStringLiteral("door_sensor"));
    m_typeFilter->addItem(QStringLiteral("人体感应(PIR)"), QStringLiteral("pir_sensor"));
    m_typeFilter->addItem(QStringLiteral("用电监测仪"), QStringLiteral("power_meter"));
    m_typeFilter->addItem(QStringLiteral("植物养护灌溉"), QStringLiteral("plant_monitor"));
    m_typeFilter->addItem(QStringLiteral("水箱水位水泵"), QStringLiteral("water_tank"));
    m_typeFilter->addItem(QStringLiteral("智能宠物喂食器"), QStringLiteral("pet_feeder"));
    m_typeFilter->addItem(QStringLiteral("智能洗碗机"), QStringLiteral("dishwasher"));
    m_typeFilter->addItem(QStringLiteral("智能电饭煲"), QStringLiteral("rice_cooker"));
    m_typeFilter->addItem(QStringLiteral("智能冰箱"), QStringLiteral("fridge"));

    m_statusFilter = new QComboBox(filterCard);
    m_statusFilter->addItem(QStringLiteral("全部状态"), QStringLiteral("all"));
    m_statusFilter->addItem(QStringLiteral("在线"), QStringLiteral("online"));
    m_statusFilter->addItem(QStringLiteral("忙碌中"), QStringLiteral("busy"));
    m_statusFilter->addItem(QStringLiteral("告警"), QStringLiteral("alert"));
    m_statusFilter->addItem(QStringLiteral("离线"), QStringLiteral("offline"));

    m_keywordFilter = new QLineEdit(filterCard);
    m_keywordFilter->setPlaceholderText(QStringLiteral("搜索设备ID、名称、房间或参数..."));

    auto *resetBtn = new QPushButton(QStringLiteral("重置筛选"), filterCard);
    resetBtn->setProperty("secondary", true);

    fLay->addWidget(new QLabel(QStringLiteral("房间:"), filterCard));
    fLay->addWidget(m_roomFilter);
    fLay->addWidget(new QLabel(QStringLiteral("类型:"), filterCard));
    fLay->addWidget(m_typeFilter);
    fLay->addWidget(new QLabel(QStringLiteral("状态:"), filterCard));
    fLay->addWidget(m_statusFilter);
    fLay->addWidget(m_keywordFilter, 1);
    fLay->addWidget(resetBtn);
    root->addWidget(filterCard);

    // 2. Main Splitter: Device Table (Left) + Dynamic Control Panel (Right)
    auto *splitter = new QSplitter(Qt::Horizontal, this);

    m_tableView = new QTableView(splitter);
    m_tableView->setModel(&m_proxyModel);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableView->setAlternatingRowColors(true);
    m_tableView->setSortingEnabled(true);
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_tableView->horizontalHeader()->setStretchLastSection(false);
    m_tableView->horizontalHeader()->setSectionResizeMode(DeviceTableModel::ColSummary, QHeaderView::Stretch);
    m_tableView->setColumnWidth(DeviceTableModel::ColStatus, 68);
    m_tableView->setColumnWidth(DeviceTableModel::ColPower, 86);
    m_tableView->setColumnWidth(DeviceTableModel::ColName, 122);
    m_tableView->setColumnWidth(DeviceTableModel::ColRoom, 58);
    m_tableView->setColumnWidth(DeviceTableModel::ColType, 96);
    m_tableView->setColumnWidth(DeviceTableModel::ColHealth, 58);
    m_tableView->setColumnWidth(DeviceTableModel::ColLastSeen, 74);

    auto *detailCard = new QFrame(splitter);
    detailCard->setProperty("card", true);
    detailCard->setMinimumWidth(360);
    auto *dLay = new QVBoxLayout(detailCard);
    dLay->setContentsMargins(16, 16, 16, 16);
    dLay->setSpacing(12);

    auto *hdrRow = new QHBoxLayout();
    m_detailDot = new StatusIndicator(detailCard);
    m_detailName = new QLabel(QStringLiteral("请选择左侧设备"), detailCard);
    m_detailName->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700; color: #0f172a;"));
    m_detailPowerBadge = new QLabel(QStringLiteral("未选中"), detailCard);
    m_detailPowerBadge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_detailPowerBadge->setStyleSheet(QStringLiteral("padding: 3px 10px; border-radius: 10px; background: #f1f5f9; color: #64748b; font-size: 12px; font-weight: 600;"));
    hdrRow->addWidget(m_detailDot);
    hdrRow->addWidget(m_detailName, 1);
    hdrRow->addWidget(m_detailPowerBadge);
    dLay->addLayout(hdrRow);

    m_detailMeta = new QLabel(QStringLiteral("选中列表中的设备后，可在此查看实时状态并下发控制命令"), detailCard);
    m_detailMeta->setWordWrap(true);
    m_detailMeta->setStyleSheet(QStringLiteral("color: #64748b; font-size: 12px;"));
    dLay->addWidget(m_detailMeta);

    m_controlStack = new QStackedWidget(detailCard);

    // Page 0: Generic / Read-only info
    auto *genPage = new QWidget(m_controlStack);
    auto *genLay = new QVBoxLayout(genPage);
    m_genericInfoLabel = new QLabel(QStringLiteral("当前未选中可执行控制命令的设备"), genPage);
    m_genericInfoLabel->setWordWrap(true);
    m_genericInfoLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_genericInfoLabel->setStyleSheet(QStringLiteral("background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 8px; padding: 12px; color: #334155;"));
    genLay->addWidget(m_genericInfoLabel);
    genLay->addStretch();
    m_controlStack->addWidget(genPage);

    buildLightPanel();       // Page 1
    buildCurtainPanel();     // Page 2
    buildAcPanel();          // Page 3
    buildFanPanel();         // Page 4
    buildSensorGaugePanel(); // Page 5
    buildPlantPanel();       // Page 6
    buildWaterTankPanel();   // Page 7
    buildPetFeederPanel();   // Page 8
    buildDishwasherPanel();  // Page 9
    buildRiceCookerPanel();  // Page 10
    buildFridgePanel();      // Page 11

    dLay->addWidget(m_controlStack, 1);

    m_feedbackLabel = new QLabel(QStringLiteral("命令回执状态：等待操作"), detailCard);
    m_feedbackLabel->setWordWrap(true);
    m_feedbackLabel->setStyleSheet(QStringLiteral("background: #f8fafc; border: 1px solid #e2e8f0; border-radius: 6px; padding: 8px; color: #334155;"));
    dLay->addWidget(m_feedbackLabel);

    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    // Filter signal bindings
    connect(m_roomFilter, &QComboBox::currentTextChanged, &m_proxyModel, &DeviceFilterProxyModel::setRoomFilter);
    connect(m_typeFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        m_proxyModel.setTypeFilter(m_typeFilter->currentData().toString());
    });
    connect(m_statusFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        m_proxyModel.setStatusFilter(m_statusFilter->currentData().toString());
    });
    connect(m_keywordFilter, &QLineEdit::textChanged, &m_proxyModel, &DeviceFilterProxyModel::setKeywordFilter);
    connect(resetBtn, &QPushButton::clicked, this, [this]() {
        m_roomFilter->setCurrentIndex(0);
        m_typeFilter->setCurrentIndex(0);
        m_statusFilter->setCurrentIndex(0);
        m_keywordFilter->clear();
    });

    connect(m_tableView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &DeviceControlPage::onSelectionChanged);
}

void DeviceControlPage::buildLightPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);
    lay->setSpacing(10);

    auto *box = new QGroupBox(QStringLiteral("智能照明与节能控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_lightPowerChk = new QCheckBox(QStringLiteral("开启灯具电源"), box);
    form->addRow(QStringLiteral("电源开关:"), m_lightPowerChk);

    auto *brRow = new QHBoxLayout();
    m_lightBrightSlider = new QSlider(Qt::Horizontal, box);
    m_lightBrightSlider->setRange(0, 100);
    m_lightBrightVal = new QLabel(QStringLiteral("75%"), box);
    m_lightBrightVal->setMinimumWidth(42);
    brRow->addWidget(m_lightBrightSlider, 1);
    brRow->addWidget(m_lightBrightVal);
    form->addRow(QStringLiteral("亮度调节:"), brRow);

    auto *ctRow = new QHBoxLayout();
    m_lightColorSlider = new QSlider(Qt::Horizontal, box);
    m_lightColorSlider->setRange(2700, 6500);
    m_lightColorSlider->setSingleStep(100);
    m_lightColorVal = new QLabel(QStringLiteral("4200K"), box);
    m_lightColorVal->setMinimumWidth(52);
    ctRow->addWidget(m_lightColorSlider, 1);
    ctRow->addWidget(m_lightColorVal);
    form->addRow(QStringLiteral("色温调节:"), ctRow);

    m_lightTimerSpin = new QSpinBox(box);
    m_lightTimerSpin->setRange(0, 720);
    m_lightTimerSpin->setSuffix(QStringLiteral(" 分钟 (0=不定时)"));
    form->addRow(QStringLiteral("延时关灯:"), m_lightTimerSpin);

    m_lightStatsLabel = new QLabel(QStringLiteral("累计运行: 0.0 h | 估算功率: 0 W"), box);
    m_lightStatsLabel->setStyleSheet(QStringLiteral("color: #15803d; font-weight: 600;"));
    form->addRow(QStringLiteral("节能统计:"), m_lightStatsLabel);

    auto *btnRow = new QHBoxLayout();
    auto *applyBtn = new QPushButton(QStringLiteral("下发照明设置"), box);
    auto *nightBtn = new QPushButton(QStringLiteral("夜灯 15%"), box);
    nightBtn->setProperty("secondary", true);
    auto *offBtn = new QPushButton(QStringLiteral("一键关闭"), box);
    offBtn->setProperty("danger", true);
    btnRow->addWidget(applyBtn);
    btnRow->addWidget(nightBtn);
    btnRow->addWidget(offBtn);
    form->addRow(btnRow);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(m_lightBrightSlider, &QSlider::valueChanged, this, [this](int v) {
        m_lightBrightVal->setText(QStringLiteral("%1%").arg(v));
    });
    connect(m_lightColorSlider, &QSlider::valueChanged, this, [this](int v) {
        m_lightColorVal->setText(QStringLiteral("%1K").arg(v));
    });
    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_light"), {
            {QStringLiteral("power"), m_lightPowerChk->isChecked()},
            {QStringLiteral("brightness"), m_lightBrightSlider->value()},
            {QStringLiteral("color_temp"), m_lightColorSlider->value()},
            {QStringLiteral("timer_min"), m_lightTimerSpin->value()}
        });
    });
    connect(nightBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_light"), {
            {QStringLiteral("power"), true}, {QStringLiteral("brightness"), 15}, {QStringLiteral("color_temp"), 2700}
        });
    });
    connect(offBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_light"), {
            {QStringLiteral("power"), false}, {QStringLiteral("brightness"), 0}
        });
    });
}

void DeviceControlPage::buildCurtainPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);
    lay->setSpacing(10);

    auto *box = new QGroupBox(QStringLiteral("智能窗帘状态机与光照联动控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_curtainPosBar = new QProgressBar(box);
    m_curtainPosBar->setRange(0, 100);
    m_curtainPosBar->setFormat(QStringLiteral("当前开度 %p%"));
    form->addRow(QStringLiteral("实时开度:"), m_curtainPosBar);

    m_curtainMotorLabel = new QLabel(QStringLiteral("电机状态机: 空闲 (idle)"), box);
    m_curtainMotorLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #1d4ed8;"));
    form->addRow(QStringLiteral("运行状态:"), m_curtainMotorLabel);

    auto *slRow = new QHBoxLayout();
    m_curtainSlider = new QSlider(Qt::Horizontal, box);
    m_curtainSlider->setRange(0, 100);
    m_curtainSliderVal = new QLabel(QStringLiteral("50%"), box);
    m_curtainSliderVal->setMinimumWidth(42);
    slRow->addWidget(m_curtainSlider, 1);
    slRow->addWidget(m_curtainSliderVal);
    form->addRow(QStringLiteral("目标开度:"), slRow);

    auto *quickRow = new QHBoxLayout();
    auto *openBtn = new QPushButton(QStringLiteral("全开 100%"), box);
    openBtn->setProperty("secondary", true);
    auto *halfBtn = new QPushButton(QStringLiteral("半开 50%"), box);
    halfBtn->setProperty("secondary", true);
    auto *closeBtn = new QPushButton(QStringLiteral("全关 0%"), box);
    closeBtn->setProperty("secondary", true);
    auto *applyBtn = new QPushButton(QStringLiteral("下发开度(手动优先)"), box);
    quickRow->addWidget(openBtn);
    quickRow->addWidget(halfBtn);
    quickRow->addWidget(closeBtn);
    form->addRow(QStringLiteral("快捷档位:"), quickRow);
    form->addRow(applyBtn);

    auto *tip = new QLabel(QStringLiteral("提示：手动调节后 60 秒内优先保留手动位置，暂停光照自动联动覆盖；行程运动中再次下发将返回忙碌状态。"), box);
    tip->setWordWrap(true);
    tip->setStyleSheet(QStringLiteral("color: #64748b; font-size: 12px;"));
    form->addRow(tip);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(m_curtainSlider, &QSlider::valueChanged, this, [this](int v) {
        m_curtainSliderVal->setText(QStringLiteral("%1%").arg(v));
    });
    auto sendPos = [this](int pos) {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_position"), {
            {QStringLiteral("position"), pos},
            {QStringLiteral("source"), QStringLiteral("manual")}
        });
    };
    connect(applyBtn, &QPushButton::clicked, this, [this, sendPos]() { sendPos(m_curtainSlider->value()); });
    connect(openBtn, &QPushButton::clicked, this, [sendPos]() { sendPos(100); });
    connect(halfBtn, &QPushButton::clicked, this, [sendPos]() { sendPos(50); });
    connect(closeBtn, &QPushButton::clicked, this, [sendPos]() { sendPos(0); });
}

void DeviceControlPage::buildAcPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("智能空调与温控调节"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_acPowerChk = new QCheckBox(QStringLiteral("开启空调运行"), box);
    form->addRow(QStringLiteral("电源开关:"), m_acPowerChk);

    m_acTempSpin = new QDoubleSpinBox(box);
    m_acTempSpin->setRange(16.0, 31.0);
    m_acTempSpin->setSingleStep(0.5);
    m_acTempSpin->setValue(25.0);
    m_acTempSpin->setSuffix(QStringLiteral(" ℃"));
    form->addRow(QStringLiteral("设定温度:"), m_acTempSpin);

    m_acModeCombo = new QComboBox(box);
    m_acModeCombo->addItem(QStringLiteral("制冷 (cool)"), QStringLiteral("cool"));
    m_acModeCombo->addItem(QStringLiteral("制热 (heat)"), QStringLiteral("heat"));
    m_acModeCombo->addItem(QStringLiteral("除湿 (dry)"), QStringLiteral("dry"));
    m_acModeCombo->addItem(QStringLiteral("睡眠 (sleep)"), QStringLiteral("sleep"));
    form->addRow(QStringLiteral("运行模式:"), m_acModeCombo);

    m_acFanCombo = new QComboBox(box);
    m_acFanCombo->addItem(QStringLiteral("自动风速"), QStringLiteral("auto"));
    m_acFanCombo->addItem(QStringLiteral("低风"), QStringLiteral("low"));
    m_acFanCombo->addItem(QStringLiteral("中风"), QStringLiteral("mid"));
    m_acFanCombo->addItem(QStringLiteral("高风"), QStringLiteral("high"));
    form->addRow(QStringLiteral("风速档位:"), m_acFanCombo);

    m_acStatsLabel = new QLabel(QStringLiteral("累计运行: 0.0 h | 实时功率: 0 W"), box);
    m_acStatsLabel->setStyleSheet(QStringLiteral("color: #1d4ed8; font-weight: 600;"));
    form->addRow(QStringLiteral("能耗信息:"), m_acStatsLabel);

    auto *applyBtn = new QPushButton(QStringLiteral("下发空调控制指令"), box);
    form->addRow(applyBtn);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_ac"), {
            {QStringLiteral("power"), m_acPowerChk->isChecked()},
            {QStringLiteral("target_temp"), m_acTempSpin->value()},
            {QStringLiteral("mode"), m_acModeCombo->currentData().toString()},
            {QStringLiteral("fan_speed"), m_acFanCombo->currentData().toString()}
        });
    });
}

void DeviceControlPage::buildFanPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("空气循环扇控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_fanPowerChk = new QCheckBox(QStringLiteral("开启风扇"), box);
    form->addRow(QStringLiteral("电源:"), m_fanPowerChk);

    m_fanSpeedSpin = new QSpinBox(box);
    m_fanSpeedSpin->setRange(1, 3);
    m_fanSpeedSpin->setSuffix(QStringLiteral(" 档"));
    form->addRow(QStringLiteral("风速档位:"), m_fanSpeedSpin);

    m_fanStatsLabel = new QLabel(QStringLiteral("实时功率: 0 W"), box);
    m_fanStatsLabel->setStyleSheet(QStringLiteral("color: #15803d; font-weight: 600;"));
    form->addRow(QStringLiteral("功率:"), m_fanStatsLabel);

    auto *applyBtn = new QPushButton(QStringLiteral("下发风扇控制指令"), box);
    form->addRow(applyBtn);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_fan"), {
            {QStringLiteral("power"), m_fanPowerChk->isChecked()},
            {QStringLiteral("speed"), m_fanSpeedSpin->value()}
        });
    });
}

void DeviceControlPage::buildSensorGaugePanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("实时监测仪表看板"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(12);

    m_sensorMetric1Title = new QLabel(QStringLiteral("指标 1:"), box);
    m_sensorMetric1Bar = new QProgressBar(box);
    form->addRow(m_sensorMetric1Title, m_sensorMetric1Bar);

    m_sensorMetric2Title = new QLabel(QStringLiteral("指标 2:"), box);
    m_sensorMetric2Bar = new QProgressBar(box);
    form->addRow(m_sensorMetric2Title, m_sensorMetric2Bar);

    m_sensorMetric3Title = new QLabel(QStringLiteral("指标 3:"), box);
    m_sensorMetric3Bar = new QProgressBar(box);
    form->addRow(m_sensorMetric3Title, m_sensorMetric3Bar);

    m_sensorComfortLabel = new QLabel(QStringLiteral("环境/负载综合评价: --"), box);
    m_sensorComfortLabel->setWordWrap(true);
    m_sensorComfortLabel->setStyleSheet(QStringLiteral("background: #eff6ff; border: 1px solid #bfdbfe; border-radius: 6px; padding: 8px; color: #1e3a8a; font-weight: 600;"));
    form->addRow(m_sensorComfortLabel);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);
}

void DeviceControlPage::buildPlantPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("智能植物养护与自动灌溉控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_plantSoilBar = new QProgressBar(box);
    m_plantSoilBar->setRange(0, 100);
    m_plantSoilBar->setFormat(QStringLiteral("土壤湿度 %p%"));
    form->addRow(QStringLiteral("土壤湿度:"), m_plantSoilBar);

    m_plantStatusLabel = new QLabel(QStringLiteral("水泵状态: 停止 | 植物模板: 绿萝/观叶"), box);
    m_plantStatusLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #15803d;"));
    form->addRow(QStringLiteral("运行状态:"), m_plantStatusLabel);

    m_plantDurSpin = new QSpinBox(box);
    m_plantDurSpin->setRange(2, 30);
    m_plantDurSpin->setValue(5);
    m_plantDurSpin->setSuffix(QStringLiteral(" 秒"));
    form->addRow(QStringLiteral("单次灌溉时长:"), m_plantDurSpin);

    auto *btnRow = new QHBoxLayout();
    auto *startBtn = new QPushButton(QStringLiteral("启动灌溉水泵"), box);
    auto *stopBtn = new QPushButton(QStringLiteral("立即停止"), box);
    stopBtn->setProperty("danger", true);
    btnRow->addWidget(startBtn);
    btnRow->addWidget(stopBtn);
    form->addRow(btnRow);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(startBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("irrigate"), {
            {QStringLiteral("pump_on"), true}, {QStringLiteral("duration_sec"), m_plantDurSpin->value()}
        });
    });
    connect(stopBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("irrigate"), {
            {QStringLiteral("pump_on"), false}
        });
    });
}

void DeviceControlPage::buildWaterTankPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("智能水箱水位与水泵保护控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_waterLevelBar = new QProgressBar(box);
    m_waterLevelBar->setRange(0, 100);
    m_waterLevelBar->setFormat(QStringLiteral("当前水位 %p%"));
    form->addRow(QStringLiteral("实时水位:"), m_waterLevelBar);

    m_waterPumpLabel = new QLabel(QStringLiteral("补水泵状态: 停止 | 防溢/防干转保护已启用"), box);
    m_waterPumpLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #1d4ed8;"));
    form->addRow(QStringLiteral("泵控状态:"), m_waterPumpLabel);

    auto *btnRow = new QHBoxLayout();
    auto *onBtn = new QPushButton(QStringLiteral("启动补水泵"), box);
    auto *offBtn = new QPushButton(QStringLiteral("停止补水泵"), box);
    offBtn->setProperty("secondary", true);
    btnRow->addWidget(onBtn);
    btnRow->addWidget(offBtn);
    form->addRow(btnRow);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(onBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_pump"), {{QStringLiteral("pump_on"), true}});
    });
    connect(offBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_pump"), {{QStringLiteral("pump_on"), false}});
    });
}

void DeviceControlPage::buildPetFeederPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("智能宠物喂养控制面板"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_petFoodBar = new QProgressBar(box);
    m_petFoodBar->setRange(0, 100);
    m_petFoodBar->setFormat(QStringLiteral("粮桶余量 %p%"));
    form->addRow(QStringLiteral("当前余粮:"), m_petFoodBar);

    m_petInfoLabel = new QLabel(QStringLiteral("宠物档案: 咪咪 | 今日已投喂 0 次"), box);
    m_petInfoLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #7c3aed;"));
    form->addRow(QStringLiteral("喂养统计:"), m_petInfoLabel);

    m_petGramsSpin = new QSpinBox(box);
    m_petGramsSpin->setRange(10, 150);
    m_petGramsSpin->setSingleStep(10);
    m_petGramsSpin->setValue(30);
    m_petGramsSpin->setSuffix(QStringLiteral(" g"));
    form->addRow(QStringLiteral("投喂分量:"), m_petGramsSpin);

    auto *feedBtn = new QPushButton(QStringLiteral("立即远程投喂"), box);
    form->addRow(feedBtn);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(feedBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("feed"), {
            {QStringLiteral("grams"), m_petGramsSpin->value()}
        });
    });
}

void DeviceControlPage::buildDishwasherPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("厨房智能洗碗机远程控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_dishLoadedLabel = new QLabel(QStringLiteral("未检测到碗筷（需先放入碗筷才可启动）"), box);
    m_dishLoadedLabel->setWordWrap(true);
    m_dishLoadedLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #b45309;"));
    form->addRow(QStringLiteral("碗筷检测:"), m_dishLoadedLabel);

    m_dishStatusLabel = new QLabel(QStringLiteral("运行状态: 待机 | 剩余 0 min | 功率 2.0 W"), box);
    m_dishStatusLabel->setStyleSheet(QStringLiteral("color: #334155; font-weight: 600;"));
    form->addRow(QStringLiteral("工作状态:"), m_dishStatusLabel);

    m_dishModeCombo = new QComboBox(box);
    m_dishModeCombo->addItem(QStringLiteral("标准洗 (35 分钟)"), QStringLiteral("standard"));
    m_dishModeCombo->addItem(QStringLiteral("快速洗 (20 分钟)"), QStringLiteral("quick"));
    m_dishModeCombo->addItem(QStringLiteral("强力洗 (50 分钟)"), QStringLiteral("heavy"));
    m_dishModeCombo->addItem(QStringLiteral("高温除菌洗 (45 分钟)"), QStringLiteral("sanitize"));
    form->addRow(QStringLiteral("清洗模式:"), m_dishModeCombo);

    auto *loadRow = new QHBoxLayout();
    auto *loadBtn = new QPushButton(QStringLiteral("放入碗筷"), box);
    loadBtn->setProperty("secondary", true);
    auto *unloadBtn = new QPushButton(QStringLiteral("取出碗筷"), box);
    unloadBtn->setProperty("secondary", true);
    loadRow->addWidget(loadBtn);
    loadRow->addWidget(unloadBtn);
    form->addRow(QStringLiteral("餐具操作:"), loadRow);

    auto *ctrlRow = new QHBoxLayout();
    m_dishStartBtn = new QPushButton(QStringLiteral("远程启动洗碗机"), box);
    m_dishStartBtn->setProperty("success", true);
    auto *stopBtn = new QPushButton(QStringLiteral("停止清洗"), box);
    stopBtn->setProperty("danger", true);
    ctrlRow->addWidget(m_dishStartBtn);
    ctrlRow->addWidget(stopBtn);
    form->addRow(ctrlRow);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(loadBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_dishwasher"), {
            {QStringLiteral("dishes_loaded"), true}
        });
    });
    connect(unloadBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_dishwasher"), {
            {QStringLiteral("dishes_loaded"), false}
        });
    });
    connect(m_dishStartBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_dishwasher"), {
            {QStringLiteral("power"), true},
            {QStringLiteral("mode"), m_dishModeCombo->currentData().toString()}
        });
    });
    connect(stopBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_dishwasher"), {
            {QStringLiteral("power"), false}
        });
    });
}

void DeviceControlPage::buildRiceCookerPanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("厨房智能电饭煲远程加热控制"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_cookerStageLabel = new QLabel(QStringLiteral("当前阶段: 待机"), box);
    m_cookerStageLabel->setStyleSheet(QStringLiteral("font-weight: 700; color: #334155;"));
    form->addRow(QStringLiteral("运行阶段:"), m_cookerStageLabel);

    m_cookerTempBar = new QProgressBar(box);
    m_cookerTempBar->setRange(20, 105);
    m_cookerTempBar->setValue(26);
    m_cookerTempBar->setFormat(QStringLiteral("内胆温度 26.5 ℃"));
    form->addRow(QStringLiteral("实时锅温:"), m_cookerTempBar);

    m_cookerModeCombo = new QComboBox(box);
    m_cookerModeCombo->addItem(QStringLiteral("精煮饭 (30 分钟)"), QStringLiteral("cook"));
    m_cookerModeCombo->addItem(QStringLiteral("快煮饭 (20 分钟)"), QStringLiteral("quick_cook"));
    m_cookerModeCombo->addItem(QStringLiteral("营养煮粥 (45 分钟)"), QStringLiteral("porridge"));
    m_cookerModeCombo->addItem(QStringLiteral("恒温保温 (65℃)"), QStringLiteral("keep_warm"));
    form->addRow(QStringLiteral("烹饪模式:"), m_cookerModeCombo);

    m_cookerStatsLabel = new QLabel(QStringLiteral("剩余时间: 0 min | 实时功率: 1.5 W"), box);
    m_cookerStatsLabel->setStyleSheet(QStringLiteral("color: #1d4ed8; font-weight: 600;"));
    form->addRow(QStringLiteral("运行参数:"), m_cookerStatsLabel);

    auto *btnRow = new QHBoxLayout();
    auto *startBtn = new QPushButton(QStringLiteral("远程启动加热"), box);
    startBtn->setProperty("success", true);
    auto *warmBtn = new QPushButton(QStringLiteral("切换保温"), box);
    warmBtn->setProperty("secondary", true);
    auto *stopBtn = new QPushButton(QStringLiteral("停止加热"), box);
    stopBtn->setProperty("danger", true);
    btnRow->addWidget(startBtn);
    btnRow->addWidget(warmBtn);
    btnRow->addWidget(stopBtn);
    form->addRow(btnRow);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(startBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_cooker"), {
            {QStringLiteral("power"), true},
            {QStringLiteral("mode"), m_cookerModeCombo->currentData().toString()}
        });
    });
    connect(warmBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_cooker"), {
            {QStringLiteral("power"), true},
            {QStringLiteral("mode"), QStringLiteral("keep_warm")}
        });
    });
    connect(stopBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_cooker"), {
            {QStringLiteral("power"), false}
        });
    });
}

void DeviceControlPage::buildFridgePanel()
{
    auto *page = new QWidget(m_controlStack);
    auto *lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 4, 0, 0);

    auto *box = new QGroupBox(QStringLiteral("厨房智能冰箱温控与模式调节"), page);
    auto *form = new QFormLayout(box);
    form->setSpacing(10);

    m_fridgePowerChk = new QCheckBox(QStringLiteral("开启冰箱制冷运行"), box);
    form->addRow(QStringLiteral("电源开关:"), m_fridgePowerChk);

    m_fridgeTempSpin = new QDoubleSpinBox(box);
    m_fridgeTempSpin->setRange(2.0, 8.0);
    m_fridgeTempSpin->setSingleStep(0.5);
    m_fridgeTempSpin->setValue(4.0);
    m_fridgeTempSpin->setSuffix(QStringLiteral(" ℃"));
    form->addRow(QStringLiteral("冷藏室温度:"), m_fridgeTempSpin);

    m_freezerTempSpin = new QDoubleSpinBox(box);
    m_freezerTempSpin->setRange(-24.0, -16.0);
    m_freezerTempSpin->setSingleStep(1.0);
    m_freezerTempSpin->setValue(-18.0);
    m_freezerTempSpin->setSuffix(QStringLiteral(" ℃"));
    form->addRow(QStringLiteral("冷冻室温度:"), m_freezerTempSpin);

    m_fridgeModeCombo = new QComboBox(box);
    m_fridgeModeCombo->addItem(QStringLiteral("智能模式 (smart)"), QStringLiteral("smart"));
    m_fridgeModeCombo->addItem(QStringLiteral("节能模式 (eco)"), QStringLiteral("eco"));
    m_fridgeModeCombo->addItem(QStringLiteral("速冷模式 (quick_cool)"), QStringLiteral("quick_cool"));
    m_fridgeModeCombo->addItem(QStringLiteral("假日模式 (holiday)"), QStringLiteral("holiday"));
    form->addRow(QStringLiteral("运行模式:"), m_fridgeModeCombo);

    m_fridgeStatsLabel = new QLabel(QStringLiteral("实时功率: 88.0 W | 累计运行: 128.0 h"), box);
    m_fridgeStatsLabel->setStyleSheet(QStringLiteral("color: #1d4ed8; font-weight: 600;"));
    form->addRow(QStringLiteral("运行参数:"), m_fridgeStatsLabel);

    auto *applyBtn = new QPushButton(QStringLiteral("下发冰箱温控与模式设置"), box);
    form->addRow(applyBtn);

    lay->addWidget(box);
    lay->addStretch();
    m_controlStack->addWidget(page);

    connect(applyBtn, &QPushButton::clicked, this, [this]() {
        if (m_selectedDeviceId.isEmpty()) return;
        m_controller->sendDeviceCommand(m_selectedDeviceId, QStringLiteral("set_fridge"), {
            {QStringLiteral("power"), m_fridgePowerChk->isChecked()},
            {QStringLiteral("fridge_temp"), m_fridgeTempSpin->value()},
            {QStringLiteral("freezer_temp"), m_freezerTempSpin->value()},
            {QStringLiteral("mode"), m_fridgeModeCombo->currentData().toString()}
        });
    });
}

void DeviceControlPage::syncAllDevices()
{
    m_model.setDevices(m_controller->allDevices());
    refreshRoomCombo();
    if (!m_selectedDeviceId.isEmpty()) {
        const DeviceInfo d = m_controller->deviceById(m_selectedDeviceId);
        if (!d.deviceId.isEmpty()) updateDetailPanel(d);
    }
}

void DeviceControlPage::onDeviceUpdated(const DeviceInfo &device)
{
    m_model.upsertDevice(device);
    if (device.deviceId == m_selectedDeviceId) {
        updateDetailPanel(device);
    }
}

void DeviceControlPage::onSelectionChanged()
{
    const auto indexes = m_tableView->selectionModel()->selectedRows();
    if (indexes.isEmpty()) return;
    const QModelIndex srcIdx = m_proxyModel.mapToSource(indexes.first());
    const DeviceInfo d = m_model.deviceAt(srcIdx.row());
    m_selectedDeviceId = d.deviceId;
    updateDetailPanel(d);
}

void DeviceControlPage::onCommandFeedback(qint64, const QString &deviceId, const QString &status, const QString &message)
{
    if (!m_selectedDeviceId.isEmpty() && deviceId != m_selectedDeviceId) return;
    m_feedbackLabel->setText(message);
    if (status == QStringLiteral("ok")) {
        m_feedbackLabel->setStyleSheet(QStringLiteral("background: #dcfce7; border: 1px solid #86efac; border-radius: 6px; padding: 8px; color: #166534; font-weight: 600;"));
    } else if (status == QStringLiteral("busy") || status == QStringLiteral("pending")) {
        m_feedbackLabel->setStyleSheet(QStringLiteral("background: #fef3c7; border: 1px solid #fcd34d; border-radius: 6px; padding: 8px; color: #92400e; font-weight: 600;"));
    } else {
        m_feedbackLabel->setStyleSheet(QStringLiteral("background: #fee2e2; border: 1px solid #fca5a5; border-radius: 6px; padding: 8px; color: #991b1b; font-weight: 600;"));
    }
}

void DeviceControlPage::refreshRoomCombo()
{
    const QString prev = m_roomFilter->currentText();
    const QStringList rooms = m_controller->allRooms();
    m_roomFilter->blockSignals(true);
    m_roomFilter->clear();
    m_roomFilter->addItem(QStringLiteral("全部房间"));
    for (const auto &r : rooms) m_roomFilter->addItem(r);
    const int idx = m_roomFilter->findText(prev);
    m_roomFilter->setCurrentIndex(idx >= 0 ? idx : 0);
    m_roomFilter->blockSignals(false);
}

void DeviceControlPage::updateDetailPanel(const DeviceInfo &d)
{
    m_detailDot->setStatus(d.status);
    m_detailName->setText(d.name);
    if (!d.isControllableAppliance()) {
        m_detailPowerBadge->setText(QStringLiteral("传感器 · %1").arg(d.powerStateText()));
        m_detailPowerBadge->setStyleSheet(QStringLiteral("padding: 3px 10px; border-radius: 10px; background: #dbeafe; color: #1d4ed8; font-size: 12px; font-weight: 600;"));
    } else if (d.isApplianceOn()) {
        m_detailPowerBadge->setText(QStringLiteral("当前状态：%1").arg(d.powerStateText()));
        m_detailPowerBadge->setStyleSheet(QStringLiteral("padding: 3px 10px; border-radius: 10px; background: #dcfce7; color: #15803d; font-size: 12px; font-weight: 700;"));
    } else {
        m_detailPowerBadge->setText(QStringLiteral("当前状态：%1").arg(d.powerStateText()));
        m_detailPowerBadge->setStyleSheet(QStringLiteral("padding: 3px 10px; border-radius: 10px; background: #f1f5f9; color: #64748b; font-size: 12px; font-weight: 600;"));
    }
    m_detailMeta->setText(QStringLiteral("ID: %1 | 房间: %2 | 类型: %3 | 信号: %4 dBm | 健康度: %5%")
                              .arg(d.deviceId, d.room, deviceTypeDisplayName(d.type))
                              .arg(d.rssi).arg(d.healthScore));

    if (d.type == DeviceType::Light) {
        m_controlStack->setCurrentIndex(1);
        m_lightPowerChk->setChecked(d.state.value(QStringLiteral("power")).toBool(false));
        const int br = d.state.value(QStringLiteral("brightness")).toInt(0);
        m_lightBrightSlider->setValue(br);
        m_lightBrightVal->setText(QStringLiteral("%1%").arg(br));
        const int ct = d.state.value(QStringLiteral("color_temp")).toInt(4000);
        m_lightColorSlider->setValue(ct);
        m_lightColorVal->setText(QStringLiteral("%1K").arg(ct));
        const double pw = d.state.value(QStringLiteral("power_w")).toDouble(0.0);
        m_lightStatsLabel->setText(QStringLiteral("累计运行: %1 h | 当前功率: %2 W")
                                       .arg(d.runtimeHours, 0, 'f', 2).arg(pw, 0, 'f', 1));
    } else if (d.type == DeviceType::Curtain) {
        m_controlStack->setCurrentIndex(2);
        const int pos = d.state.value(QStringLiteral("position")).toInt(0);
        m_curtainPosBar->setValue(pos);
        const QString motor = d.state.value(QStringLiteral("motor_state")).toString(QStringLiteral("idle"));
        m_curtainMotorLabel->setText(QStringLiteral("电机状态机: %1").arg(motor));
        m_curtainMotorLabel->setStyleSheet(motor == QStringLiteral("moving")
            ? QStringLiteral("font-weight: 700; color: #b45309;")
            : QStringLiteral("font-weight: 600; color: #15803d;"));
    } else if (d.type == DeviceType::AirConditioner) {
        m_controlStack->setCurrentIndex(3);
        m_acPowerChk->setChecked(d.state.value(QStringLiteral("power")).toBool(false));
        m_acTempSpin->setValue(d.state.value(QStringLiteral("target_temp")).toDouble(25.0));
        const int mIdx = m_acModeCombo->findData(d.state.value(QStringLiteral("mode")).toString(QStringLiteral("cool")));
        if (mIdx >= 0) m_acModeCombo->setCurrentIndex(mIdx);
        const int fIdx = m_acFanCombo->findData(d.state.value(QStringLiteral("fan_speed")).toString(QStringLiteral("auto")));
        if (fIdx >= 0) m_acFanCombo->setCurrentIndex(fIdx);
        m_acStatsLabel->setText(QStringLiteral("累计运行: %1 h | 实时功率: %2 W")
                                    .arg(d.runtimeHours, 0, 'f', 2)
                                    .arg(d.state.value(QStringLiteral("power_w")).toDouble(0.0), 0, 'f', 1));
    } else if (d.type == DeviceType::Fan) {
        m_controlStack->setCurrentIndex(4);
        m_fanPowerChk->setChecked(d.state.value(QStringLiteral("power")).toBool(false));
        m_fanSpeedSpin->setValue(qBound(1, d.state.value(QStringLiteral("speed")).toInt(1), 3));
        m_fanStatsLabel->setText(QStringLiteral("实时功率: %1 W")
                                     .arg(d.state.value(QStringLiteral("power_w")).toDouble(0.0), 0, 'f', 1));
    } else if (d.type == DeviceType::EnvSensor) {
        m_controlStack->setCurrentIndex(5);
        const double t = d.state.value(QStringLiteral("temperature")).toDouble(0.0);
        const double h = d.state.value(QStringLiteral("humidity")).toDouble(0.0);
        const double lux = d.state.value(QStringLiteral("illuminance")).toDouble(0.0);
        m_sensorMetric1Title->setText(QStringLiteral("实时温度:"));
        m_sensorMetric1Bar->setRange(0, 50);
        m_sensorMetric1Bar->setValue(qBound(0, qRound(t), 50));
        m_sensorMetric1Bar->setFormat(QStringLiteral("%1 ℃").arg(t, 0, 'f', 1));

        m_sensorMetric2Title->setText(QStringLiteral("相对湿度:"));
        m_sensorMetric2Bar->setRange(0, 100);
        m_sensorMetric2Bar->setValue(qBound(0, qRound(h), 100));
        m_sensorMetric2Bar->setFormat(QStringLiteral("%1 %RH").arg(h, 0, 'f', 1));

        m_sensorMetric3Title->setText(QStringLiteral("光照强度:"));
        m_sensorMetric3Bar->setRange(0, 1000);
        m_sensorMetric3Bar->setValue(qBound(0, qRound(lux), 1000));
        m_sensorMetric3Bar->setFormat(QStringLiteral("%1 lx").arg(lux, 0, 'f', 0));

        QString comfort = QStringLiteral("室内环境舒适");
        if (t > 28.0) comfort = QStringLiteral("偏热 (>28℃)，建议开启空调或触发自动制冷");
        else if (lux < 180.0) comfort = QStringLiteral("光照偏暗 (<180 lx)，建议补光照明");
        else if (h > 70.0) comfort = QStringLiteral("湿度偏高 (>70%RH)，建议除湿通风");
        m_sensorComfortLabel->setText(QStringLiteral("综合评价：%1").arg(comfort));
    } else if (d.type == DeviceType::PowerMeter) {
        m_controlStack->setCurrentIndex(5);
        const double p = d.state.value(QStringLiteral("power_w")).toDouble(0.0);
        const double v = d.state.value(QStringLiteral("voltage_v")).toDouble(220.0);
        const double c = d.state.value(QStringLiteral("current_a")).toDouble(0.0);
        const double limit = m_controller->overloadThresholdW();
        m_sensorMetric1Title->setText(QStringLiteral("实时功率:"));
        m_sensorMetric1Bar->setRange(0, qMax(100, qRound(limit * 1.2)));
        m_sensorMetric1Bar->setValue(qBound(0, qRound(p), m_sensorMetric1Bar->maximum()));
        m_sensorMetric1Bar->setFormat(QStringLiteral("%1 W").arg(p, 0, 'f', 1));

        m_sensorMetric2Title->setText(QStringLiteral("线路电压:"));
        m_sensorMetric2Bar->setRange(180, 260);
        m_sensorMetric2Bar->setValue(qBound(180, qRound(v), 260));
        m_sensorMetric2Bar->setFormat(QStringLiteral("%1 V").arg(v, 0, 'f', 1));

        m_sensorMetric3Title->setText(QStringLiteral("负载电流:"));
        m_sensorMetric3Bar->setRange(0, 200);
        m_sensorMetric3Bar->setValue(qBound(0, qRound(c * 10.0), 200));
        m_sensorMetric3Bar->setFormat(QStringLiteral("%1 A").arg(c, 0, 'f', 2));

        m_sensorComfortLabel->setText(p > limit
            ? QStringLiteral("警告：当前功率超过安全阈值 %1 W！累计用电 %2 kWh").arg(limit, 0, 'f', 0).arg(d.energyKwh, 0, 'f', 3)
            : QStringLiteral("用电安全正常（阈值 %1 W），累计用电 %2 kWh").arg(limit, 0, 'f', 0).arg(d.energyKwh, 0, 'f', 3));
    } else if (d.type == DeviceType::PlantMonitor) {
        m_controlStack->setCurrentIndex(6);
        const double soil = d.state.value(QStringLiteral("soil_moisture")).toDouble(0.0);
        const bool pump = d.state.value(QStringLiteral("pump_on")).toBool(false);
        const QString prof = d.state.value(QStringLiteral("plant_profile")).toString(QStringLiteral("通用绿植"));
        m_plantSoilBar->setValue(qBound(0, qRound(soil), 100));
        m_plantSoilBar->setFormat(QStringLiteral("土壤湿度 %1%").arg(soil, 0, 'f', 1));
        m_plantStatusLabel->setText(QStringLiteral("水泵: %1 | 养护模板: %2")
                                        .arg(pump ? QStringLiteral("正在灌溉") : QStringLiteral("待机"), prof));
    } else if (d.type == DeviceType::WaterTank) {
        m_controlStack->setCurrentIndex(7);
        const double lvl = d.state.value(QStringLiteral("water_level")).toDouble(0.0);
        const bool pump = d.state.value(QStringLiteral("pump_on")).toBool(false);
        m_waterLevelBar->setValue(qBound(0, qRound(lvl), 100));
        m_waterLevelBar->setFormat(QStringLiteral("水位 %1%").arg(lvl, 0, 'f', 1));
        m_waterPumpLabel->setText(QStringLiteral("补水泵: %1 | 低位告警<20% / 满水自动停泵>95%")
                                      .arg(pump ? QStringLiteral("运行中") : QStringLiteral("已停止")));
    } else if (d.type == DeviceType::PetFeeder) {
        m_controlStack->setCurrentIndex(8);
        const double food = d.state.value(QStringLiteral("pet_food_level")).toDouble(0.0);
        const int cnt = d.state.value(QStringLiteral("feed_count_today")).toInt(0);
        const QString pet = d.state.value(QStringLiteral("pet_name")).toString(QStringLiteral("宠物"));
        m_petFoodBar->setValue(qBound(0, qRound(food), 100));
        m_petFoodBar->setFormat(QStringLiteral("余粮 %1%").arg(food, 0, 'f', 1));
        m_petInfoLabel->setText(QStringLiteral("宠物档案: %1 | 今日累计投喂 %2 次").arg(pet).arg(cnt));
    } else if (d.type == DeviceType::Dishwasher) {
        m_controlStack->setCurrentIndex(9);
        const bool loaded = d.state.value(QStringLiteral("dishes_loaded")).toBool(false);
        const bool on = d.state.value(QStringLiteral("power")).toBool(false);
        const QString mode = d.state.value(QStringLiteral("mode")).toString(QStringLiteral("standard"));
        const int rem = d.state.value(QStringLiteral("remaining_min")).toInt(0);
        const double pw = d.state.value(QStringLiteral("power_w")).toDouble(2.0);
        m_dishLoadedLabel->setText(loaded
            ? QStringLiteral("已放入碗筷（允许远程启动清洗）")
            : QStringLiteral("未放入碗筷（请先放入碗筷后再远程启动）"));
        m_dishLoadedLabel->setStyleSheet(loaded
            ? QStringLiteral("font-weight: 700; color: #15803d;")
            : QStringLiteral("font-weight: 600; color: #b45309;"));
        m_dishStatusLabel->setText(on
            ? QStringLiteral("运行中(%1) | 剩余 %2 min | 功率 %3 W").arg(mode).arg(rem).arg(pw, 0, 'f', 1)
            : QStringLiteral("待机中 | 累计运行 %1 h | 功率 %2 W").arg(d.runtimeHours, 0, 'f', 1).arg(pw, 0, 'f', 1));
        const int mIdx = m_dishModeCombo->findData(mode);
        if (mIdx >= 0) m_dishModeCombo->setCurrentIndex(mIdx);
    } else if (d.type == DeviceType::RiceCooker) {
        m_controlStack->setCurrentIndex(10);
        const bool on = d.state.value(QStringLiteral("power")).toBool(false);
        const QString stage = d.state.value(QStringLiteral("stage")).toString(QStringLiteral("idle"));
        const QString mode = d.state.value(QStringLiteral("mode")).toString(QStringLiteral("cook"));
        const double temp = d.state.value(QStringLiteral("inner_temp")).toDouble(26.5);
        const int rem = d.state.value(QStringLiteral("remaining_min")).toInt(0);
        const double pw = d.state.value(QStringLiteral("power_w")).toDouble(1.5);
        if (!on) {
            m_cookerStageLabel->setText(QStringLiteral("当前阶段: 已关闭 / 待机"));
            m_cookerStageLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #64748b;"));
        } else if (stage == QStringLiteral("keep_warm")) {
            m_cookerStageLabel->setText(QStringLiteral("当前阶段: 保温中 (65℃ 恒温)"));
            m_cookerStageLabel->setStyleSheet(QStringLiteral("font-weight: 700; color: #d97706;"));
        } else {
            m_cookerStageLabel->setText(QStringLiteral("当前阶段: 远程加热煮饭中 (%1)").arg(mode));
            m_cookerStageLabel->setStyleSheet(QStringLiteral("font-weight: 700; color: #dc2626;"));
        }
        m_cookerTempBar->setValue(qBound(20, qRound(temp), 105));
        m_cookerTempBar->setFormat(QStringLiteral("内胆温度 %1 ℃").arg(temp, 0, 'f', 1));
        m_cookerStatsLabel->setText(QStringLiteral("剩余时间: %1 min | 实时功率: %2 W | 累计 %3 h")
                                         .arg(rem).arg(pw, 0, 'f', 1).arg(d.runtimeHours, 0, 'f', 1));
        const int mIdx = m_cookerModeCombo->findData(mode);
        if (mIdx >= 0) m_cookerModeCombo->setCurrentIndex(mIdx);
    } else if (d.type == DeviceType::Fridge) {
        m_controlStack->setCurrentIndex(11);
        m_fridgePowerChk->setChecked(d.state.value(QStringLiteral("power")).toBool(true));
        m_fridgeTempSpin->setValue(d.state.value(QStringLiteral("fridge_temp")).toDouble(4.0));
        m_freezerTempSpin->setValue(d.state.value(QStringLiteral("freezer_temp")).toDouble(-18.0));
        const int mIdx = m_fridgeModeCombo->findData(d.state.value(QStringLiteral("mode")).toString(QStringLiteral("smart")));
        if (mIdx >= 0) m_fridgeModeCombo->setCurrentIndex(mIdx);
        const double pw = d.state.value(QStringLiteral("power_w")).toDouble(88.0);
        m_fridgeStatsLabel->setText(QStringLiteral("实时功率: %1 W | 累计运行: %2 h")
                                        .arg(pw, 0, 'f', 1).arg(d.runtimeHours, 0, 'f', 1));
    } else {
        m_controlStack->setCurrentIndex(0);
        m_genericInfoLabel->setText(QStringLiteral("设备实时状态摘要：\n%1\n\n（更多专属控制面板将在后续模块中持续装配）")
                                        .arg(d.summaryText()));
    }
}

} // namespace SmartHome
