#pragma once

#include "core/SmartHomeController.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QTimer>
#include <QWidget>

namespace SmartHome {

class TrendChartWidget;
class BarChartWidget;

class AnalyticsPage : public QWidget {
    Q_OBJECT
public:
    explicit AnalyticsPage(SmartHomeController *controller, QWidget *parent = nullptr);

public slots:
    void refreshCharts();

private slots:
    void onExportCsv();
    void onExportJson();
    void onOverloadThresholdChanged(double watts);

private:
    void setupUi();
    void refreshRooms();
    qint64 currentWindowMs() const;

    SmartHomeController *m_controller = nullptr;
    QComboBox *m_roomCombo = nullptr;
    QComboBox *m_metricCombo = nullptr;
    QComboBox *m_rangeCombo = nullptr;
    QDoubleSpinBox *m_overloadSpin = nullptr;
    QLabel *m_exportStatusLabel = nullptr;

    TrendChartWidget *m_trendChart = nullptr;
    BarChartWidget *m_powerRankChart = nullptr;
    QTimer m_autoRefreshTimer;
};

} // namespace SmartHome
