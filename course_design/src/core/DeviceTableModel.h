#pragma once

#include "common/DeviceTypes.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QList>
#include <QSortFilterProxyModel>

namespace SmartHome {

class DeviceTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column {
        ColStatus = 0,
        ColPower,
        ColName,
        ColRoom,
        ColType,
        ColSummary,
        ColHealth,
        ColLastSeen,
        ColCount
    };

    enum Role {
        DeviceIdRole = Qt::UserRole + 1,
        RoomRole,
        TypeKeyRole,
        StatusKeyRole
    };

    explicit DeviceTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void setDevices(const QList<DeviceInfo> &devices);
    void upsertDevice(const DeviceInfo &device);
    DeviceInfo deviceAt(int row) const;

private:
    QList<DeviceInfo> m_devices;
    QHash<QString, int> m_idToRow;
};

class DeviceFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit DeviceFilterProxyModel(QObject *parent = nullptr);

    void setRoomFilter(const QString &room);
    void setTypeFilter(const QString &typeKey);
    void setStatusFilter(const QString &statusKey);
    void setKeywordFilter(const QString &keyword);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    QString m_room;
    QString m_typeKey;
    QString m_statusKey;
    QString m_keyword;
};

} // namespace SmartHome
