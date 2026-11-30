#pragma once

#include "core/SmartHomeController.h"

#include <QLabel>
#include <QList>
#include <QMainWindow>
#include <QPushButton>
#include <QStackedWidget>
#include <QThread>

namespace SmartHome {
class StatusIndicator;
class DashboardPage;
class DeviceControlPage;
class SceneRulePage;
class AnalyticsPage;
class SecurityAlertPage;
class CommLogPage;
class AsyncStorageWorker;
}

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void switchToPage(int index);

private slots:
    void onNavClicked(int index);
    void onListeningChanged(bool running, quint16 port);
    void onConnectionCountChanged(int count);
    void onAlertsChanged();
    void onSecurityChanged(bool armed);
    void onCommandFeedback(qint64 seq, const QString &deviceId, const QString &status, const QString &message);

private:
    void setupUi();
    QWidget *createPlaceholderPage(const QString &title, const QString &desc);

    SmartHome::SmartHomeController m_controller;

    QList<QPushButton*> m_navButtons;
    QStringList m_pageTitles;
    QLabel *m_pageTitleLabel = nullptr;
    QStackedWidget *m_stack = nullptr;

    SmartHome::StatusIndicator *m_tcpDot = nullptr;
    QLabel *m_tcpStatusLabel = nullptr;
    QLabel *m_securityBadge = nullptr;
    QPushButton *m_alertBadgeBtn = nullptr;

    SmartHome::DashboardPage *m_dashboardPage = nullptr;
    SmartHome::DeviceControlPage *m_deviceControlPage = nullptr;
    SmartHome::SceneRulePage *m_sceneRulePage = nullptr;
    SmartHome::AnalyticsPage *m_analyticsPage = nullptr;
    SmartHome::SecurityAlertPage *m_securityAlertPage = nullptr;
    SmartHome::CommLogPage *m_commLogPage = nullptr;

    QThread m_storageThread;
    SmartHome::AsyncStorageWorker *m_storageWorker = nullptr;
};
