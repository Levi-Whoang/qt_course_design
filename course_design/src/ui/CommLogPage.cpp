#include "ui/CommLogPage.h"
#include "common/AppInfo.h"

#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QMessageBox>
#include <QSplitter>
#include <QVBoxLayout>

namespace SmartHome {

CommLogPage::CommLogPage(SmartHomeController *controller, QWidget *parent)
    : QWidget(parent)
    , m_controller(controller)
{
    setupUi();

    connect(m_controller, &SmartHomeController::commLogAdded, this, &CommLogPage::onCommLogAdded);
    connect(m_controller, &SmartHomeController::commStatsChanged, this, &CommLogPage::onStatsChanged);
    onStatsChanged(m_controller->commServer()->stats());
}

void CommLogPage::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 16);
    root->setSpacing(12);

    // 1. Server Config & Live Counters Card
    auto *topCard = new QFrame(this);
    topCard->setProperty("card", true);
    auto *topLay = new QVBoxLayout(topCard);
    topLay->setContentsMargins(14, 12, 14, 12);
    topLay->setSpacing(8);

    auto *ctrlRow = new QHBoxLayout();
    m_portSpin = new QSpinBox(topCard);
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(kDefaultTcpPort);

    auto *restartBtn = new QPushButton(QStringLiteral("启动/重启 TCP 监听"), topCard);
    auto *stopBtn = new QPushButton(QStringLiteral("停止监听"), topCard);
    stopBtn->setProperty("danger", true);
    auto *clearBtn = new QPushButton(QStringLiteral("清空日志表"), topCard);
    clearBtn->setProperty("secondary", true);

    ctrlRow->addWidget(new QLabel(QStringLiteral("TCP 监听端口:"), topCard));
    ctrlRow->addWidget(m_portSpin);
    ctrlRow->addWidget(restartBtn);
    ctrlRow->addWidget(stopBtn);
    ctrlRow->addStretch();
    ctrlRow->addWidget(clearBtn);
    topLay->addLayout(ctrlRow);

    auto *statRow = new QHBoxLayout();
    m_statsLabel = new QLabel(QStringLiteral("连接数: 0 | RX: 0 | TX: 0 | 非法帧拦截: 0 | 重复去重: 0 | 命令超时: 0"), topCard);
    m_statsLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #1e293b;"));
    m_asyncStatsLabel = new QLabel(QStringLiteral("后台 QThread 批量落库: 0 条"), topCard);
    m_asyncStatsLabel->setStyleSheet(QStringLiteral("font-weight: 600; color: #15803d;"));
    statRow->addWidget(m_statsLabel);
    statRow->addStretch();
    statRow->addWidget(m_asyncStatsLabel);
    topLay->addLayout(statRow);
    root->addWidget(topCard);

    // 2. Log Table + Pretty JSON Inspector Splitter
    auto *splitter = new QSplitter(Qt::Vertical, this);

    m_tableView = new QTableView(splitter);
    m_tableView->setModel(&m_logModel);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableView->setAlternatingRowColors(true);
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_tableView->horizontalHeader()->setSectionResizeMode(CommLogTableModel::ColNote, QHeaderView::Stretch);
    m_tableView->setColumnWidth(CommLogTableModel::ColTime, 98);
    m_tableView->setColumnWidth(CommLogTableModel::ColDir, 56);
    m_tableView->setColumnWidth(CommLogTableModel::ColDevice, 145);
    m_tableView->setColumnWidth(CommLogTableModel::ColType, 96);
    m_tableView->setColumnWidth(CommLogTableModel::ColSeq, 66);
    m_tableView->setColumnWidth(CommLogTableModel::ColValid, 64);

    auto *jsonBox = new QGroupBox(QStringLiteral("原始 JSON 协议报文详情（点击上方任意日志查看）"), splitter);
    auto *jLay = new QVBoxLayout(jsonBox);
    m_jsonDetailView = new QPlainTextEdit(jsonBox);
    m_jsonDetailView->setReadOnly(true);
    jLay->addWidget(m_jsonDetailView);

    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    connect(restartBtn, &QPushButton::clicked, this, &CommLogPage::onRestartServer);
    connect(stopBtn, &QPushButton::clicked, this, &CommLogPage::onStopServer);
    connect(clearBtn, &QPushButton::clicked, &m_logModel, &CommLogTableModel::clear);
    connect(m_tableView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &CommLogPage::onRowSelected);
}

void CommLogPage::onAsyncBatchFlushed(int count, qint64 totalPersisted)
{
    m_asyncStatsLabel->setText(
        QStringLiteral("后台 QThread 批量落库: 累计 %1 条（最近一批 +%2）").arg(totalPersisted).arg(count));
}

void CommLogPage::onCommLogAdded(const CommLogEntry &entry)
{
    m_logModel.prependEntry(entry);
}

void CommLogPage::onStatsChanged(const CommStats &s)
{
    m_statsLabel->setText(
        QStringLiteral("客户端连接: %1 | RX: %2 | TX: %3 | 非法报文拦截: %4 | 重复序号去重: %5 | 命令超时: %6")
            .arg(s.clientCount)
            .arg(s.rxCount)
            .arg(s.txCount)
            .arg(s.invalidCount)
            .arg(s.duplicateCount)
            .arg(s.timeoutCount));
}

void CommLogPage::onRowSelected()
{
    const auto rows = m_tableView->selectionModel()->selectedRows();
    if (rows.isEmpty()) return;
    const CommLogEntry e = m_logModel.entryAt(rows.first().row());
    if (e.rawJson.isEmpty()) {
        m_jsonDetailView->setPlainText(QStringLiteral("// 系统事件日志，无原始 JSON 负载\n// 说明: %1").arg(e.note));
        return;
    }

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(e.rawJson.toUtf8(), &err);
    if (err.error == QJsonParseError::NoError) {
        m_jsonDetailView->setPlainText(QString::fromUtf8(doc.toJson(QJsonDocument::Indented)));
    } else {
        m_jsonDetailView->setPlainText(
            QStringLiteral("// [非法 JSON 原始文本] 解析错误: %1\n%2").arg(err.errorString(), e.rawJson));
    }
}

void CommLogPage::onRestartServer()
{
    QString err;
    if (!m_controller->commServer()->start(static_cast<quint16>(m_portSpin->value()), &err)) {
        QMessageBox::warning(this, QStringLiteral("启动失败"), err);
    }
}

void CommLogPage::onStopServer()
{
    m_controller->commServer()->stop();
}

} // namespace SmartHome
