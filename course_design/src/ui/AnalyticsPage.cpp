#include "ui/AnalyticsPage.h"
#include "ui/BarChartWidget.h"
#include "ui/TrendChartWidget.h"

#include <QDateTime>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace SmartHome {

AnalyticsPage::AnalyticsPage(SmartHomeController *controller, QWidget *parent)
    : QWidget(parent)
    , m_controller(controller)
{
    setupUi();

    connect(m_controller, &SmartHomeController::devicesChanged, this, &AnalyticsPage::refreshRooms);
    m_autoRefreshTimer.setInterval(2500);
    connect(&m_autoRefreshTimer, &QTimer::timeout, this, &AnalyticsPage::refreshCharts);
    m_autoRefreshTimer.start();

    refreshRooms();
    refreshCharts();
}

void AnalyticsPage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(14);

    // 1. Filter & Export Toolbar
    auto *bar = new QFrame(this);
    bar->setProperty("card", true);
    auto *bLay = new QHBoxLayout(bar);
    bLay->setContentsMargins(14, 10, 14, 10);
    bLay->setSpacing(10);

    m_roomCombo = new QComboBox(bar);
    m_roomCombo->addItem(QStringLiteral("全部房间"));

    m_metricCombo = new QComboBox(bar);
    m_metricCombo->addItem(QStringLiteral("环境温度 (℃)"), QStringLiteral("temperature"));
    m_metricCombo->addItem(QStringLiteral("相对湿度 (%RH)"), QStringLiteral("humidity"));
    m_metricCombo->addItem(QStringLiteral("光照强度 (lx)"), QStringLiteral("illuminance"));
    m_metricCombo->addItem(QStringLiteral("用电功率 (W)"), QStringLiteral("power_w"));
    m_metricCombo->addItem(QStringLiteral("植物土壤湿度 (%)"), QStringLiteral("soil_moisture"));
    m_metricCombo->addItem(QStringLiteral("水箱水位 (%)"), QStringLiteral("water_level"));

    m_rangeCombo = new QComboBox(bar);
    m_rangeCombo->addItem(QStringLiteral("最近 10 分钟"), 10 * 60 * 1000LL);
    m_rangeCombo->addItem(QStringLiteral("最近 1 小时"), 60 * 60 * 1000LL);
    m_rangeCombo->addItem(QStringLiteral("最近 24 小时"), 24 * 60 * 60 * 1000LL);

    m_overloadSpin = new QDoubleSpinBox(bar);
    m_overloadSpin->setRange(200.0, 10000.0);
    m_overloadSpin->setSingleStep(100.0);
    m_overloadSpin->setMinimumWidth(112);
    m_overloadSpin->setValue(m_controller->overloadThresholdW());
    m_overloadSpin->setSuffix(QStringLiteral(" W"));

    auto *refreshBtn = new QPushButton(QStringLiteral("刷新图表"), bar);
    refreshBtn->setProperty("secondary", true);
    auto *csvBtn = new QPushButton(QStringLiteral("导出 CSV"), bar);
    auto *jsonBtn = new QPushButton(QStringLiteral("导出 JSON"), bar);
    jsonBtn->setProperty("secondary", true);

    bLay->addWidget(new QLabel(QStringLiteral("房间:"), bar));
    bLay->addWidget(m_roomCombo);
    bLay->addWidget(new QLabel(QStringLiteral("指标:"), bar));
    bLay->addWidget(m_metricCombo);
    bLay->addWidget(new QLabel(QStringLiteral("时间窗:"), bar));
    bLay->addWidget(m_rangeCombo);
    bLay->addSpacing(8);
    bLay->addWidget(new QLabel(QStringLiteral("过载告警阈值:"), bar));
    bLay->addWidget(m_overloadSpin);
    bLay->addStretch();
    bLay->addWidget(refreshBtn);
    bLay->addWidget(csvBtn);
    bLay->addWidget(jsonBtn);
    root->addWidget(bar);

    // 2. Charts Area
    m_trendChart = new TrendChartWidget(this);
    m_powerRankChart = new BarChartWidget(this);
    m_powerRankChart->setWarningThreshold(m_controller->overloadThresholdW());

    root->addWidget(m_trendChart, 3);
    root->addWidget(m_powerRankChart, 2);

    m_exportStatusLabel = new QLabel(QStringLiteral("提示：鼠标悬停在曲线上可查看精确时间戳和各房间数值；用电监测采用安全模拟数据。"), this);
    m_exportStatusLabel->setStyleSheet(QStringLiteral("color: #64748b; font-size: 12px;"));
    root->addWidget(m_exportStatusLabel);

    connect(m_roomCombo, &QComboBox::currentTextChanged, this, &AnalyticsPage::refreshCharts);
    connect(m_metricCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &AnalyticsPage::refreshCharts);
    connect(m_rangeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, &AnalyticsPage::refreshCharts);
    connect(m_overloadSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &AnalyticsPage::onOverloadThresholdChanged);
    connect(refreshBtn, &QPushButton::clicked, this, &AnalyticsPage::refreshCharts);
    connect(csvBtn, &QPushButton::clicked, this, &AnalyticsPage::onExportCsv);
    connect(jsonBtn, &QPushButton::clicked, this, &AnalyticsPage::onExportJson);
}

void AnalyticsPage::refreshRooms()
{
    const QString prev = m_roomCombo->currentText();
    m_roomCombo->blockSignals(true);
    m_roomCombo->clear();
    m_roomCombo->addItem(QStringLiteral("全部房间"));
    for (const auto &r : m_controller->allRooms()) {
        m_roomCombo->addItem(r);
    }
    const int idx = m_roomCombo->findText(prev);
    m_roomCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_roomCombo->blockSignals(false);
}

qint64 AnalyticsPage::currentWindowMs() const
{
    return m_rangeCombo->currentData().toLongLong();
}

void AnalyticsPage::refreshCharts()
{
    if (!m_controller->database()->isOpen()) return;

    const qint64 endMs = QDateTime::currentMSecsSinceEpoch();
    const qint64 startMs = endMs - currentWindowMs();
    const QString roomFilter = m_roomCombo->currentText();
    const QString metricKey = m_metricCombo->currentData().toString();

    const auto records = m_controller->database()->queryTelemetry(roomFilter, QString(), startMs, endMs, 600);

    static const QList<QColor> kPalette = {
        QColor(QStringLiteral("#2563eb")),
        QColor(QStringLiteral("#16a34a")),
        QColor(QStringLiteral("#d97706")),
        QColor(QStringLiteral("#9333ea")),
        QColor(QStringLiteral("#dc2626")),
        QColor(QStringLiteral("#0891b2"))
    };

    QString unit;
    if (metricKey == QStringLiteral("temperature")) unit = QStringLiteral("℃");
    else if (metricKey == QStringLiteral("humidity")) unit = QStringLiteral("%RH");
    else if (metricKey == QStringLiteral("illuminance")) unit = QStringLiteral("lx");
    else if (metricKey == QStringLiteral("power_w")) unit = QStringLiteral("W");
    else unit = QStringLiteral("%");

    QMap<QString, QList<QPair<qint64, double>>> grouped;
    for (const auto &r : records) {
        double v = -999.0;
        if (metricKey == QStringLiteral("temperature")) v = r.temperature;
        else if (metricKey == QStringLiteral("humidity")) v = r.humidity;
        else if (metricKey == QStringLiteral("illuminance")) v = r.illuminance;
        else if (metricKey == QStringLiteral("power_w")) v = r.powerW;
        else if (metricKey == QStringLiteral("soil_moisture")) v = r.soilMoisture;
        else if (metricKey == QStringLiteral("water_level")) v = r.waterLevel;
        if (v <= -900.0) continue;

        const QString seriesName = (roomFilter == QStringLiteral("全部房间"))
                                       ? r.room
                                       : QStringLiteral("%1 (%2)").arg(r.room, r.deviceId);
        grouped[seriesName].append({r.timestampMs, v});
    }

    QList<ChartSeries> seriesList;
    int colorIdx = 0;
    for (auto it = grouped.begin(); it != grouped.end(); ++it) {
        ChartSeries s;
        s.name = it.key();
        s.color = kPalette[colorIdx % kPalette.size()];
        s.points = it.value();
        seriesList.append(s);
        ++colorIdx;
    }

    m_trendChart->setTitle(QStringLiteral("%1 — %2 多房间对比趋势").arg(roomFilter, m_metricCombo->currentText()));
    m_trendChart->setUnit(unit);
    m_trendChart->setSeries(seriesList);

    // Room average power ranking bar chart
    const auto avgPowerMap = m_controller->database()->queryRoomAveragePower(startMs, endMs);
    QList<QPair<QString, double>> bars;
    for (auto it = avgPowerMap.begin(); it != avgPowerMap.end(); ++it) {
        bars.append({it.key(), it.value()});
    }
    std::sort(bars.begin(), bars.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    m_powerRankChart->setTitle(QStringLiteral("各房间平均用电功率对比排行（安全过载阈值: %1 W）")
                                   .arg(m_controller->overloadThresholdW(), 0, 'f', 0));
    m_powerRankChart->setWarningThreshold(m_controller->overloadThresholdW());
    m_powerRankChart->setBars(bars);
}

void AnalyticsPage::onOverloadThresholdChanged(double watts)
{
    m_controller->setOverloadThresholdW(watts);
    refreshCharts();
}

void AnalyticsPage::onExportCsv()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出历史遥测数据为 CSV"),
        QStringLiteral("smarthome_telemetry.csv"),
        QStringLiteral("CSV 文件 (*.csv)"));
    if (path.isEmpty()) return;

    const qint64 endMs = QDateTime::currentMSecsSinceEpoch();
    const qint64 startMs = endMs - currentWindowMs();
    QString err;
    if (m_controller->database()->exportTelemetryCsv(path, m_roomCombo->currentText(), startMs, endMs, &err)) {
        m_exportStatusLabel->setText(QStringLiteral("CSV 导出成功：%1").arg(path));
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"), err);
    }
}

void AnalyticsPage::onExportJson()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出历史遥测数据为 JSON"),
        QStringLiteral("smarthome_telemetry.json"),
        QStringLiteral("JSON 文件 (*.json)"));
    if (path.isEmpty()) return;

    const qint64 endMs = QDateTime::currentMSecsSinceEpoch();
    const qint64 startMs = endMs - currentWindowMs();
    QString err;
    if (m_controller->database()->exportTelemetryJson(path, m_roomCombo->currentText(), startMs, endMs, &err)) {
        m_exportStatusLabel->setText(QStringLiteral("JSON 导出成功：%1").arg(path));
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"), err);
    }
}

} // namespace SmartHome
