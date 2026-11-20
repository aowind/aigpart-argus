#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// SQLite store for the sampled system history. One frame every five seconds,
// kept for seven days: a few megabytes for a week, and far quicker to query
// than replaying a pile of JSON lines.
class HistoryStore {
public:
    explicit HistoryStore(const QString &directory = {}, const QString &connection = {});
    ~HistoryStore();

    bool open();
    QString lastError() const { return m_error; }
    bool isOpen() const { return m_db.isValid() && m_db.isOpen(); }

    bool record(qint64 timestamp, const QVariantMap &frame);
    // Returns time, cpu, mem, diskRead, diskWrite, netRx, netTx and gpu arrays,
    // averaged into at most maxPoints buckets.
    QVariantMap load(const QString &range, int maxPoints = 600);
    QVariantList topAt(qint64 timestamp, int limit = 8);
    qint64 bytes() const;
    void clear();
    void prune(qint64 keepMilliseconds = 7LL * 24 * 3600 * 1000);

    static QString defaultDirectory();

private:
    QString m_directory;
    QString m_connection;
    QString m_path;
    QString m_error;
    QSqlDatabase m_db;
    bool ensureSchema();
};
