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
    m_tableView->setColumnWidth(DeviceTableModel::ColStatus, 86);
    m_tableView->setColumnWidth(DeviceTableModel::ColName, 145);
    m_tableView->setColumnWidth(DeviceTableModel::ColRoom, 78);
    m_tableView->setColumnWidth(DeviceTableModel::ColType, 115);
    m_tableView->setColumnWidth(DeviceTableModel::ColHealth, 70);
    m_tableView->setColumnWidth(DeviceTableModel::ColLastSeen, 86);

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
    hdrRow->addWidget(m_detailDot);
    hdrRow->addWidget(m_detailName, 1);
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

    buildLightPanel();   // Page 1
    buildCurtainPanel(); // Page 2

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
    } else {
        m_controlStack->setCurrentIndex(0);
        m_genericInfoLabel->setText(QStringLiteral("设备实时状态摘要：\n%1\n\n（更多专属控制面板将在后续模块中持续装配）")
                                        .arg(d.summaryText()));
    }
}

} // namespace SmartHome
