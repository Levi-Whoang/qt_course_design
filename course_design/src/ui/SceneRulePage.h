#pragma once

#include "core/SmartHomeController.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimeEdit>
#include <QWidget>

namespace SmartHome {

class SceneRulePage : public QWidget {
    Q_OBJECT
public:
    explicit SceneRulePage(SmartHomeController *controller, QWidget *parent = nullptr);

private slots:
    void refreshScenes();
    void onSceneSelected();
    void onExecuteSelectedScene();
    void onAddDraftAction();
    void onSaveCustomScene();
    void onDeleteSelectedScene();
    void onSceneExecutionUpdated(const QString &sceneName, const QString &summary, bool finished);

    void refreshRules();
    void onAddRule();
    void onDeleteSelectedRule();
    void onRuleTriggered(const QString &ruleName, const QString &detail);

private:
    void setupUi();
    QWidget *buildSceneTab();
    QWidget *buildRuleTab();
    void refreshDeviceChoices();

    SmartHomeController *m_controller = nullptr;
    QTabWidget *m_tabs = nullptr;

    // Scene tab widgets
    QListWidget *m_sceneList = nullptr;
    QLabel *m_sceneDescLabel = nullptr;
    QTableWidget *m_sceneActionsTable = nullptr;
    QPlainTextEdit *m_sceneExecLog = nullptr;

    // Custom scene editor widgets
    QLineEdit *m_newSceneNameEdit = nullptr;
    QLineEdit *m_newSceneDescEdit = nullptr;
    QComboBox *m_actionDeviceCombo = nullptr;
    QComboBox *m_actionPresetCombo = nullptr;
    QList<SceneAction> m_draftActions;
    QListWidget *m_draftActionList = nullptr;

    // Rule tab widgets
    QTableWidget *m_ruleTable = nullptr;
    QPlainTextEdit *m_ruleTriggerLog = nullptr;
    QLineEdit *m_ruleNameEdit = nullptr;
    QComboBox *m_ruleTriggerTypeCombo = nullptr;
    QComboBox *m_ruleRoomCombo = nullptr;
    QComboBox *m_ruleMetricCombo = nullptr;
    QComboBox *m_ruleOpCombo = nullptr;
    QDoubleSpinBox *m_ruleThresholdSpin = nullptr;
    QTimeEdit *m_ruleTimeEdit = nullptr;
    QSpinBox *m_ruleCooldownSpin = nullptr;
    QComboBox *m_ruleTargetDeviceCombo = nullptr;
    QComboBox *m_ruleTargetActionCombo = nullptr;
};

} // namespace SmartHome
