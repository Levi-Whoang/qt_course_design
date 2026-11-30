#include "ui/SceneRulePage.h"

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
    connect(m_controller, &SmartHomeController::devicesChanged, this, &SceneRulePage::refreshDeviceChoices);
    connect(m_controller, &SmartHomeController::sceneExecutionUpdated, this, &SceneRulePage::onSceneExecutionUpdated);

    refreshDeviceChoices();
    refreshScenes();
}

void SceneRulePage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(buildSceneTab(), QStringLiteral("场景一键联动与自定义编辑"));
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
    auto *delBtn = new QPushButton(QStringLiteral("删除自定义场景"), leftBox);
    delBtn->setProperty("danger", true);
    btnRow->addWidget(execBtn);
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

    // Right: Custom Scene Builder
    auto *rightBox = new QGroupBox(QStringLiteral("新建 / 编辑自定义场景"), tab);
    auto *rightLay = new QVBoxLayout(rightBox);
    auto *form = new QFormLayout();

    m_newSceneNameEdit = new QLineEdit(rightBox);
    m_newSceneNameEdit->setPlaceholderText(QStringLiteral("例如：观影模式 / 午休模式"));
    m_newSceneDescEdit = new QLineEdit(rightBox);
    m_newSceneDescEdit->setPlaceholderText(QStringLiteral("简要描述场景效果"));
    form->addRow(QStringLiteral("场景名称:"), m_newSceneNameEdit);
    form->addRow(QStringLiteral("场景说明:"), m_newSceneDescEdit);

    m_actionDeviceCombo = new QComboBox(rightBox);
    m_actionPresetCombo = new QComboBox(rightBox);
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

    form->addRow(QStringLiteral("目标设备:"), m_actionDeviceCombo);
    form->addRow(QStringLiteral("预设动作:"), m_actionPresetCombo);
    rightLay->addLayout(form);

    auto *addActRow = new QHBoxLayout();
    auto *addActBtn = new QPushButton(QStringLiteral("+ 添加到动作列表"), rightBox);
    addActBtn->setProperty("secondary", true);
    auto *clearActBtn = new QPushButton(QStringLiteral("清空草稿"), rightBox);
    clearActBtn->setProperty("secondary", true);
    addActRow->addWidget(addActBtn);
    addActRow->addWidget(clearActBtn);
    rightLay->addLayout(addActRow);

    m_draftActionList = new QListWidget(rightBox);
    rightLay->addWidget(m_draftActionList, 1);

    auto *saveSceneBtn = new QPushButton(QStringLiteral("保存为新场景"), rightBox);
    rightLay->addWidget(saveSceneBtn);

    root->addWidget(leftBox, 3);
    root->addWidget(rightBox, 2);

    connect(m_sceneList, &QListWidget::currentRowChanged, this, &SceneRulePage::onSceneSelected);
    connect(execBtn, &QPushButton::clicked, this, &SceneRulePage::onExecuteSelectedScene);
    connect(delBtn, &QPushButton::clicked, this, &SceneRulePage::onDeleteSelectedScene);
    connect(addActBtn, &QPushButton::clicked, this, &SceneRulePage::onAddDraftAction);
    connect(clearActBtn, &QPushButton::clicked, this, [this]() {
        m_draftActions.clear();
        m_draftActionList->clear();
    });
    connect(saveSceneBtn, &QPushButton::clicked, this, &SceneRulePage::onSaveCustomScene);

    return tab;
}

void SceneRulePage::refreshDeviceChoices()
{
    m_actionDeviceCombo->clear();
    const auto devs = m_controller->allDevices();
    if (devs.isEmpty()) {
        // Fallback default IDs before simulator connects
        m_actionDeviceCombo->addItem(QStringLiteral("客厅主灯 (light_living_01)"), QStringLiteral("light_living_01"));
        m_actionDeviceCombo->addItem(QStringLiteral("卧室吸顶灯 (light_bedroom_01)"), QStringLiteral("light_bedroom_01"));
        m_actionDeviceCombo->addItem(QStringLiteral("客厅电动窗帘 (curtain_living_01)"), QStringLiteral("curtain_living_01"));
        m_actionDeviceCombo->addItem(QStringLiteral("客厅变频空调 (ac_living_01)"), QStringLiteral("ac_living_01"));
        m_actionDeviceCombo->addItem(QStringLiteral("书房循环扇 (fan_study_01)"), QStringLiteral("fan_study_01"));
        return;
    }
    for (const auto &d : devs) {
        if (d.type == DeviceType::Light || d.type == DeviceType::Curtain
            || d.type == DeviceType::AirConditioner || d.type == DeviceType::Fan
            || d.type == DeviceType::PlantMonitor || d.type == DeviceType::WaterTank
            || d.type == DeviceType::PetFeeder) {
            m_actionDeviceCombo->addItem(QStringLiteral("%1 - %2 (%3)").arg(d.room, d.name, d.deviceId), d.deviceId);
        }
    }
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

void SceneRulePage::onSaveCustomScene()
{
    const QString name = m_newSceneNameEdit->text().trimmed();
    if (name.isEmpty() || m_draftActions.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请填写场景名称并至少添加 1 条设备动作。"));
        return;
    }

    SceneConfig sc;
    sc.sceneId = QStringLiteral("scene_custom_") + QUuid::createUuid().toString(QUuid::Id128).left(8);
    sc.name = name;
    sc.description = m_newSceneDescEdit->text().trimmed();
    sc.builtIn = false;
    sc.actions = m_draftActions;

    if (m_controller->saveScene(sc)) {
        m_newSceneNameEdit->clear();
        m_newSceneDescEdit->clear();
        m_draftActions.clear();
        m_draftActionList->clear();
        m_sceneExecLog->appendPlainText(QStringLiteral("[%1] 已保存自定义场景：%2")
                                            .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), sc.name));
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

} // namespace SmartHome
