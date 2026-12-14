#pragma once

#include "core/DeviceTableModel.h"
#include "core/SmartHomeController.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableView>
#include <QWidget>

namespace SmartHome {

class StatusIndicator;

class DeviceControlPage : public QWidget {
    Q_OBJECT
public:
    explicit DeviceControlPage(SmartHomeController *controller, QWidget *parent = nullptr);

    void selectRoomFilter(const QString &room);

private slots:
    void syncAllDevices();
    void onDeviceUpdated(const SmartHome::DeviceInfo &device);
    void onSelectionChanged();
    void onCommandFeedback(qint64 seq, const QString &deviceId, const QString &status, const QString &message);

private:
    void setupUi();
    void buildLightPanel();
    void buildCurtainPanel();
    void buildAcPanel();
    void buildFanPanel();
    void buildSensorGaugePanel();
    void buildPlantPanel();
    void buildWaterTankPanel();
    void buildPetFeederPanel();
    void buildDishwasherPanel();
    void buildRiceCookerPanel();
    void buildFridgePanel();
    void refreshRoomCombo();
    void updateDetailPanel(const DeviceInfo &device);

    SmartHomeController *m_controller = nullptr;
    DeviceTableModel m_model;
    DeviceFilterProxyModel m_proxyModel;
    QString m_selectedDeviceId;

    // Filter controls
    QComboBox *m_roomFilter = nullptr;
    QComboBox *m_typeFilter = nullptr;
    QComboBox *m_statusFilter = nullptr;
    QLineEdit *m_keywordFilter = nullptr;
    QTableView *m_tableView = nullptr;

    // Detail header
    StatusIndicator *m_detailDot = nullptr;
    QLabel *m_detailName = nullptr;
    QLabel *m_detailPowerBadge = nullptr;
    QLabel *m_detailMeta = nullptr;
    QLabel *m_feedbackLabel = nullptr;

    // Per-type control stack
    QStackedWidget *m_controlStack = nullptr;
    QLabel *m_genericInfoLabel = nullptr;

    // Light controls (Page 1)
    QCheckBox *m_lightPowerChk = nullptr;
    QSlider *m_lightBrightSlider = nullptr;
    QLabel *m_lightBrightVal = nullptr;
    QSlider *m_lightColorSlider = nullptr;
    QLabel *m_lightColorVal = nullptr;
    QSpinBox *m_lightTimerSpin = nullptr;
    QLabel *m_lightStatsLabel = nullptr;

    // Curtain controls (Page 2)
    QProgressBar *m_curtainPosBar = nullptr;
    QSlider *m_curtainSlider = nullptr;
    QLabel *m_curtainSliderVal = nullptr;
    QLabel *m_curtainMotorLabel = nullptr;

    // AC controls (Page 3)
    QCheckBox *m_acPowerChk = nullptr;
    QDoubleSpinBox *m_acTempSpin = nullptr;
    QComboBox *m_acModeCombo = nullptr;
    QComboBox *m_acFanCombo = nullptr;
    QLabel *m_acStatsLabel = nullptr;

    // Fan controls (Page 4)
    QCheckBox *m_fanPowerChk = nullptr;
    QSpinBox *m_fanSpeedSpin = nullptr;
    QLabel *m_fanStatsLabel = nullptr;

    // Live Sensor / Power Gauge panel (Page 5)
    QLabel *m_sensorMetric1Title = nullptr;
    QProgressBar *m_sensorMetric1Bar = nullptr;
    QLabel *m_sensorMetric2Title = nullptr;
    QProgressBar *m_sensorMetric2Bar = nullptr;
    QLabel *m_sensorMetric3Title = nullptr;
    QProgressBar *m_sensorMetric3Bar = nullptr;
    QLabel *m_sensorComfortLabel = nullptr;

    // Plant irrigation controls (Page 6 - Topic 07)
    QProgressBar *m_plantSoilBar = nullptr;
    QLabel *m_plantStatusLabel = nullptr;
    QSpinBox *m_plantDurSpin = nullptr;

    // Water tank controls (Page 7 - Topic 09)
    QProgressBar *m_waterLevelBar = nullptr;
    QLabel *m_waterPumpLabel = nullptr;

    // Pet feeder controls (Page 8 - Topic 06)
    QProgressBar *m_petFoodBar = nullptr;
    QLabel *m_petInfoLabel = nullptr;
    QSpinBox *m_petGramsSpin = nullptr;

    // Dishwasher controls (Page 9 - Kitchen)
    QLabel *m_dishLoadedLabel = nullptr;
    QLabel *m_dishStatusLabel = nullptr;
    QComboBox *m_dishModeCombo = nullptr;
    QPushButton *m_dishStartBtn = nullptr;

    // Rice cooker controls (Page 10 - Kitchen)
    QLabel *m_cookerStageLabel = nullptr;
    QProgressBar *m_cookerTempBar = nullptr;
    QComboBox *m_cookerModeCombo = nullptr;
    QLabel *m_cookerStatsLabel = nullptr;

    // Smart Fridge controls (Page 11 - Kitchen)
    QCheckBox *m_fridgePowerChk = nullptr;
    QDoubleSpinBox *m_fridgeTempSpin = nullptr;
    QDoubleSpinBox *m_freezerTempSpin = nullptr;
    QComboBox *m_fridgeModeCombo = nullptr;
    QLabel *m_fridgeStatsLabel = nullptr;
};

} // namespace SmartHome
