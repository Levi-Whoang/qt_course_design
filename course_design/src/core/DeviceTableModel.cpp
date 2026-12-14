#include "core/DeviceTableModel.h"

#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QFont>

namespace SmartHome {

DeviceTableModel::DeviceTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int DeviceTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_devices.size();
}

int DeviceTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant DeviceTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_devices.size()) {
        return {};
    }
    const DeviceInfo &d = m_devices.at(index.row());

    if (role == DeviceIdRole) return d.deviceId;
    if (role == RoomRole) return d.room;
    if (role == TypeKeyRole) return deviceTypeToKey(d.type);
    if (role == StatusKeyRole) return deviceStatusToKey(d.status);

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColStatus: return QStringLiteral("● ") + deviceStatusDisplayName(d.status);
        case ColPower: return d.powerStateText();
        case ColName: return d.name;
        case ColRoom: return d.room;
        case ColType: return deviceTypeDisplayName(d.type);
        case ColSummary: return d.summaryText();
        case ColHealth: return QStringLiteral("%1%").arg(d.healthScore);
        case ColLastSeen:
            return d.lastSeenMs > 0
                       ? QDateTime::fromMSecsSinceEpoch(d.lastSeenMs).toString(QStringLiteral("HH:mm:ss"))
                       : QStringLiteral("-");
        default: return {};
        }
    }

    if (role == Qt::ForegroundRole) {
        if (index.column() == ColStatus) {
            switch (d.status) {
            case DeviceStatus::Online: return QBrush(QColor(QStringLiteral("#15803d")));
            case DeviceStatus::Busy: return QBrush(QColor(QStringLiteral("#b45309")));
            case DeviceStatus::Alert: return QBrush(QColor(QStringLiteral("#dc2626")));
            default: return QBrush(QColor(QStringLiteral("#64748b")));
            }
        }
        if (index.column() == ColPower) {
            if (!d.isControllableAppliance()) {
                return QBrush(QColor(QStringLiteral("#2563eb")));
            }
            return d.isApplianceOn()
                ? QBrush(QColor(QStringLiteral("#15803d")))
                : QBrush(QColor(QStringLiteral("#64748b")));
        }
        if (index.column() == ColHealth && d.healthScore < 70) {
            return QBrush(QColor(QStringLiteral("#dc2626")));
        }
    }

    if (role == Qt::FontRole && (index.column() == ColStatus || index.column() == ColPower || index.column() == ColName)) {
        QFont f;
        f.setBold(true);
        return f;
    }

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == ColPower || index.column() == ColHealth || index.column() == ColLastSeen || index.column() == ColRoom) {
            return int(Qt::AlignCenter);
        }
    }

    return {};
}

QVariant DeviceTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    switch (section) {
    case ColStatus: return QStringLiteral("连接");
    case ColPower: return QStringLiteral("开关状态");
    case ColName: return QStringLiteral("设备名称");
    case ColRoom: return QStringLiteral("所属房间");
    case ColType: return QStringLiteral("设备类型");
    case ColSummary: return QStringLiteral("实时参数/状态摘要");
    case ColHealth: return QStringLiteral("健康度");
    case ColLastSeen: return QStringLiteral("最后活跃");
    default: return {};
    }
}

void DeviceTableModel::setDevices(const QList<DeviceInfo> &devices)
{
    beginResetModel();
    m_devices = devices;
    m_idToRow.clear();
    for (int i = 0; i < m_devices.size(); ++i) {
        m_idToRow.insert(m_devices.at(i).deviceId, i);
    }
    endResetModel();
}

void DeviceTableModel::upsertDevice(const DeviceInfo &device)
{
    if (m_idToRow.contains(device.deviceId)) {
        const int row = m_idToRow.value(device.deviceId);
        m_devices[row] = device;
        emit dataChanged(index(row, 0), index(row, ColCount - 1));
    } else {
        const int row = m_devices.size();
        beginInsertRows(QModelIndex(), row, row);
        m_devices.append(device);
        m_idToRow.insert(device.deviceId, row);
        endInsertRows();
    }
}

DeviceInfo DeviceTableModel::deviceAt(int row) const
{
    if (row < 0 || row >= m_devices.size()) return {};
    return m_devices.at(row);
}

DeviceFilterProxyModel::DeviceFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
}

void DeviceFilterProxyModel::setRoomFilter(const QString &room)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_room = room;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_room = room;
    invalidateFilter();
#endif
}

void DeviceFilterProxyModel::setTypeFilter(const QString &typeKey)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_typeKey = typeKey;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_typeKey = typeKey;
    invalidateFilter();
#endif
}

void DeviceFilterProxyModel::setStatusFilter(const QString &statusKey)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_statusKey = statusKey;
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_statusKey = statusKey;
    invalidateFilter();
#endif
}

void DeviceFilterProxyModel::setKeywordFilter(const QString &keyword)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    m_keyword = keyword.trimmed();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    m_keyword = keyword.trimmed();
    invalidateFilter();
#endif
}

bool DeviceFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    const QModelIndex idx0 = sourceModel()->index(sourceRow, 0, sourceParent);
    if (!m_room.isEmpty() && m_room != QStringLiteral("全部房间")) {
        if (idx0.data(DeviceTableModel::RoomRole).toString() != m_room) return false;
    }
    if (!m_typeKey.isEmpty() && m_typeKey != QStringLiteral("all")) {
        if (idx0.data(DeviceTableModel::TypeKeyRole).toString() != m_typeKey) return false;
    }
    if (!m_statusKey.isEmpty() && m_statusKey != QStringLiteral("all")) {
        if (idx0.data(DeviceTableModel::StatusKeyRole).toString() != m_statusKey) return false;
    }
    if (!m_keyword.isEmpty()) {
        const QString id = idx0.data(DeviceTableModel::DeviceIdRole).toString();
        const QString name = sourceModel()->index(sourceRow, DeviceTableModel::ColName, sourceParent).data().toString();
        const QString room = idx0.data(DeviceTableModel::RoomRole).toString();
        const QString summary = sourceModel()->index(sourceRow, DeviceTableModel::ColSummary, sourceParent).data().toString();
        if (!id.contains(m_keyword, Qt::CaseInsensitive)
            && !name.contains(m_keyword, Qt::CaseInsensitive)
            && !room.contains(m_keyword, Qt::CaseInsensitive)
            && !summary.contains(m_keyword, Qt::CaseInsensitive)) {
            return false;
        }
    }
    return true;
}

} // namespace SmartHome
