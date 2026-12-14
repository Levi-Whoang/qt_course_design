#include "ui/DashboardPage.h"
#include "ui/StatusIndicator.h"

#include <QFrame>
#include <QMap>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace SmartHome {

DashboardPage::DashboardPage(SmartHomeController *controller, QWidget *parent)
    : QWidget(parent)
    , m_controller(controller)
{
    setupUi();

    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(350);
    connect(&m_refreshTimer, &QTimer::timeout, this, &DashboardPage::refreshAll);

    auto scheduleRefresh = [this]() {
        if (!m_refreshTimer.isActive()) {
            m_refreshTimer.start();
        }
    };

    connect(m_controller, &SmartHomeController::devicesChanged, this, scheduleRefresh);
    connect(m_controller, &SmartHomeController::deviceUpdated, this, [scheduleRefresh](const DeviceInfo &) { scheduleRefresh(); });
    connect(m_controller, &SmartHomeController::alertsChanged, this, scheduleRefresh);
    connect(m_controller, &SmartHomeController::scenesChanged, this, &DashboardPage::refreshScenes);
    connect(m_controller, &SmartHomeController::sceneExecutionUpdated, this, &DashboardPage::onSceneExecutionUpdated);

    refreshScenes();
    refreshAll();
}

void DashboardPage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(16);

    // 1. KPI Row
    auto *kpiRow = new QHBoxLayout();
    kpiRow->setSpacing(14);
    kpiRow->addWidget(createKpiCard(QStringLiteral("在线设备状态"), QStringLiteral("#16a34a"), &m_onlineVal, &m_onlineSub));
    kpiRow->addWidget(createKpiCard(QStringLiteral("全屋环境均值"), QStringLiteral("#2563eb"), &m_envVal, &m_envSub));
    kpiRow->addWidget(createKpiCard(QStringLiteral("实时用电总功率"), QStringLiteral("#d97706"), &m_powerVal, &m_powerSub));
    kpiRow->addWidget(createKpiCard(QStringLiteral("安防与系统告警"), QStringLiteral("#dc2626"), &m_alertVal, &m_alertSub));
    root->addLayout(kpiRow);

    // 2. Quick Scenes Card
    auto *sceneCard = new QFrame(this);
    sceneCard->setProperty("card", true);
    auto *sceneLayout = new QVBoxLayout(sceneCard);
    sceneLayout->setContentsMargins(16, 14, 16, 14);
    sceneLayout->setSpacing(10);

    auto *sceneHeader = new QHBoxLayout();
    auto *sceneTitle = new QLabel(QStringLiteral("快捷场景一键联动"), sceneCard);
    sceneTitle->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700; color: #0f172a;"));
    m_sceneStatusLabel = new QLabel(QStringLiteral("点击下方场景按钮，可一键批量下发多设备控制指令并实时回传执行结果"), sceneCard);
    m_sceneStatusLabel->setStyleSheet(QStringLiteral("color: #64748b;"));
    sceneHeader->addWidget(sceneTitle);
    sceneHeader->addSpacing(12);
    sceneHeader->addWidget(m_sceneStatusLabel, 1);
    sceneLayout->addLayout(sceneHeader);

    m_sceneBtnLayout = new QHBoxLayout();
    m_sceneBtnLayout->setSpacing(10);
    sceneLayout->addLayout(m_sceneBtnLayout);
    root->addWidget(sceneCard);

    // 3. Multi-Room Overview Grid
    auto *roomTitle = new QLabel(QStringLiteral("多房间实时运行概览（点击房间卡片可直达设备筛选控制）"), this);
    roomTitle->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700; color: #0f172a;"));
    root->addWidget(roomTitle);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    m_roomsContainer = new QWidget(scroll);
    m_roomsContainer->setStyleSheet(QStringLiteral("QWidget#RoomsContainer { background: transparent; }"));
    m_roomsContainer->setObjectName(QStringLiteral("RoomsContainer"));
    m_roomsGrid = new QGridLayout(m_roomsContainer);
    m_roomsGrid->setContentsMargins(0, 0, 0, 0);
    m_roomsGrid->setSpacing(14);
    scroll->setWidget(m_roomsContainer);
    root->addWidget(scroll, 1);
}

QWidget *DashboardPage::createKpiCard(const QString &title, const QString &accentColor, QLabel **valueOut, QLabel **subOut)
{
    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("KpiCard"));
    card->setProperty("card", true);
    card->setStyleSheet(QStringLiteral("QFrame#KpiCard { background:#ffffff; border:1px solid #e2e8f0; border-top: 3px solid %1; border-radius:10px; }").arg(accentColor));
    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(16, 14, 16, 14);
    lay->setSpacing(6);

    auto *tLbl = new QLabel(title, card);
    tLbl->setStyleSheet(QStringLiteral("color: #64748b; font-size: 12px; font-weight: 600; border: none;"));
    auto *vLbl = new QLabel(QStringLiteral("--"), card);
    vLbl->setStyleSheet(QStringLiteral("color: #0f172a; font-size: 24px; font-weight: 700; border: none;"));
    auto *sLbl = new QLabel(QStringLiteral("-"), card);
    sLbl->setStyleSheet(QStringLiteral("color: #475569; font-size: 12px; border: none;"));

    lay->addWidget(tLbl);
    lay->addWidget(vLbl);
    lay->addWidget(sLbl);

    *valueOut = vLbl;
    *subOut = sLbl;
    return card;
}

void DashboardPage::refreshScenes()
{
    while (QLayoutItem *item = m_sceneBtnLayout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    const auto scenes = m_controller->allScenes();
    for (const auto &s : scenes) {
        auto *btn = new QPushButton(s.name, this);
        btn->setToolTip(s.description);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setMinimumHeight(36);
        const QString sid = s.sceneId;
        connect(btn, &QPushButton::clicked, this, [this, sid]() {
            m_controller->executeScene(sid);
        });
        m_sceneBtnLayout->addWidget(btn);
    }
    m_sceneBtnLayout->addStretch();
}

void DashboardPage::onSceneExecutionUpdated(const QString &, const QString &summary, bool finished)
{
    m_sceneStatusLabel->setText(summary);
    m_sceneStatusLabel->setStyleSheet(finished
        ? QStringLiteral("color: #15803d; font-weight: 600;")
        : QStringLiteral("color: #2563eb; font-weight: 600;"));
}

void DashboardPage::refreshAll()
{
    const auto devices = m_controller->allDevices();
    const int online = m_controller->onlineDeviceCount();
    m_onlineVal->setText(QStringLiteral("%1 / %2").arg(online).arg(devices.size()));
    m_onlineSub->setText(online > 0
                             ? QStringLiteral("连接正常，覆盖 %1 个房间").arg(m_controller->allRooms().size())
                             : QStringLiteral("等待设备模拟器连接 (TCP :%1)").arg(m_controller->commServer()->listeningPort()));

    const double avgT = m_controller->averageTemperature();
    const double avgH = m_controller->averageHumidity();
    if (avgT > 0.0 || avgH > 0.0) {
        m_envVal->setText(QStringLiteral("%1 ℃").arg(avgT, 0, 'f', 1));
        m_envSub->setText(QStringLiteral("平均相对湿度 %1 %RH").arg(avgH, 0, 'f', 1));
    } else {
        m_envVal->setText(QStringLiteral("-- ℃"));
        m_envSub->setText(QStringLiteral("暂无环境传感器在线数据"));
    }

    const double powerW = m_controller->totalCurrentPowerW();
    m_powerVal->setText(QStringLiteral("%1 W").arg(powerW, 0, 'f', 1));
    const double limitW = m_controller->overloadThresholdW();
    if (powerW > limitW) {
        m_powerSub->setText(QStringLiteral("警告：已超单路/安全参考阈值 %1 W").arg(limitW, 0, 'f', 0));
        m_powerSub->setStyleSheet(QStringLiteral("color: #dc2626; font-weight: 600; border: none;"));
    } else {
        m_powerSub->setText(QStringLiteral("安全阈值设定: %1 W（模拟监测）").arg(limitW, 0, 'f', 0));
        m_powerSub->setStyleSheet(QStringLiteral("color: #475569; font-size: 12px; border: none;"));
    }

    const int activeAlerts = m_controller->activeAlertCount();
    m_alertVal->setText(QString::number(activeAlerts));
    m_alertSub->setText(activeAlerts > 0
                            ? QStringLiteral("存在未确认告警，请前往安防中心处理")
                            : QStringLiteral("当前系统运行安全，无待处理告警"));

    rebuildRoomCards();
}

void DashboardPage::rebuildRoomCards()
{
    while (QLayoutItem *item = m_roomsGrid->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }

    const auto devices = m_controller->allDevices();
    if (devices.isEmpty()) {
        auto *emptyCard = new QFrame(m_roomsContainer);
        emptyCard->setProperty("card", true);
        auto *lay = new QVBoxLayout(emptyCard);
        lay->setContentsMargins(24, 36, 24, 36);
        auto *lbl = new QLabel(
            QStringLiteral("<h3 style='color:#334155'>当前尚未接入任何虚拟/实物设备</h3>"
                           "<p style='color:#64748b'>请启动 <b>SmartHomeSimulator</b> 设备模拟器并点击“连接监控端”"
                           "（默认 127.0.0.1:%1），设备将自动注册上线并开始实时遥测。</p>")
                .arg(m_controller->commServer()->listeningPort()),
            emptyCard);
        lbl->setAlignment(Qt::AlignCenter);
        lay->addWidget(lbl);
        m_roomsGrid->addWidget(emptyCard, 0, 0);
        return;
    }

    QMap<QString, QList<DeviceInfo>> byRoom;
    for (const auto &d : devices) {
        byRoom[d.room].append(d);
    }

    int idx = 0;
    const int cols = 3;
    for (auto it = byRoom.begin(); it != byRoom.end(); ++it) {
        const QString roomName = it.key();
        const auto &roomDevs = it.value();

        int onlineCnt = 0;
        int applianceTotalCnt = 0;
        int applianceActiveCnt = 0;
        bool hasAlert = false;
        QString envLine;
        QString powerLine;
        QStringList quickStates;

        auto isApplianceType = [](DeviceType t) {
            return t == DeviceType::Light
                || t == DeviceType::Curtain
                || t == DeviceType::AirConditioner
                || t == DeviceType::Fan
                || t == DeviceType::PlantMonitor
                || t == DeviceType::WaterTank
                || t == DeviceType::PetFeeder;
        };

        auto isApplianceActive = [](const DeviceInfo &d) {
            if (d.status == DeviceStatus::Offline) return false;
            switch (d.type) {
            case DeviceType::Light:
            case DeviceType::AirConditioner:
            case DeviceType::Fan:
                return d.state.value(QStringLiteral("power")).toBool(false);
            case DeviceType::Curtain:
                return d.state.value(QStringLiteral("position")).toInt(0) > 0
                    || d.state.value(QStringLiteral("motor_state")).toString() == QStringLiteral("moving");
            case DeviceType::PlantMonitor:
            case DeviceType::WaterTank:
                return d.state.value(QStringLiteral("pump_on")).toBool(false);
            case DeviceType::PetFeeder:
                return d.state.value(QStringLiteral("power")).toBool(false)
                    || d.state.value(QStringLiteral("feed_count_today")).toInt(0) > 0;
            default:
                return false;
            }
        };

        for (const auto &d : roomDevs) {
            if (d.status != DeviceStatus::Offline) ++onlineCnt;
            if (d.status == DeviceStatus::Alert) hasAlert = true;
            if (isApplianceType(d.type)) {
                ++applianceTotalCnt;
                if (isApplianceActive(d)) ++applianceActiveCnt;
            }
            if (d.type == DeviceType::EnvSensor) {
                envLine = QStringLiteral("环境: %1").arg(d.summaryText());
            } else if (d.type == DeviceType::PowerMeter) {
                powerLine = QStringLiteral("用电: %1").arg(d.summaryText());
            } else {
                quickStates.append(QStringLiteral("%1: %2").arg(d.name, d.summaryText()));
            }
        }

        auto *card = new QFrame(m_roomsContainer);
        card->setProperty("card", true);
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(16, 14, 16, 14);
        lay->setSpacing(8);

        auto *hdr = new QHBoxLayout();
        auto *dot = new StatusIndicator(card);
        dot->setStatus(hasAlert ? DeviceStatus::Alert : (onlineCnt > 0 ? DeviceStatus::Online : DeviceStatus::Offline));
        auto *rTitle = new QLabel(roomName, card);
        rTitle->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 700; color: #0f172a;"));

        QLabel *activeLbl = nullptr;
        if (applianceTotalCnt > 0) {
            activeLbl = new QLabel(QStringLiteral("%1/%2 启用中").arg(applianceActiveCnt).arg(applianceTotalCnt), card);
            activeLbl->setStyleSheet(applianceActiveCnt > 0
                ? QStringLiteral("padding: 2px 8px; border-radius: 10px; background: #dcfce7; color: #15803d; font-size: 12px; font-weight: 600;")
                : QStringLiteral("padding: 2px 8px; border-radius: 10px; background: #f1f5f9; color: #64748b; font-size: 12px; font-weight: 600;"));
        } else {
            activeLbl = new QLabel(QStringLiteral("无电器"), card);
            activeLbl->setStyleSheet(QStringLiteral("padding: 2px 8px; border-radius: 10px; background: #f1f5f9; color: #64748b; font-size: 12px;"));
        }

        auto *cntLbl = new QLabel(QStringLiteral("%1/%2 在线").arg(onlineCnt).arg(roomDevs.size()), card);
        cntLbl->setStyleSheet(QStringLiteral("color: #64748b; font-size: 12px;"));
        hdr->addWidget(dot);
        hdr->addWidget(rTitle);
        hdr->addStretch();
        hdr->addWidget(activeLbl);
        hdr->addSpacing(6);
        hdr->addWidget(cntLbl);
        lay->addLayout(hdr);

        if (!envLine.isEmpty()) {
            auto *l = new QLabel(envLine, card);
            l->setStyleSheet(QStringLiteral("color: #1d4ed8; font-weight: 600;"));
            lay->addWidget(l);
        }
        if (!powerLine.isEmpty()) {
            auto *l = new QLabel(powerLine, card);
            l->setStyleSheet(QStringLiteral("color: #b45309; font-weight: 500;"));
            lay->addWidget(l);
        }
        for (int i = 0; i < qMin(3, quickStates.size()); ++i) {
            auto *l = new QLabel(quickStates.at(i), card);
            l->setStyleSheet(QStringLiteral("color: #475569; font-size: 12px;"));
            lay->addWidget(l);
        }

        lay->addStretch();
        auto *openBtn = new QPushButton(QStringLiteral("管理该房间设备 →"), card);
        openBtn->setProperty("secondary", true);
        openBtn->setCursor(Qt::PointingHandCursor);
        connect(openBtn, &QPushButton::clicked, this, [this, roomName]() {
            emit roomQuickOpenRequested(roomName);
        });
        lay->addWidget(openBtn);

        m_roomsGrid->addWidget(card, idx / cols, idx % cols);
        ++idx;
    }
}

} // namespace SmartHome
