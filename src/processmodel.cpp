#include "processmodel.h"

#include <QSet>

ProcessModel::ProcessModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int ProcessModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant ProcessModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const QVariantMap &row = m_rows.at(index.row());
    switch (role) {
    case KindRole: return row.value(QStringLiteral("kind"));
    case KeyRole: return row.value(QStringLiteral("key"));
    case PidRole: return row.value(QStringLiteral("pid"));
    case PpidRole: return row.value(QStringLiteral("ppid"));
    case NameRole: return row.value(QStringLiteral("name"));
    case SubRole: return row.value(QStringLiteral("sub"));
    case CpuRole: return row.value(QStringLiteral("cpu"));
    case MemoryRole: return row.value(QStringLiteral("memory"));
    case DiskRole: return row.value(QStringLiteral("disk"));
    case GpuRole: return row.value(QStringLiteral("gpu"));
    case StatusRole: return row.value(QStringLiteral("status"));
    case UserRole: return row.value(QStringLiteral("user"));
    case CategoryRole: return row.value(QStringLiteral("category"));
    case CountRole: return row.value(QStringLiteral("count"));
    case DepthRole: return row.value(QStringLiteral("depth"));
    case HasChildrenRole: return row.value(QStringLiteral("hasChildren"));
    case ExpandedRole: return row.value(QStringLiteral("expanded"));
    case ExeRole: return row.value(QStringLiteral("exe"));
    case CmdlineRole: return row.value(QStringLiteral("cmdline"));
    case NiceRole: return row.value(QStringLiteral("nice"));
    case ThreadsRole: return row.value(QStringLiteral("threads"));
    case StartTimeRole: return row.value(QStringLiteral("startTime"));
    case EfficiencyRole: return row.value(QStringLiteral("efficiency"));
    case SuspendedRole: return row.value(QStringLiteral("suspended"));
    case MemberCountRole: return row.value(QStringLiteral("count"));
    default: return {};
    }
}

QHash<int, QByteArray> ProcessModel::roleNames() const
{
    return {{KindRole, "kind"}, {KeyRole, "key"}, {PidRole, "pid"}, {PpidRole, "ppid"},
            {NameRole, "name"}, {SubRole, "sub"}, {CpuRole, "cpu"}, {MemoryRole, "memory"},
            {DiskRole, "disk"}, {GpuRole, "gpu"}, {StatusRole, "status"}, {UserRole, "user"},
            {CategoryRole, "category"}, {CountRole, "count"}, {DepthRole, "depth"},
            {HasChildrenRole, "hasChildren"}, {ExpandedRole, "expanded"}, {ExeRole, "exe"},
            {CmdlineRole, "cmdline"}, {NiceRole, "nice"}, {ThreadsRole, "threads"},
            {StartTimeRole, "startTime"}, {EfficiencyRole, "efficiency"},
            {SuspendedRole, "suspended"}};
}

QVariantMap ProcessModel::row(int index) const
{
    return index >= 0 && index < m_rows.size() ? m_rows.at(index) : QVariantMap{};
}

int ProcessModel::indexOfKey(const QString &key) const
{
    for (int i = 0; i < m_rows.size(); ++i)
        if (m_rows.at(i).value(QStringLiteral("key")).toString() == key)
            return i;
    return -1;
}

void ProcessModel::updateRow(int index, const QVariantMap &row)
{
    if (m_rows.at(index) == row) {
        m_rows[index] = row;
        return;
    }
    const QVariantMap old = m_rows.at(index);
    m_rows[index] = row;
    QVector<int> roles;
    const QList<int> candidates{KindRole, PidRole, PpidRole, NameRole, SubRole, CpuRole, MemoryRole,
                                DiskRole, GpuRole, StatusRole, UserRole, CategoryRole, CountRole,
                                DepthRole, HasChildrenRole, ExpandedRole, ExeRole, CmdlineRole,
                                NiceRole, ThreadsRole, StartTimeRole, EfficiencyRole, SuspendedRole};
    for (int role : candidates) {
        const QString field = QString::fromLatin1(roleNames().value(role));
        if (old.value(field) != row.value(field))
            roles.append(role);
    }
    if (!roles.isEmpty())
        emit dataChanged(this->index(index), this->index(index), roles);
}

void ProcessModel::setRows(const QVector<QVariantMap> &rows, bool reorder)
{
    QVector<QString> newKeys;
    newKeys.reserve(rows.size());
    for (const QVariantMap &row : rows)
        newKeys.append(row.value(QStringLiteral("key")).toString());

    const int previousCount = m_rows.size();
    if (!reorder) {
        // Keep the reader's position: remove disappeared rows, then insert new
        // ones next to the row that precedes them, and refresh the rest in
        // place. A hash of keys keeps this linear instead of a scan per row.
        QHash<QString, int> positions;
        positions.reserve(m_rows.size());
        for (int i = 0; i < m_rows.size(); ++i)
            positions.insert(m_rows.at(i).value(QStringLiteral("key")).toString(), i);

        QSet<QString> wanted;
        wanted.reserve(newKeys.size());
        for (const QString &key : newKeys)
            wanted.insert(key);

        for (int i = m_rows.size() - 1; i >= 0; --i) {
            const QString key = m_rows.at(i).value(QStringLiteral("key")).toString();
            if (wanted.contains(key))
                continue;
            beginRemoveRows({}, i, i);
            m_rows.removeAt(i);
            endRemoveRows();
            positions.remove(key);
            for (auto it = positions.begin(); it != positions.end(); ++it)
                if (it.value() > i)
                    --it.value();
        }

        for (int i = 0; i < rows.size(); ++i) {
            const QString key = newKeys.at(i);
            if (positions.contains(key))
                continue;
            int at = m_rows.size();
            if (i > 0) {
                const auto previous = positions.constFind(newKeys.at(i - 1));
                if (previous != positions.constEnd())
                    at = previous.value() + 1;
            }
            beginInsertRows({}, at, at);
            m_rows.insert(at, rows.at(i));
            endInsertRows();
            for (auto it = positions.begin(); it != positions.end(); ++it)
                if (it.value() >= at)
                    ++it.value();
            positions.insert(key, at);
        }

        for (int i = 0; i < rows.size(); ++i) {
            const auto existing = positions.constFind(newKeys.at(i));
            if (existing != positions.constEnd())
                updateRow(existing.value(), rows.at(i));
        }
        if (m_rows.size() != previousCount)
            emit countChanged();
        return;
    }

    bool sameOrder = newKeys.size() == m_rows.size();
    if (sameOrder) {
        for (int i = 0; i < newKeys.size(); ++i) {
            if (m_rows.at(i).value(QStringLiteral("key")).toString() != newKeys.at(i)) {
                sameOrder = false;
                break;
            }
        }
    }
    if (!sameOrder) {
        QSet<QString> oldKeys, newKeysSet;
        for (const QVariantMap &row : m_rows)
            oldKeys.insert(row.value(QStringLiteral("key")).toString());
        for (const QString &key : newKeys)
            newKeysSet.insert(key);
        if (oldKeys == newKeysSet) {
            // The same rows in a new order: let the view relayout instead of
            // resetting it, so the reader keeps the scroll position.
            emit layoutAboutToBeChanged({}, QAbstractItemModel::VerticalSortHint);
            m_rows = rows;
            emit layoutChanged({}, QAbstractItemModel::VerticalSortHint);
            if (!rows.isEmpty())
                emit dataChanged(index(0), index(rows.size() - 1));
            return;
        }
        beginResetModel();
        m_rows = rows;
        endResetModel();
        emit countChanged();
        return;
    }
    for (int i = 0; i < rows.size(); ++i)
        updateRow(i, rows.at(i));
}
