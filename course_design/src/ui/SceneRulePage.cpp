#include "ui/SceneRulePage.h"

#include <QCheckBox>
#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QUuid>
#include <QVBoxLayout>

namespace SmartHome {

SceneRulePage::SceneRulePage(SmartHomeController *controller, QWidget *parent)
    : QWidget(parent)
    , m_controller(controller)
{
    setupUi();

    connect(m_controller, &SmartHomeController::scenesChanged, this, &SceneRulePage::refreshScenes);
    connect(m_controller, &SmartHomeController::rulesChanged, this, &SceneRulePage::refreshRules);
    connect(m_controller, &SmartHomeController::devicesChanged, this, &SceneRulePage::refreshDeviceChoices);
    connect(m_controller, &SmartHomeController::sceneExecutionUpdated, this, &SceneRulePage::onSceneExecutionUpdated);
    connect(m_controller, &SmartHomeController::ruleTriggered, this, &SceneRulePage::onRuleTriggered);

    refreshDeviceChoices();
    refreshScenes();
    refreshRules();
}

void SceneRulePage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(buildSceneTab(), QStringLiteral("场景一键联动与自定义编辑"));
    m_tabs->addTab(buildRuleTab(), QStringLiteral("自动化联动规则与定时任务"));
    root->addWidget(m_tabs);
}

QWidget *SceneRulePage::buildSceneTab()
{
    auto *tab = new QWidget(m_tabs);
    auto *root = new QHBoxLayout(tab);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(14);

    // Left: Scene List & Actions
    auto *leftBox = new QGroupBox(QStringLiteral("场景列表与指令清单"), tab);
    auto *leftLay = new QVBoxLayout(leftBox);

    m_sceneList = new QListWidget(leftBox);
    m_sceneList->setMaximumHeight(180);
    leftLay->addWidget(m_sceneList);

    m_sceneDescLabel = new QLabel(QStringLiteral("请选择一个场景查看动作明细"), leftBox);
    m_sceneDescLabel->setWordWrap(true);
    m_sceneDescLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    leftLay->addWidget(m_sceneDescLabel);

    auto *btnRow = new QHBoxLayout();
    auto *execBtn = new QPushButton(QStringLiteral("一键执行选中场景"), leftBox);
    execBtn->setProperty("success", true);
    auto *editBtn = new QPushButton(QStringLiteral("修改选中场景"), leftBox);
    editBtn->setProperty("secondary", true);
    auto *delBtn = new QPushButton(QStringLiteral("删除自定义场景"), leftBox);
    delBtn->setProperty("danger", true);
    btnRow->addWidget(execBtn);
    btnRow->addWidget(editBtn);
    btnRow->addWidget(delBtn);
    leftLay->addLayout(btnRow);

    m_sceneActionsTable = new QTableWidget(leftBox);
    m_sceneActionsTable->setColumnCount(3);
    m_sceneActionsTable->setHorizontalHeaderLabels({QStringLiteral("目标设备ID"), QStringLiteral("命令"), QStringLiteral("参数JSON")});
    m_sceneActionsTable->horizontalHeader()->setStretchLastSection(true);
    m_sceneActionsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_sceneActionsTable->verticalHeader()->setVisible(false);
    leftLay->addWidget(m_sceneActionsTable, 1);

    auto *logLabel = new QLabel(QStringLiteral("场景批量执行回执追踪："), leftBox);
    logLabel->setStyleSheet(QStringLiteral("font-weight: 600;"));
    m_sceneExecLog = new QPlainTextEdit(leftBox);
    m_sceneExecLog->setReadOnly(true);
    m_sceneExecLog->setMaximumHeight(130);
    leftLay->addWidget(logLabel);
    leftLay->addWidget(m_sceneExecLog);

    // Right: Scene Builder & Editor (supports both new and existing scenes)
    m_sceneEditorBox = new QGroupBox(QStringLiteral("新建场景（或点击左侧“修改选中场景”）"), tab);
    auto *rightLay = new QVBoxLayout(m_sceneEditorBox);
    auto *form = new QFormLayout();

    m_newSceneNameEdit = new QLineEdit(m_sceneEditorBox);
    m_newSceneNameEdit->setPlaceholderText(QStringLiteral("例如：观影模式 / 午休模式"));
    m_newSceneDescEdit = new QLineEdit(m_sceneEditorBox);
    m_newSceneDescEdit->setPlaceholderText(QStringLiteral("简要描述场景效果"));
    form->addRow(QStringLiteral("场景名称:"), m_newSceneNameEdit);
    form->addRow(QStringLiteral("场景说明:"), m_newSceneDescEdit);

    m_actionDeviceCombo = new QComboBox(m_sceneEditorBox);
    m_actionPresetCombo = new QComboBox(m_sceneEditorBox);
    m_actionPresetCombo->addItem(QStringLiteral("开灯 80%"), QStringLiteral("set_light|{\"power\":true,\"brightness\":80}"));
    m_actionPresetCombo->addItem(QStringLiteral("开夜灯 20%"), QStringLiteral("set_light|{\"power\":true,\"brightness\":20}"));
    m_actionPresetCombo->addItem(QStringLiteral("关灯"), QStringLiteral("set_light|{\"power\":false,\"brightness\":0}"));
    m_actionPresetCombo->addItem(QStringLiteral("窗帘全开 100%"), QStringLiteral("set_position|{\"position\":100}"));
    m_actionPresetCombo->addItem(QStringLiteral("窗帘半开 50%"), QStringLiteral("set_position|{\"position\":50}"));
    m_actionPresetCombo->addItem(QStringLiteral("窗帘全关 0%"), QStringLiteral("set_position|{\"position\":0}"));
    m_actionPresetCombo->addItem(QStringLiteral("空调制冷 25℃"), QStringLiteral("set_ac|{\"power\":true,\"target_temp\":25,\"mode\":\"cool\"}"));
    m_actionPresetCombo->addItem(QStringLiteral("关闭空调"), QStringLiteral("set_ac|{\"power\":false}"));
    m_actionPresetCombo->addItem(QStringLiteral("开启风扇 2档"), QStringLiteral("set_fan|{\"power\":true,\"speed\":2}"));
    m_actionPresetCombo->addItem(QStringLiteral("关闭风扇"), QStringLiteral("set_fan|{\"power\":false,\"speed\":0}"));
    m_actionPresetCombo->addItem(QStringLiteral("植物灌溉 5秒"), QStringLiteral("irrigate|{\"pump_on\":true,\"duration_sec\":5}"));
    m_actionPresetCombo->addItem(QStringLiteral("宠物投喂 30g"), QStringLiteral("feed|{\"grams\":30}"));
    m_actionPresetCombo->addItem(QStringLiteral("洗碗机标准洗"), QStringLiteral("set_dishwasher|{\"power\":true,\"mode\":\"standard\"}"));
    m_actionPresetCombo->addItem(QStringLiteral("电饭煲远程加热煮饭"), QStringLiteral("set_cooker|{\"power\":true,\"mode\":\"cook\"}"));
    m_actionPresetCombo->addItem(QStringLiteral("电饭煲切换保温"), QStringLiteral("set_cooker|{\"power\":true,\"mode\":\"keep_warm\"}"));
    m_actionPresetCombo->addItem(QStringLiteral("冰箱节能模式 (4℃/-18℃)"), QStringLiteral("set_fridge|{\"power\":true,\"mode\":\"eco\",\"fridge_temp\":4,\"freezer_temp\":-18}"));
    m_actionPresetCombo->addItem(QStringLiteral("冰箱速冷模式 (2℃/-22℃)"), QStringLiteral("set_fridge|{\"power\":true,\"mode\":\"quick_cool\",\"fridge_temp\":2,\"freezer_temp\":-22}"));
    m_actionPresetCombo->addItem(QStringLiteral("冰箱假日模式 (8℃/-18℃)"), QStringLiteral("set_fridge|{\"power\":true,\"mode\":\"holiday\",\"fridge_temp\":8,\"freezer_temp\":-18}"));

    form->addRow(QStringLiteral("目标设备:"), m_actionDeviceCombo);
    form->addRow(QStringLiteral("预设动作:"), m_actionPresetCombo);
    rightLay->addLayout(form);

    auto *addActRow = new QHBoxLayout();
    auto *addActBtn = new QPushButton(QStringLiteral("+ 添加动作"), m_sceneEditorBox);
    addActBtn->setProperty("secondary", true);
    auto *remActBtn = new QPushButton(QStringLiteral("- 删除选中动作"), m_sceneEditorBox);
    remActBtn->setProperty("secondary", true);
    auto *clearActBtn = new QPushButton(QStringLiteral("清空草稿"), m_sceneEditorBox);
    clearActBtn->setProperty("secondary", true);
    addActRow->addWidget(addActBtn);
    addActRow->addWidget(remActBtn);
    addActRow->addWidget(clearActBtn);
    rightLay->addLayout(addActRow);

    m_draftActionList = new QListWidget(m_sceneEditorBox);
    rightLay->addWidget(m_draftActionList, 1);

    auto *saveRow = new QHBoxLayout();
    m_saveSceneBtn = new QPushButton(QStringLiteral("保存为新场景"), m_sceneEditorBox);
    m_cancelEditBtn = new QPushButton(QStringLiteral("取消修改"), m_sceneEditorBox);
    m_cancelEditBtn->setProperty("secondary", true);
    m_cancelEditBtn->setVisible(false);
    saveRow->addWidget(m_saveSceneBtn, 1);
    saveRow->addWidget(m_cancelEditBtn);
    rightLay->addLayout(saveRow);

    root->addWidget(leftBox, 3);
    root->addWidget(m_sceneEditorBox, 2);

    connect(m_sceneList, &QListWidget::currentRowChanged, this, &SceneRulePage::onSceneSelected);
    connect(m_sceneList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) { onEditSelectedScene(); });
    connect(execBtn, &QPushButton::clicked, this, &SceneRulePage::onExecuteSelectedScene);
    connect(editBtn, &QPushButton::clicked, this, &SceneRulePage::onEditSelectedScene);
    connect(delBtn, &QPushButton::clicked, this, &SceneRulePage::onDeleteSelectedScene);
    connect(addActBtn, &QPushButton::clicked, this, &SceneRulePage::onAddDraftAction);
    connect(remActBtn, &QPushButton::clicked, this, &SceneRulePage::onRemoveDraftAction);
    connect(clearActBtn, &QPushButton::clicked, this, [this]() {
        m_draftActions.clear();
        m_draftActionList->clear();
    });
    connect(m_saveSceneBtn, &QPushButton::clicked, this, &SceneRulePage::onSaveCustomScene);
    connect(m_cancelEditBtn, &QPushButton::clicked, this, &SceneRulePage::onResetSceneEditor);

    return tab;
}

QWidget *SceneRulePage::buildRuleTab()
{
    auto *tab = new QWidget(m_tabs);
    auto *root = new QHBoxLayout(tab);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(14);

    // Left: Active Rules Table + Trigger Log
    auto *leftBox = new QGroupBox(QStringLiteral("已配置的自动化规则与定时任务"), tab);
    auto *leftLay = new QVBoxLayout(leftBox);

    m_ruleTable = new QTableWidget(leftBox);
    m_ruleTable->setColumnCount(6);
    m_ruleTable->setHorizontalHeaderLabels({
        QStringLiteral("启用"), QStringLiteral("规则名称"), QStringLiteral("触发条件"),
        QStringLiteral("冷却(秒)"), QStringLiteral("目标设备"), QStringLiteral("执行命令")
    });
    m_ruleTable->horizontalHeader()->setStretchLastSection(true);
    m_ruleTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ruleTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ruleTable->verticalHeader()->setVisible(false);
    m_ruleTable->setColumnWidth(0, 56);
    m_ruleTable->setColumnWidth(1, 150);
    m_ruleTable->setColumnWidth(2, 185);
    m_ruleTable->setColumnWidth(3, 72);
    m_ruleTable->setColumnWidth(4, 130);
    leftLay->addWidget(m_ruleTable, 2);

    auto *delRuleBtn = new QPushButton(QStringLiteral("删除选中规则"), leftBox);
    delRuleBtn->setProperty("danger", true);
    delRuleBtn->setMaximumWidth(140);
    leftLay->addWidget(delRuleBtn);

    auto *trigLbl = new QLabel(QStringLiteral("规则实时触发记录："), leftBox);
    trigLbl->setStyleSheet(QStringLiteral("font-weight: 600;"));
    m_ruleTriggerLog = new QPlainTextEdit(leftBox);
    m_ruleTriggerLog->setReadOnly(true);
    m_ruleTriggerLog->setMaximumHeight(140);
    leftLay->addWidget(trigLbl);
    leftLay->addWidget(m_ruleTriggerLog);

    // Right: Add Rule Form
    auto *rightBox = new QGroupBox(QStringLiteral("新增联动规则 / 定时任务"), tab);
    auto *rightLay = new QVBoxLayout(rightBox);
    auto *form = new QFormLayout();
    form->setSpacing(9);

    m_ruleNameEdit = new QLineEdit(rightBox);
    m_ruleNameEdit->setPlaceholderText(QStringLiteral("例如：书房高温自动开风扇"));
    form->addRow(QStringLiteral("规则名称:"), m_ruleNameEdit);

    m_ruleTriggerTypeCombo = new QComboBox(rightBox);
    m_ruleTriggerTypeCombo->addItem(QStringLiteral("环境/传感器阈值触发"), QStringLiteral("threshold"));
    m_ruleTriggerTypeCombo->addItem(QStringLiteral("每日定时任务触发"), QStringLiteral("schedule"));
    form->addRow(QStringLiteral("触发类型:"), m_ruleTriggerTypeCombo);

    m_ruleRoomCombo = new QComboBox(rightBox);
    m_ruleRoomCombo->addItems({QStringLiteral("全部房间"), QStringLiteral("客厅"), QStringLiteral("卧室"), QStringLiteral("书房"), QStringLiteral("阳台"), QStringLiteral("厨房")});
    form->addRow(QStringLiteral("监测房间:"), m_ruleRoomCombo);

    m_ruleMetricCombo = new QComboBox(rightBox);
    m_ruleMetricCombo->addItem(QStringLiteral("温度 (℃)"), QStringLiteral("temperature"));
    m_ruleMetricCombo->addItem(QStringLiteral("湿度 (%RH)"), QStringLiteral("humidity"));
    m_ruleMetricCombo->addItem(QStringLiteral("光照强度 (lx)"), QStringLiteral("illuminance"));
    m_ruleMetricCombo->addItem(QStringLiteral("实时功率 (W)"), QStringLiteral("power_w"));
    m_ruleMetricCombo->addItem(QStringLiteral("土壤湿度 (%)"), QStringLiteral("soil_moisture"));
    m_ruleMetricCombo->addItem(QStringLiteral("水箱水位 (%)"), QStringLiteral("water_level"));
    form->addRow(QStringLiteral("监测指标:"), m_ruleMetricCombo);

    auto *condRow = new QHBoxLayout();
    m_ruleOpCombo = new QComboBox(rightBox);
    m_ruleOpCombo->addItems({QStringLiteral(">"), QStringLiteral(">="), QStringLiteral("<"), QStringLiteral("<=")});
    m_ruleThresholdSpin = new QDoubleSpinBox(rightBox);
    m_ruleThresholdSpin->setRange(-20.0, 10000.0);
    m_ruleThresholdSpin->setValue(28.0);
    condRow->addWidget(m_ruleOpCombo);
    condRow->addWidget(m_ruleThresholdSpin, 1);
    form->addRow(QStringLiteral("阈值条件:"), condRow);

    m_ruleTimeEdit = new QTimeEdit(QTime(22, 30), rightBox);
    m_ruleTimeEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    m_ruleTimeEdit->setEnabled(false);
    form->addRow(QStringLiteral("定时时间:"), m_ruleTimeEdit);

    m_ruleCooldownSpin = new QSpinBox(rightBox);
    m_ruleCooldownSpin->setRange(5, 3600);
    m_ruleCooldownSpin->setValue(25);
    m_ruleCooldownSpin->setSuffix(QStringLiteral(" 秒"));
    form->addRow(QStringLiteral("防抖冷却:"), m_ruleCooldownSpin);

    m_ruleTargetDeviceCombo = new QComboBox(rightBox);
    m_ruleTargetActionCombo = new QComboBox(rightBox);
    m_ruleTargetActionCombo->addItem(QStringLiteral("开灯 75%"), QStringLiteral("set_light|{\"power\":true,\"brightness\":75}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("关灯"), QStringLiteral("set_light|{\"power\":false,\"brightness\":0}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("窗帘遮阳 20%"), QStringLiteral("set_position|{\"position\":20,\"source\":\"auto\"}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("窗帘全开 100%"), QStringLiteral("set_position|{\"position\":100,\"source\":\"auto\"}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("开启空调 24℃"), QStringLiteral("set_ac|{\"power\":true,\"target_temp\":24,\"mode\":\"cool\"}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("关闭空调"), QStringLiteral("set_ac|{\"power\":false}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("开启风扇 2档"), QStringLiteral("set_fan|{\"power\":true,\"speed\":2}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("植物自动灌溉 5秒"), QStringLiteral("irrigate|{\"pump_on\":true,\"duration_sec\":5}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("启动补水泵"), QStringLiteral("set_pump|{\"pump_on\":true}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("宠物定时投喂 30g"), QStringLiteral("feed|{\"grams\":30}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("洗碗机启动标准洗"), QStringLiteral("set_dishwasher|{\"power\":true,\"mode\":\"standard\"}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("电饭煲定时加热煮饭"), QStringLiteral("set_cooker|{\"power\":true,\"mode\":\"cook\"}"));
    m_ruleTargetActionCombo->addItem(QStringLiteral("冰箱切换节能模式"), QStringLiteral("set_fridge|{\"power\":true,\"mode\":\"eco\",\"fridge_temp\":4,\"freezer_temp\":-18}"));
    form->addRow(QStringLiteral("联动设备:"), m_ruleTargetDeviceCombo);
    form->addRow(QStringLiteral("联动动作:"), m_ruleTargetActionCombo);

    rightLay->addLayout(form);
    rightLay->addStretch();

    auto *addRuleBtn = new QPushButton(QStringLiteral("保存并启用规则"), rightBox);
    rightLay->addWidget(addRuleBtn);

    root->addWidget(leftBox, 3);
    root->addWidget(rightBox, 2);

    connect(m_ruleTriggerTypeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        const bool isSched = m_ruleTriggerTypeCombo->currentData().toString() == QStringLiteral("schedule");
        m_ruleTimeEdit->setEnabled(isSched);
        m_ruleRoomCombo->setEnabled(!isSched);
        m_ruleMetricCombo->setEnabled(!isSched);
        m_ruleOpCombo->setEnabled(!isSched);
        m_ruleThresholdSpin->setEnabled(!isSched);
    });
    connect(addRuleBtn, &QPushButton::clicked, this, &SceneRulePage::onAddRule);
    connect(delRuleBtn, &QPushButton::clicked, this, &SceneRulePage::onDeleteSelectedRule);

    return tab;
}

void SceneRulePage::refreshDeviceChoices()
{
    auto populate = [&](QComboBox *combo) {
        if (!combo) return;
        combo->clear();
        const auto devs = m_controller->allDevices();
        if (devs.isEmpty()) {
            combo->addItem(QStringLiteral("客厅主灯 (light_living_01)"), QStringLiteral("light_living_01"));
            combo->addItem(QStringLiteral("卧室吸顶灯 (light_bedroom_01)"), QStringLiteral("light_bedroom_01"));
            combo->addItem(QStringLiteral("客厅电动窗帘 (curtain_living_01)"), QStringLiteral("curtain_living_01"));
            combo->addItem(QStringLiteral("客厅变频空调 (ac_living_01)"), QStringLiteral("ac_living_01"));
            combo->addItem(QStringLiteral("卧室变频空调 (ac_bedroom_01)"), QStringLiteral("ac_bedroom_01"));
            combo->addItem(QStringLiteral("书房变频空调 (ac_study_01)"), QStringLiteral("ac_study_01"));
            combo->addItem(QStringLiteral("书房循环扇 (fan_study_01)"), QStringLiteral("fan_study_01"));
            combo->addItem(QStringLiteral("阳台盆栽灌溉 (plant_balcony_01)"), QStringLiteral("plant_balcony_01"));
            combo->addItem(QStringLiteral("阳台蓄水箱 (water_balcony_01)"), QStringLiteral("water_balcony_01"));
            combo->addItem(QStringLiteral("阳台智能宠物喂食器 (pet_balcony_01)"), QStringLiteral("pet_balcony_01"));
            combo->addItem(QStringLiteral("厨房智能洗碗机 (dishwasher_kitchen_01)"), QStringLiteral("dishwasher_kitchen_01"));
            combo->addItem(QStringLiteral("厨房智能电饭煲 (rice_cooker_kitchen_01)"), QStringLiteral("rice_cooker_kitchen_01"));
            combo->addItem(QStringLiteral("厨房智能冰箱 (fridge_kitchen_01)"), QStringLiteral("fridge_kitchen_01"));
            return;
        }
        for (const auto &d : devs) {
            if (d.isControllableAppliance()) {
                combo->addItem(QStringLiteral("%1 - %2 (%3)").arg(d.room, d.name, d.deviceId), d.deviceId);
            }
        }
    };
    populate(m_actionDeviceCombo);
    populate(m_ruleTargetDeviceCombo);
}

void SceneRulePage::refreshScenes()
{
    const int prevRow = m_sceneList->currentRow();
    m_sceneList->clear();
    const auto scenes = m_controller->allScenes();
    for (const auto &s : scenes) {
        auto *item = new QListWidgetItem(
            QStringLiteral("%1%2 (%3 条动作)")
                .arg(s.builtIn ? QStringLiteral("[内置] ") : QStringLiteral("[自定义] "))
                .arg(s.name)
                .arg(s.actions.size()),
            m_sceneList);
        item->setData(Qt::UserRole, s.sceneId);
    }
    if (m_sceneList->count() > 0) {
        m_sceneList->setCurrentRow(qBound(0, prevRow, m_sceneList->count() - 1));
    }
}

void SceneRulePage::onSceneSelected()
{
    auto *item = m_sceneList->currentItem();
    if (!item) return;
    const QString sid = item->data(Qt::UserRole).toString();
    for (const auto &s : m_controller->allScenes()) {
        if (s.sceneId == sid) {
            m_sceneDescLabel->setText(QStringLiteral("说明：%1").arg(s.description));
            m_sceneActionsTable->setRowCount(s.actions.size());
            for (int i = 0; i < s.actions.size(); ++i) {
                const auto &a = s.actions.at(i);
                m_sceneActionsTable->setItem(i, 0, new QTableWidgetItem(a.deviceId));
                m_sceneActionsTable->setItem(i, 1, new QTableWidgetItem(a.command));
                m_sceneActionsTable->setItem(i, 2, new QTableWidgetItem(
                    QString::fromUtf8(QJsonDocument(a.params).toJson(QJsonDocument::Compact))));
            }
            break;
        }
    }
}

void SceneRulePage::onExecuteSelectedScene()
{
    auto *item = m_sceneList->currentItem();
    if (!item) return;
    m_controller->executeScene(item->data(Qt::UserRole).toString());
}

void SceneRulePage::onEditSelectedScene()
{
    auto *item = m_sceneList->currentItem();
    if (!item) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先在左侧选中要修改的场景。"));
        return;
    }
    const QString sid = item->data(Qt::UserRole).toString();
    for (const auto &s : m_controller->allScenes()) {
        if (s.sceneId == sid) {
            m_editingSceneId = s.sceneId;
            m_editingBuiltIn = s.builtIn;
            m_newSceneNameEdit->setText(s.name);
            m_newSceneDescEdit->setText(s.description);
            m_draftActions = s.actions;
            m_draftActionList->clear();
            for (const auto &act : m_draftActions) {
                const QString pJson = QString::fromUtf8(QJsonDocument(act.params).toJson(QJsonDocument::Compact));
                m_draftActionList->addItem(QStringLiteral("%1 → %2 %3").arg(act.deviceId, act.command, pJson));
            }
            m_sceneEditorBox->setTitle(QStringLiteral("正在修改场景：%1").arg(s.name));
            m_saveSceneBtn->setText(QStringLiteral("保存对【%1】的修改").arg(s.name));
            m_cancelEditBtn->setVisible(true);
            break;
        }
    }
}

void SceneRulePage::onResetSceneEditor()
{
    m_editingSceneId.clear();
    m_editingBuiltIn = false;
    m_newSceneNameEdit->clear();
    m_newSceneDescEdit->clear();
    m_draftActions.clear();
    m_draftActionList->clear();
    m_sceneEditorBox->setTitle(QStringLiteral("新建场景（或点击左侧“修改选中场景”）"));
    m_saveSceneBtn->setText(QStringLiteral("保存为新场景"));
    m_cancelEditBtn->setVisible(false);
}

void SceneRulePage::onAddDraftAction()
{
    const QString devId = m_actionDeviceCombo->currentData().toString();
    const QString preset = m_actionPresetCombo->currentData().toString();
    if (devId.isEmpty() || !preset.contains('|')) return;

    const int sep = preset.indexOf('|');
    SceneAction act;
    act.deviceId = devId;
    act.command = preset.left(sep);
    act.params = QJsonDocument::fromJson(preset.mid(sep + 1).toUtf8()).object();

    m_draftActions.append(act);
    m_draftActionList->addItem(QStringLiteral("%1 → %2 %3")
                                   .arg(act.deviceId, act.command, preset.mid(sep + 1)));
}

void SceneRulePage::onRemoveDraftAction()
{
    const int row = m_draftActionList->currentRow();
    if (row < 0 || row >= m_draftActions.size()) return;
    m_draftActions.removeAt(row);
    delete m_draftActionList->takeItem(row);
}

void SceneRulePage::onSaveCustomScene()
{
    const QString name = m_newSceneNameEdit->text().trimmed();
    if (name.isEmpty() || m_draftActions.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请填写场景名称并至少添加 1 条设备动作。"));
        return;
    }

    const bool isEditing = !m_editingSceneId.isEmpty();
    SceneConfig sc;
    sc.sceneId = isEditing
                     ? m_editingSceneId
                     : (QStringLiteral("scene_custom_") + QUuid::createUuid().toString(QUuid::Id128).left(8));
    sc.name = name;
    sc.description = m_newSceneDescEdit->text().trimmed();
    sc.builtIn = isEditing ? m_editingBuiltIn : false;
    sc.actions = m_draftActions;

    if (m_controller->saveScene(sc)) {
        m_sceneExecLog->appendPlainText(
            QStringLiteral("[%1] %2场景：%3（共 %4 条动作）")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")),
                     isEditing ? QStringLiteral("已更新") : QStringLiteral("已新建"),
                     sc.name)
                .arg(sc.actions.size()));
        onResetSceneEditor();
        onSceneSelected();
    }
}

void SceneRulePage::onDeleteSelectedScene()
{
    auto *item = m_sceneList->currentItem();
    if (!item) return;
    const QString sid = item->data(Qt::UserRole).toString();
    for (const auto &s : m_controller->allScenes()) {
        if (s.sceneId == sid && s.builtIn) {
            QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("系统内置场景不可删除，仅支持删除自定义场景。"));
            return;
        }
    }
    m_controller->deleteScene(sid);
}

void SceneRulePage::onSceneExecutionUpdated(const QString &, const QString &summary, bool)
{
    m_sceneExecLog->appendPlainText(
        QStringLiteral("[%1] %2").arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), summary));
}

void SceneRulePage::refreshRules()
{
    if (!m_ruleTable) return;
    const auto rules = m_controller->allRules();
    m_ruleTable->setRowCount(rules.size());
    for (int i = 0; i < rules.size(); ++i) {
        const auto &r = rules.at(i);
        auto *chk = new QCheckBox(m_ruleTable);
        chk->setChecked(r.enabled);
        const QString rid = r.ruleId;
        connect(chk, &QCheckBox::toggled, this, [this, rid](bool on) {
            m_controller->setRuleEnabled(rid, on);
        });
        m_ruleTable->setCellWidget(i, 0, chk);

        auto *nameItem = new QTableWidgetItem(r.name);
        nameItem->setData(Qt::UserRole, r.ruleId);
        m_ruleTable->setItem(i, 1, nameItem);

        const QString condText = (r.triggerType == QStringLiteral("schedule"))
            ? QStringLiteral("每日定时 %1").arg(r.scheduleTime)
            : QStringLiteral("%1 %2 %3 %4").arg(r.room, r.metric, r.op).arg(r.threshold, 0, 'f', 1);
        m_ruleTable->setItem(i, 2, new QTableWidgetItem(condText));
        m_ruleTable->setItem(i, 3, new QTableWidgetItem(QString::number(r.cooldownSec)));
        m_ruleTable->setItem(i, 4, new QTableWidgetItem(r.targetDeviceId));
        m_ruleTable->setItem(i, 5, new QTableWidgetItem(
            QStringLiteral("%1 %2").arg(r.targetCommand, QString::fromUtf8(QJsonDocument(r.targetParams).toJson(QJsonDocument::Compact)))));
    }
}

void SceneRulePage::onAddRule()
{
    const QString name = m_ruleNameEdit->text().trimmed();
    const QString devId = m_ruleTargetDeviceCombo->currentData().toString();
    const QString preset = m_ruleTargetActionCombo->currentData().toString();
    if (name.isEmpty() || devId.isEmpty() || !preset.contains('|')) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请填写规则名称并选择联动目标设备与动作。"));
        return;
    }

    const int sep = preset.indexOf('|');
    AutomationRule r;
    r.ruleId = QStringLiteral("rule_") + QUuid::createUuid().toString(QUuid::Id128).left(8);
    r.name = name;
    r.enabled = true;
    r.triggerType = m_ruleTriggerTypeCombo->currentData().toString();
    r.room = m_ruleRoomCombo->currentText();
    r.metric = m_ruleMetricCombo->currentData().toString();
    r.op = m_ruleOpCombo->currentText();
    r.threshold = m_ruleThresholdSpin->value();
    r.scheduleTime = m_ruleTimeEdit->time().toString(QStringLiteral("HH:mm"));
    r.cooldownSec = m_ruleCooldownSpin->value();
    r.targetDeviceId = devId;
    r.targetCommand = preset.left(sep);
    r.targetParams = QJsonDocument::fromJson(preset.mid(sep + 1).toUtf8()).object();

    if (m_controller->saveRule(r)) {
        m_ruleNameEdit->clear();
        m_ruleTriggerLog->appendPlainText(QStringLiteral("[%1] 已新增规则：%2")
                                              .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), r.name));
    }
}

void SceneRulePage::onDeleteSelectedRule()
{
    const int row = m_ruleTable->currentRow();
    if (row < 0) return;
    if (auto *item = m_ruleTable->item(row, 1)) {
        m_controller->deleteRule(item->data(Qt::UserRole).toString());
    }
}

void SceneRulePage::onRuleTriggered(const QString &ruleName, const QString &detail)
{
    if (!m_ruleTriggerLog) return;
    m_ruleTriggerLog->appendPlainText(
        QStringLiteral("[%1] 触发规则【%2】：%3")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), ruleName, detail));
}

} // namespace SmartHome
