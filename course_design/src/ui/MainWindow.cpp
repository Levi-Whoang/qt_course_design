#include "ui/MainWindow.h"
#include "common/AppInfo.h"
#include "storage/AsyncStorageWorker.h"
#include "ui/AnalyticsPage.h"
#include "ui/CommLogPage.h"
#include "ui/DashboardPage.h"
#include "ui/DeviceControlPage.h"
#include "ui/SceneRulePage.h"
#include "ui/SecurityAlertPage.h"
#include "ui/StatusIndicator.h"
#include "ui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QVBoxLayout>

using namespace SmartHome;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("智能家居与环境物联网综合管理平台 v%1").arg(kAppVersion));
    resize(1360, 840);
    setMinimumSize(1080, 680);

    setupUi();

    connect(m_controller.commServer(), &TcpCommServer::listeningStateChanged, this, &MainWindow::onListeningChanged);
    connect(m_controller.commServer(), &TcpCommServer::connectionCountChanged, this, &MainWindow::onConnectionCountChanged);
    connect(&m_controller, &SmartHomeController::alertsChanged, this, &MainWindow::onAlertsChanged);
    connect(&m_controller, &SmartHomeController::securityStateChanged, this, &MainWindow::onSecurityChanged);
    connect(&m_controller, &SmartHomeController::commandFeedback, this, &MainWindow::onCommandFeedback);

    QString dbPath = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("smarthome.db"));
    QString err;
    if (!m_controller.initialize(dbPath, kDefaultTcpPort, &err)) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dataDir);
        dbPath = QDir(dataDir).filePath(QStringLiteral("smarthome.db"));
        if (!m_controller.initialize(dbPath, kDefaultTcpPort, &err)) {
            statusBar()->showMessage(QStringLiteral("初始化警告: %1").arg(err), 10000);
        }
    }
    if (m_controller.commServer()->isRunning()) {
        // Launch dedicated QThread worker for non-blocking SQLite batch writes
        m_storageWorker = new AsyncStorageWorker();
        m_storageWorker->moveToThread(&m_storageThread);
        connect(&m_storageThread, &QThread::finished, m_storageWorker, &QObject::deleteLater);
        connect(m_storageWorker, &AsyncStorageWorker::batchFlushed, m_commLogPage, &CommLogPage::onAsyncBatchFlushed);
        m_storageThread.start();
        QMetaObject::invokeMethod(m_storageWorker, "initialize", Qt::QueuedConnection, Q_ARG(QString, dbPath));
        m_controller.attachAsyncStorage(m_storageWorker);

        statusBar()->showMessage(QStringLiteral("系统已就绪 | 数据库: %1 | 等待模拟器连接端口 %2")
                                     .arg(dbPath).arg(m_controller.commServer()->listeningPort()));
    }

    onAlertsChanged();
    onSecurityChanged(m_controller.isSecurityArmed());
}

MainWindow::~MainWindow()
{
    m_controller.attachAsyncStorage(nullptr);
    if (m_storageThread.isRunning()) {
        if (m_storageWorker) {
            QMetaObject::invokeMethod(m_storageWorker, "shutdown", Qt::BlockingQueuedConnection);
        }
        m_storageThread.quit();
        m_storageThread.wait(3000);
    }
    m_controller.shutdown();
}

void MainWindow::setupUi()
{
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("MainCanvas"));
    auto *rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Left Navigation Sidebar
    auto *sidebar = new QFrame(central);
    sidebar->setObjectName(QStringLiteral("Sidebar"));
    sidebar->setFixedWidth(216);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(14, 18, 14, 16);
    sideLayout->setSpacing(6);

    auto *brandTitle = new QLabel(QStringLiteral("SmartHome IoT"), sidebar);
    brandTitle->setObjectName(QStringLiteral("BrandTitle"));
    auto *brandSub = new QLabel(QStringLiteral("智能家居与环境物联网平台"), sidebar);
    brandSub->setObjectName(QStringLiteral("BrandSub"));
    sideLayout->addWidget(brandTitle);
    sideLayout->addWidget(brandSub);
    sideLayout->addSpacing(18);

    m_pageTitles = {
        QStringLiteral("总览看板"),
        QStringLiteral("设备管理与控制"),
        QStringLiteral("场景与自动联动"),
        QStringLiteral("环境与能耗分析"),
        QStringLiteral("安防与告警中心"),
        QStringLiteral("通信日志与调试")
    };

    for (int i = 0; i < m_pageTitles.size(); ++i) {
        auto *btn = new QPushButton(m_pageTitles.at(i), sidebar);
        btn->setProperty("navBtn", true);
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, [this, i]() { onNavClicked(i); });
        sideLayout->addWidget(btn);
        m_navButtons.append(btn);
    }

    sideLayout->addStretch();
    auto *verLabel = new QLabel(QStringLiteral("Qt 6.12 | TCP/JSON | SQLite\nVersion %1").arg(kAppVersion), sidebar);
    verLabel->setObjectName(QStringLiteral("BrandSub"));
    sideLayout->addWidget(verLabel);

    rootLayout->addWidget(sidebar);

    // Right Main Area (TopBar + Stacked Pages)
    auto *rightContainer = new QWidget(central);
    auto *rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    auto *topBar = new QFrame(rightContainer);
    topBar->setObjectName(QStringLiteral("TopBar"));
    topBar->setFixedHeight(56);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(20, 0, 20, 0);
    topLayout->setSpacing(14);

    m_pageTitleLabel = new QLabel(m_pageTitles.first(), topBar);
    m_pageTitleLabel->setObjectName(QStringLiteral("PageTitle"));
    topLayout->addWidget(m_pageTitleLabel);
    topLayout->addStretch();

    m_tcpDot = new StatusIndicator(topBar);
    m_tcpStatusLabel = new QLabel(QStringLiteral("TCP 监听初始化..."), topBar);
    m_tcpStatusLabel->setStyleSheet(QStringLiteral("color: #334155; font-weight: 500;"));

    m_securityBadge = new QLabel(QStringLiteral("安防: 撤防中"), topBar);
    m_securityBadge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_securityBadge->setStyleSheet(QStringLiteral("padding: 5px 12px; border-radius: 12px; background: #e2e8f0; color: #334155; font-weight: 600;"));

    m_alertBadgeBtn = new QPushButton(QStringLiteral("待处理告警: 0"), topBar);
    m_alertBadgeBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_alertBadgeBtn->setCursor(Qt::PointingHandCursor);
    connect(m_alertBadgeBtn, &QPushButton::clicked, this, [this]() { switchToPage(4); });

    topLayout->addWidget(m_tcpDot);
    topLayout->addWidget(m_tcpStatusLabel);
    topLayout->addWidget(m_securityBadge);
    topLayout->addWidget(m_alertBadgeBtn);
    rightLayout->addWidget(topBar);

    m_stack = new QStackedWidget(rightContainer);
    m_dashboardPage = new DashboardPage(&m_controller, m_stack);
    m_deviceControlPage = new DeviceControlPage(&m_controller, m_stack);
    connect(m_dashboardPage, &DashboardPage::roomQuickOpenRequested, this, [this](const QString &room) {
        m_deviceControlPage->selectRoomFilter(room);
        switchToPage(1);
    });
    connect(m_dashboardPage, &DashboardPage::alertsPageRequested, this, [this]() {
        switchToPage(4);
    });
    m_stack->addWidget(m_dashboardPage);
    m_stack->addWidget(m_deviceControlPage);
    m_sceneRulePage = new SceneRulePage(&m_controller, m_stack);
    m_stack->addWidget(m_sceneRulePage);
    m_analyticsPage = new AnalyticsPage(&m_controller, m_stack);
    m_stack->addWidget(m_analyticsPage);
    m_securityAlertPage = new SecurityAlertPage(&m_controller, m_stack);
    m_stack->addWidget(m_securityAlertPage);
    m_commLogPage = new CommLogPage(&m_controller, m_stack);
    m_stack->addWidget(m_commLogPage);

    rightLayout->addWidget(m_stack, 1);
    rootLayout->addWidget(rightContainer, 1);

    setCentralWidget(central);
    switchToPage(0);
}

void MainWindow::switchToPage(int index)
{
    onNavClicked(index);
}

void MainWindow::onNavClicked(int index)
{
    if (index < 0 || index >= m_stack->count()) return;
    m_stack->setCurrentIndex(index);
    m_pageTitleLabel->setText(m_pageTitles.at(index));
    for (int i = 0; i < m_navButtons.size(); ++i) {
        m_navButtons[i]->setProperty("active", i == index);
        m_navButtons[i]->style()->unpolish(m_navButtons[i]);
        m_navButtons[i]->style()->polish(m_navButtons[i]);
    }
    if (QWidget *cur = m_stack->currentWidget()) {
        cur->updateGeometry();
        cur->repaint();
    }
}

void MainWindow::onListeningChanged(bool running, quint16 port)
{
    if (running) {
        m_tcpDot->setStatus(DeviceStatus::Online);
        m_tcpStatusLabel->setText(QStringLiteral("TCP 监听 :%1 | 连接数: %2")
                                      .arg(port)
                                      .arg(m_controller.commServer()->stats().clientCount));
    } else {
        m_tcpDot->setStatus(DeviceStatus::Offline);
        m_tcpStatusLabel->setText(QStringLiteral("TCP 服务已停止"));
    }
}

void MainWindow::onConnectionCountChanged(int count)
{
    if (m_controller.commServer()->isRunning()) {
        m_tcpStatusLabel->setText(QStringLiteral("TCP 监听 :%1 | 连接数: %2")
                                      .arg(m_controller.commServer()->listeningPort())
                                      .arg(count));
    }
}

void MainWindow::onAlertsChanged()
{
    const int active = m_controller.activeAlertCount();
    m_alertBadgeBtn->setText(QStringLiteral("待处理告警: %1").arg(active));
    if (active > 0) {
        m_alertBadgeBtn->setStyleSheet(QStringLiteral("background-color: #dc2626; color: #ffffff; border-radius: 12px; padding: 4px 12px; font-weight: 600;"));
    } else {
        m_alertBadgeBtn->setStyleSheet(QStringLiteral("background-color: #e2e8f0; color: #334155; border-radius: 12px; padding: 4px 12px; font-weight: 600;"));
    }
}

void MainWindow::onSecurityChanged(bool armed)
{
    if (armed) {
        m_securityBadge->setText(QStringLiteral("安防: 已布防"));
        m_securityBadge->setStyleSheet(QStringLiteral("padding: 4px 10px; border-radius: 12px; background: #fee2e2; color: #b91c1c; font-weight: 600;"));
    } else {
        m_securityBadge->setText(QStringLiteral("安防: 撤防中"));
        m_securityBadge->setStyleSheet(QStringLiteral("padding: 4px 10px; border-radius: 12px; background: #e2e8f0; color: #334155; font-weight: 600;"));
    }
}

void MainWindow::onCommandFeedback(qint64, const QString &, const QString &, const QString &message)
{
    statusBar()->showMessage(message, 6000);
}
