#include "core/CommLogTableModel.h"

#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QFont>

namespace SmartHome {

CommLogTableModel::CommLogTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int CommLogTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

int CommLogTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColCount;
}

QVariant CommLogTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) return {};
    const CommLogEntry &e = m_entries.at(index.row());

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColTime: return QDateTime::fromMSecsSinceEpoch(e.timestampMs).toString(QStringLiteral("HH:mm:ss.zzz"));
        case ColDir: return e.direction;
        case ColDevice: return e.deviceId.isEmpty() ? QStringLiteral("-") : e.deviceId;
        case ColType: return e.msgType;
        case ColSeq: return e.seq > 0 ? QString::number(e.seq) : QStringLiteral("-");
        case ColValid: return e.valid ? QStringLiteral("正常") : QStringLiteral("异常");
        case ColNote: return e.note;
        default: return {};
        }
    }

    if (role == Qt::ForegroundRole) {
        if (!e.valid) return QBrush(QColor(QStringLiteral("#dc2626")));
        if (index.column() == ColDir) {
            if (e.direction == QStringLiteral("TX")) return QBrush(QColor(QStringLiteral("#2563eb")));
            if (e.direction == QStringLiteral("RX")) return QBrush(QColor(QStringLiteral("#15803d")));
            return QBrush(QColor(QStringLiteral("#64748b")));
        }
    }

    if (role == Qt::FontRole && (index.column() == ColDir || index.column() == ColValid)) {
        QFont f;
        f.setBold(true);
        return f;
    }

    return {};
}

QVariant CommLogTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
    case ColTime: return QStringLiteral("时间");
    case ColDir: return QStringLiteral("方向");
    case ColDevice: return QStringLiteral("设备ID");
    case ColType: return QStringLiteral("消息类型");
    case ColSeq: return QStringLiteral("序号");
    case ColValid: return QStringLiteral("校验");
    case ColNote: return QStringLiteral("说明");
    default: return {};
    }
}

void CommLogTableModel::prependEntry(const CommLogEntry &entry)
{
    beginInsertRows(QModelIndex(), 0, 0);
    m_entries.prepend(entry);
    endInsertRows();

    if (m_entries.size() > kMaxEntries) {
        beginRemoveRows(QModelIndex(), kMaxEntries, m_entries.size() - 1);
        while (m_entries.size() > kMaxEntries) {
            m_entries.removeLast();
        }
        endRemoveRows();
    }
}

void CommLogTableModel::clear()
{
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

CommLogEntry CommLogTableModel::entryAt(int row) const
{
    if (row < 0 || row >= m_entries.size()) return {};
    return m_entries.at(row);
}

} // namespace SmartHome
