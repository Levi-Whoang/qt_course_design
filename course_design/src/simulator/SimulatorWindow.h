#pragma once

#include "simulator/SimulatorEngine.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

class SimulatorWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit SimulatorWindow(QWidget *parent = nullptr);
    ~SimulatorWindow() override = default;

private slots:
    void onConnectClicked();
    void onDisconnectClicked();
    void onConnectionStateChanged(bool connected, const QString &info);
    void refreshDeviceTable();
    void appendLog(const SmartHome::CommLogEntry &entry);
    void onApplySensorOverride();
    void onFaultConfigChanged();

private:
    void setupUi();

    SmartHome::SimulatorEngine m_engine;

    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QSpinBox *m_intervalSpin = nullptr;
    QCheckBox *m_autoReconnectCheck = nullptr;
    QPushButton *m_connectBtn = nullptr;
    QPushButton *m_disconnectBtn = nullptr;
    QLabel *m_statusLabel = nullptr;

    QTableWidget *m_deviceTable = nullptr;

    // Quick manual sensor parameter adjustment
    QComboBox *m_envDeviceCombo = nullptr;
    QDoubleSpinBox *m_tempSpin = nullptr;
    QDoubleSpinBox *m_humSpin = nullptr;
    QDoubleSpinBox *m_luxSpin = nullptr;
    QDoubleSpinBox *m_powerSpin = nullptr;

    // Fault injection & recording controls
    QCheckBox *m_dropAckChk = nullptr;
    QCheckBox *m_forceBusyChk = nullptr;
    QCheckBox *m_pauseHbChk = nullptr;
    QSpinBox *m_delaySpin = nullptr;
    QPushButton *m_recordBtn = nullptr;
    QPushButton *m_playbackBtn = nullptr;

    QPlainTextEdit *m_logView = nullptr;
};
