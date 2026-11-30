#pragma once

#include "core/SmartHomeController.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QWidget>

namespace SmartHome {

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(SmartHomeController *controller, QWidget *parent = nullptr);

public slots:
    void refreshAll();
    void refreshScenes();
    void onSceneExecutionUpdated(const QString &sceneName, const QString &summary, bool finished);

signals:
    void roomQuickOpenRequested(const QString &roomName);
    void alertsPageRequested();

private:
    void setupUi();
    QWidget *createKpiCard(const QString &title, const QString &accentColor, QLabel **valueOut, QLabel **subOut);
    void rebuildRoomCards();

    SmartHomeController *m_controller = nullptr;

    QLabel *m_onlineVal = nullptr;
    QLabel *m_onlineSub = nullptr;
    QLabel *m_envVal = nullptr;
    QLabel *m_envSub = nullptr;
    QLabel *m_powerVal = nullptr;
    QLabel *m_powerSub = nullptr;
    QLabel *m_alertVal = nullptr;
    QLabel *m_alertSub = nullptr;

    QHBoxLayout *m_sceneBtnLayout = nullptr;
    QLabel *m_sceneStatusLabel = nullptr;

    QWidget *m_roomsContainer = nullptr;
    QGridLayout *m_roomsGrid = nullptr;
    QTimer m_refreshTimer;
};

} // namespace SmartHome
