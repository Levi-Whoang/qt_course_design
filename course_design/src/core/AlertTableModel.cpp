#include "core/AlertTableModel.h"

#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QFont>

namespace SmartHome {

AlertTableModel::AlertTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int AlertTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_alerts.size();
}

int AlertTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant AlertTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_alerts.size()) return {};
    const AlertRecord &a = m_alerts.at(index.row());

    if (role == AlertIdRole) return a.id;

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColLevel: return alertLevelDisplayName(a.level);
        case ColStatus: return alertStatusDisplayName(a.status);
        case ColTime: return QDateTime::fromMSecsSinceEpoch(a.createdAtMs).toString(QStringLiteral("MM-dd HH:mm:ss"));
        case ColRoom: return a.room;
        case ColDevice: return a.deviceName;
        case ColTitle: return a.title;
        case ColMessage: return a.message;
        case ColRemark: return a.remark;
        default: return {};
        }
    }

    if (role == Qt::ForegroundRole) {
        if (index.column() == ColLevel) {
            if (a.level == AlertLevel::Critical) return QBrush(QColor(QStringLiteral("#dc2626")));
            if (a.level == AlertLevel::Warning) return QBrush(QColor(QStringLiteral("#d97706")));
            return QBrush(QColor(QStringLiteral("#2563eb")));
        }
        if (index.column() == ColStatus) {
            if (a.status == AlertStatus::Active) return QBrush(QColor(QStringLiteral("#dc2626")));
            if (a.status == AlertStatus::Acknowledged) return QBrush(QColor(QStringLiteral("#b45309")));
            return QBrush(QColor(QStringLiteral("#15803d")));
        }
    }

    if (role == Qt::FontRole && (index.column() == ColLevel || index.column() == ColStatus)) {
        QFont f;
        f.setBold(true);
        return f;
    }

    return {};
}

QVariant AlertTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
    case ColLevel: return QStringLiteral("级别");
    case ColStatus: return QStringLiteral("状态");
    case ColTime: return QStringLiteral("发生时间");
    case ColRoom: return QStringLiteral("房间");
    case ColDevice: return QStringLiteral("设备");
    case ColTitle: return QStringLiteral("告警标题");
    case ColMessage: return QStringLiteral("详情说明");
    case ColRemark: return QStringLiteral("处理备注");
    default: return {};
    }
}

void AlertTableModel::setAlerts(const QList<AlertRecord> &alerts)
{
    beginResetModel();
    m_alerts = alerts;
    endResetModel();
}

AlertRecord AlertTableModel::alertAt(int row) const
{
    if (row < 0 || row >= m_alerts.size()) return {};
    return m_alerts.at(row);
}

} // namespace SmartHome
