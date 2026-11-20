#pragma once

#include <QAbstractListModel>
#include <QVector>

// A list model of already-flattened table rows. Rows are updated in place and
// new processes are inserted where the backend wants them, so the reader's
// scroll position survives the once-a-second refresh.
class ProcessModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Kind { ProcessRow = 0, AppRow = 1, CategoryRow = 2 };
    enum Role {
        KindRole = Qt::UserRole + 1,
        KeyRole,
        PidRole,
        PpidRole,
        NameRole,
        SubRole,
        CpuRole,
        MemoryRole,
        DiskRole,
        GpuRole,
        StatusRole,
        UserRole,
        CategoryRole,
        CountRole,
        DepthRole,
        HasChildrenRole,
        ExpandedRole,
        ExeRole,
        CmdlineRole,
        NiceRole,
        ThreadsRole,
        StartTimeRole,
        EfficiencyRole,
        SuspendedRole,
        MemberCountRole
    };
    Q_ENUM(Kind)

    explicit ProcessModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_rows.size(); }

    void setRows(const QVector<QVariantMap> &rows, bool reorder);
    Q_INVOKABLE QVariantMap row(int index) const;
    int indexOfKey(const QString &key) const;

signals:
    void countChanged();

private:
    void updateRow(int index, const QVariantMap &row);
    QVector<QVariantMap> m_rows;
};
