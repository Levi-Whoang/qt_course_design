#pragma once

#include "common/DeviceTypes.h"

#include <QAbstractTableModel>
#include <QList>

namespace SmartHome {

class CommLogTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column {
        ColTime = 0,
        ColDir,
        ColDevice,
        ColType,
        ColSeq,
        ColValid,
        ColNote,
        ColCount
    };

    explicit CommLogTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void prependEntry(const CommLogEntry &entry);
    void clear();
    CommLogEntry entryAt(int row) const;

private:
    static constexpr int kMaxEntries = 800;
    QList<CommLogEntry> m_entries;
};

} // namespace SmartHome
