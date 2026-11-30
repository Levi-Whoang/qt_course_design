#pragma once

#include "core/CommLogTableModel.h"
#include "core/SmartHomeController.h"

#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableView>
#include <QWidget>

namespace SmartHome {

class CommLogPage : public QWidget {
    Q_OBJECT
public:
    explicit CommLogPage(SmartHomeController *controller, QWidget *parent = nullptr);

public slots:
    void onAsyncBatchFlushed(int count, qint64 totalPersisted);

private slots:
    void onCommLogAdded(const SmartHome::CommLogEntry &entry);
    void onStatsChanged(const SmartHome::CommStats &stats);
    void onRowSelected();
    void onRestartServer();
    void onStopServer();

private:
    void setupUi();

    SmartHomeController *m_controller = nullptr;
    CommLogTableModel m_logModel;

    QSpinBox *m_portSpin = nullptr;
    QLabel *m_statsLabel = nullptr;
    QLabel *m_asyncStatsLabel = nullptr;
    QTableView *m_tableView = nullptr;
    QPlainTextEdit *m_jsonDetailView = nullptr;
};

} // namespace SmartHome
