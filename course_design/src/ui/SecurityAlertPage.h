#pragma once

#include "core/AlertTableModel.h"
#include "core/SmartHomeController.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QWidget>

namespace SmartHome {

class SecurityAlertPage : public QWidget {
    Q_OBJECT
public:
    explicit SecurityAlertPage(SmartHomeController *controller, QWidget *parent = nullptr);

private slots:
    void refreshAlerts();
    void refreshSecuritySensors();
    void onSecurityStateChanged(bool armed);
    void onAcknowledgeSelected();
    void onCloseSelected();
    void onResolveAll();

private:
    void setupUi();

    SmartHomeController *m_controller = nullptr;
    AlertTableModel m_alertModel;

    QPushButton *m_armToggleBtn = nullptr;
    QLabel *m_armStateLabel = nullptr;
    QCheckBox *m_linkLightChk = nullptr;
    QHBoxLayout *m_sensorCardsLayout = nullptr;

    QComboBox *m_levelFilter = nullptr;
    QComboBox *m_statusFilter = nullptr;
    QLabel *m_statsLabel = nullptr;
    QTableView *m_alertTable = nullptr;
    QLineEdit *m_remarkEdit = nullptr;
};

} // namespace SmartHome
