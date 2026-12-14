#include "ui/SecurityAlertPage.h"
#include "ui/StatusIndicator.h"

#include <QFrame>
#include <QGroupBox>
#include <QHeaderView>
#include <QVBoxLayout>

namespace SmartHome {

SecurityAlertPage::SecurityAlertPage(SmartHomeController *controller, QWidget *parent)
    : QWidget(parent)
    , m_controller(controller)
{
    setupUi();

    connect(m_controller, &SmartHomeController::alertsChanged, this, &SecurityAlertPage::refreshAlerts);
    connect(m_controller, &SmartHomeController::devicesChanged, this, &SecurityAlertPage::refreshSecuritySensors);
    connect(m_controller, &SmartHomeController::deviceUpdated, this, [this](const DeviceInfo &d) {
        if (d.type == DeviceType::DoorSensor || d.type == DeviceType::PirSensor) {
            refreshSecuritySensors();
        }
    });
    connect(m_controller, &SmartHomeController::securityStateChanged, this, &SecurityAlertPage::onSecurityStateChanged);

    onSecurityStateChanged(m_controller->isSecurityArmed());
    refreshSecuritySensors();
    refreshAlerts();
}

void SecurityAlertPage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(14);

    // 1. Security Arming & Sensors Panel
    auto *secCard = new QFrame(this);
    secCard->setProperty("card", true);
    auto *secLay = new QVBoxLayout(secCard);
    secLay->setContentsMargins(16, 14, 16, 14);
    secLay->setSpacing(12);

    auto *ctrlRow = new QHBoxLayout();
    m_armStateLabel = new QLabel(QStringLiteral("当前安防状态：撤防中"), secCard);
    m_armStateLabel->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700; color: #334155;"));

    m_armToggleBtn = new QPushButton(QStringLiteral("一键全屋布防"), secCard);
    m_armToggleBtn->setMinimumHeight(34);

    m_linkLightChk = new QCheckBox(QStringLiteral("布防入侵告警时自动联动开启客厅主灯(100%)"), secCard);
    m_linkLightChk->setChecked(m_controller->isSecurityLinkLight());

    ctrlRow->addWidget(m_armStateLabel);
    ctrlRow->addSpacing(16);
    ctrlRow->addWidget(m_armToggleBtn);
    ctrlRow->addSpacing(16);
    ctrlRow->addWidget(m_linkLightChk);
    ctrlRow->addStretch();
    secLay->addLayout(ctrlRow);

    m_sensorCardsLayout = new QHBoxLayout();
    m_sensorCardsLayout->setSpacing(12);
    secLay->addLayout(m_sensorCardsLayout);
    root->addWidget(secCard);

    // 2. Alert Filter & Stats Bar
    auto *filterRow = new QHBoxLayout();
    m_levelFilter = new QComboBox(this);
    m_levelFilter->addItem(QStringLiteral("全部级别"), QStringLiteral("all"));
    m_levelFilter->addItem(QStringLiteral("严重"), QStringLiteral("critical"));
    m_levelFilter->addItem(QStringLiteral("警告"), QStringLiteral("warning"));
    m_levelFilter->addItem(QStringLiteral("信息"), QStringLiteral("info"));

    m_statusFilter = new QComboBox(this);
    m_statusFilter->addItem(QStringLiteral("全部状态"), QStringLiteral("all"));
    m_statusFilter->addItem(QStringLiteral("待处理"), QStringLiteral("active"));
    m_statusFilter->addItem(QStringLiteral("已确认"), QStringLiteral("acknowledged"));
    m_statusFilter->addItem(QStringLiteral("已关闭"), QStringLiteral("closed"));

    m_statsLabel = new QLabel(QStringLiteral("统计：总计 0 | 待处理 0 | 严重 0"), this);
    m_statsLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #334155;"));

    filterRow->addWidget(new QLabel(QStringLiteral("告警级别:"), this));
    filterRow->addWidget(m_levelFilter);
    filterRow->addWidget(new QLabel(QStringLiteral("处理状态:"), this));
    filterRow->addWidget(m_statusFilter);
    filterRow->addSpacing(16);
    filterRow->addWidget(m_statsLabel);
    filterRow->addStretch();
    root->addLayout(filterRow);

    // 3. Alert Table (Model/View)
    m_alertTable = new QTableView(this);
    m_alertTable->setModel(&m_alertModel);
    m_alertTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_alertTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_alertTable->setAlternatingRowColors(true);
    m_alertTable->verticalHeader()->setVisible(false);
    m_alertTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_alertTable->horizontalHeader()->setSectionResizeMode(AlertTableModel::ColMessage, QHeaderView::Stretch);
    m_alertTable->setColumnWidth(AlertTableModel::ColLevel, 66);
    m_alertTable->setColumnWidth(AlertTableModel::ColStatus, 74);
    m_alertTable->setColumnWidth(AlertTableModel::ColTime, 124);
    m_alertTable->setColumnWidth(AlertTableModel::ColRoom, 72);
    m_alertTable->setColumnWidth(AlertTableModel::ColDevice, 126);
    m_alertTable->setColumnWidth(AlertTableModel::ColTitle, 170);
    m_alertTable->setColumnWidth(AlertTableModel::ColRemark, 140);
    root->addWidget(m_alertTable, 1);

    // 4. Alert Action Disposition Bar
    auto *actionCard = new QFrame(this);
    actionCard->setProperty("card", true);
    auto *actRow = new QHBoxLayout(actionCard);
    actRow->setContentsMargins(14, 10, 14, 10);

    m_remarkEdit = new QLineEdit(actionCard);
    m_remarkEdit->setPlaceholderText(QStringLiteral("输入告警处置备注（例如：已核实为家人开门 / 已排查高功率插座）..."));

    auto *ackBtn = new QPushButton(QStringLiteral("确认选中告警"), actionCard);
    auto *closeBtn = new QPushButton(QStringLiteral("关闭选中告警"), actionCard);
    closeBtn->setProperty("success", true);
    auto *resolveAllBtn = new QPushButton(QStringLiteral("一键全部处理"), actionCard);
    resolveAllBtn->setProperty("success", true);

    actRow->addWidget(new QLabel(QStringLiteral("处置备注:"), actionCard));
    actRow->addWidget(m_remarkEdit, 1);
    actRow->addWidget(ackBtn);
    actRow->addWidget(closeBtn);
    actRow->addWidget(resolveAllBtn);
    root->addWidget(actionCard);

    connect(m_armToggleBtn, &QPushButton::clicked, this, [this]() {
        m_controller->setSecurityArmed(!m_controller->isSecurityArmed());
    });
    connect(m_linkLightChk, &QCheckBox::toggled, m_controller, &SmartHomeController::setSecurityLinkLight);
    connect(m_levelFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, &SecurityAlertPage::refreshAlerts);
    connect(m_statusFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, &SecurityAlertPage::refreshAlerts);
    connect(ackBtn, &QPushButton::clicked, this, &SecurityAlertPage::onAcknowledgeSelected);
    connect(closeBtn, &QPushButton::clicked, this, &SecurityAlertPage::onCloseSelected);
    connect(resolveAllBtn, &QPushButton::clicked, this, &SecurityAlertPage::onResolveAll);
}

void SecurityAlertPage::refreshAlerts()
{
    const auto all = m_controller->allAlerts();
    const QString lvlKey = m_levelFilter->currentData().toString();
    const QString stKey = m_statusFilter->currentData().toString();

    int activeCnt = 0;
    int critCnt = 0;
    QList<AlertRecord> filtered;
    for (const auto &a : all) {
        if (a.status == AlertStatus::Active) ++activeCnt;
        if (a.level == AlertLevel::Critical) ++critCnt;
        if (lvlKey != QStringLiteral("all") && alertLevelToKey(a.level) != lvlKey) continue;
        if (stKey != QStringLiteral("all") && alertStatusToKey(a.status) != stKey) continue;
        filtered.append(a);
    }

    m_alertModel.setAlerts(filtered);
    m_statsLabel->setText(QStringLiteral("统计：总计 %1 条 | 待处理 %2 条 | 严重告警 %3 条")
                              .arg(all.size()).arg(activeCnt).arg(critCnt));
}

void SecurityAlertPage::refreshSecuritySensors()
{
    while (QLayoutItem *item = m_sensorCardsLayout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    int count = 0;
    for (const auto &d : m_controller->allDevices()) {
        if (d.type != DeviceType::DoorSensor && d.type != DeviceType::PirSensor) continue;
        ++count;
        auto *tile = new QFrame(this);
        tile->setObjectName(QStringLiteral("SensorTile"));
        tile->setStyleSheet(QStringLiteral("QFrame#SensorTile { background:#f8fafc; border:1px solid #cbd5e1; border-radius:8px; }"));
        auto *lay = new QHBoxLayout(tile);
        lay->setContentsMargins(12, 8, 12, 8);
        auto *dot = new StatusIndicator(tile);
        dot->setStatus(d.status);
        auto *lbl = new QLabel(QStringLiteral("<b>%1</b> (%2)<br><span style='color:#475569'>%3</span>")
                                   .arg(d.name, d.room, d.summaryText()), tile);
        lbl->setStyleSheet(QStringLiteral("border:none;"));
        lay->addWidget(dot);
        lay->addWidget(lbl);
        m_sensorCardsLayout->addWidget(tile);
    }

    if (count == 0) {
        auto *empty = new QLabel(QStringLiteral("暂未接入在线门磁/PIR传感器节点，请连接设备模拟器。"), this);
        empty->setStyleSheet(QStringLiteral("color:#64748b;"));
        m_sensorCardsLayout->addWidget(empty);
    }
    m_sensorCardsLayout->addStretch();
}

void SecurityAlertPage::onSecurityStateChanged(bool armed)
{
    if (armed) {
        m_armStateLabel->setText(QStringLiteral("当前安防状态：已布防（监控中）"));
        m_armStateLabel->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700; color: #dc2626;"));
        m_armToggleBtn->setText(QStringLiteral("一键撤防"));
        m_armToggleBtn->setProperty("danger", true);
    } else {
        m_armStateLabel->setText(QStringLiteral("当前安防状态：撤防中"));
        m_armStateLabel->setStyleSheet(QStringLiteral("font-size: 16px; font-weight: 700; color: #334155;"));
        m_armToggleBtn->setText(QStringLiteral("一键全屋布防"));
        m_armToggleBtn->setProperty("danger", false);
    }
    m_armToggleBtn->style()->unpolish(m_armToggleBtn);
    m_armToggleBtn->style()->polish(m_armToggleBtn);
}

void SecurityAlertPage::onAcknowledgeSelected()
{
    const auto rows = m_alertTable->selectionModel()->selectedRows();
    if (rows.isEmpty()) return;
    const AlertRecord a = m_alertModel.alertAt(rows.first().row());
    const QString remark = m_remarkEdit->text().trimmed().isEmpty()
                               ? QStringLiteral("值守人员已确认")
                               : m_remarkEdit->text().trimmed();
    m_controller->updateAlert(a.id, AlertStatus::Acknowledged, remark);
    m_remarkEdit->clear();
}

void SecurityAlertPage::onCloseSelected()
{
    const auto rows = m_alertTable->selectionModel()->selectedRows();
    if (rows.isEmpty()) return;
    const AlertRecord a = m_alertModel.alertAt(rows.first().row());
    const QString remark = m_remarkEdit->text().trimmed().isEmpty()
                               ? QStringLiteral("已处置并闭环关闭")
                               : m_remarkEdit->text().trimmed();
    m_controller->updateAlert(a.id, AlertStatus::Closed, remark);
    m_remarkEdit->clear();
}

void SecurityAlertPage::onResolveAll()
{
    const QString remark = m_remarkEdit->text().trimmed().isEmpty()
                               ? QStringLiteral("一键批量处理并关闭")
                               : m_remarkEdit->text().trimmed();
    m_controller->resolveAllAlerts(remark);
    m_remarkEdit->clear();
}

} // namespace SmartHome
