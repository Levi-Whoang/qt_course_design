#pragma once

#include "common/DeviceTypes.h"

#include <QAbstractTableModel>
#include <QList>

namespace SmartHome {

class AlertTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column {
        ColLevel = 0,
        ColStatus,
        ColTime,
        ColRoom,
        ColDevice,
        ColTitle,
        ColMessage,
        ColRemark,
        ColCount
    };

    enum Role {
        AlertIdRole = Qt::UserRole + 1
    };

    explicit AlertTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void setAlerts(const QList<AlertRecord> &alerts);
    AlertRecord alertAt(int row) const;

private:
    QList<AlertRecord> m_alerts;
};

} // namespace SmartHome
