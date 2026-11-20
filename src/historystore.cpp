#include "historystore.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {
qint64 rangeMilliseconds(const QString &range)
{
    if (range == QLatin1String("1h"))
        return 3600LL * 1000;
    if (range == QLatin1String("6h"))
        return 6 * 3600LL * 1000;
    if (range == QLatin1String("1d"))
        return 24 * 3600LL * 1000;
    if (range == QLatin1String("30d"))
        return 30LL * 24 * 3600 * 1000;
    return 7LL * 24 * 3600 * 1000;
}
}

QString HistoryStore::defaultDirectory()
{
    return QDir::homePath() + QStringLiteral("/.local/state/aigpart-argus/history");
}

HistoryStore::HistoryStore(const QString &directory, const QString &connection)
    : m_directory(directory.isEmpty() ? defaultDirectory() : directory),
      m_connection(connection.isEmpty()
                       ? QStringLiteral("aigpart-argus-history-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces))
                       : connection),
      m_path(m_directory + QStringLiteral("/history.db"))
{
    QDir().mkpath(m_directory);
}

HistoryStore::~HistoryStore()
{
    if (m_db.isValid()) {
        m_db.close();
        m_db = QSqlDatabase();
    }
    QSqlDatabase::removeDatabase(m_connection);
}

bool HistoryStore::open()
{
    if (isOpen())
        return true;
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    m_db.setDatabaseName(m_path);
    m_db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=3000"));
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return false;
    }
    QSqlQuery pragma(m_db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    pragma.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    return ensureSchema();
}

bool HistoryStore::ensureSchema()
{
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS samples("
            "ts INTEGER PRIMARY KEY, cpu REAL, mem INTEGER, mem_total INTEGER, "
            "disk_r REAL, disk_w REAL, net_r REAL, net_t REAL, gpu REAL)"))) {
        m_error = query.lastError().text();
        return false;
    }
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS top_procs("
            "ts INTEGER, pid INTEGER, name TEXT, cpu REAL, mem INTEGER, "
            "PRIMARY KEY(ts, pid))"))) {
        m_error = query.lastError().text();
        return false;
    }
    if (!query.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS top_procs_ts ON top_procs(ts)"))) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}

bool HistoryStore::record(qint64 timestamp, const QVariantMap &frame)
{
    if (!isOpen() && !open())
        return false;

    QSqlQuery query(m_db);
    m_db.transaction();
    query.prepare(QStringLiteral(
        "INSERT OR REPLACE INTO samples(ts,cpu,mem,mem_total,disk_r,disk_w,net_r,net_t,gpu) "
        "VALUES(?,?,?,?,?,?,?,?,?)"));
    query.addBindValue(timestamp);
    query.addBindValue(frame.value(QStringLiteral("cpu")).toDouble());
    query.addBindValue(frame.value(QStringLiteral("mem")).toLongLong());
    query.addBindValue(frame.value(QStringLiteral("memTotal")).toLongLong());
    query.addBindValue(frame.value(QStringLiteral("diskRead")).toDouble());
    query.addBindValue(frame.value(QStringLiteral("diskWrite")).toDouble());
    query.addBindValue(frame.value(QStringLiteral("netRx")).toDouble());
    query.addBindValue(frame.value(QStringLiteral("netTx")).toDouble());
    query.addBindValue(frame.value(QStringLiteral("gpu")).toDouble());
    if (!query.exec()) {
        m_error = query.lastError().text();
        m_db.rollback();
        return false;
    }

    query.prepare(QStringLiteral("DELETE FROM top_procs WHERE ts=?"));
    query.addBindValue(timestamp);
    query.exec();

    query.prepare(QStringLiteral("INSERT OR REPLACE INTO top_procs(ts,pid,name,cpu,mem) VALUES(?,?,?,?,?)"));
    const QVariantList top = frame.value(QStringLiteral("procs")).toList();
    for (const QVariant &entry : top) {
        const QVariantMap proc = entry.toMap();
        query.addBindValue(timestamp);
        query.addBindValue(proc.value(QStringLiteral("pid")).toInt());
        query.addBindValue(proc.value(QStringLiteral("name")).toString());
        query.addBindValue(proc.value(QStringLiteral("cpu")).toDouble());
        query.addBindValue(proc.value(QStringLiteral("mem")).toLongLong());
        if (!query.exec()) {
            m_error = query.lastError().text();
            m_db.rollback();
            return false;
        }
    }
    return m_db.commit();
}

QVariantMap HistoryStore::load(const QString &range, int maxPoints)
{
    QVariantMap result{{QStringLiteral("times"), QVariantList{}},
                       {QStringLiteral("cpu"), QVariantList{}},
                       {QStringLiteral("mem"), QVariantList{}},
                       {QStringLiteral("memTotal"), 0LL},
                       {QStringLiteral("diskRead"), QVariantList{}},
                       {QStringLiteral("diskWrite"), QVariantList{}},
                       {QStringLiteral("netRx"), QVariantList{}},
                       {QStringLiteral("netTx"), QVariantList{}},
                       {QStringLiteral("gpu"), QVariantList{}},
                       {QStringLiteral("start"), 0LL},
                       {QStringLiteral("end"), 0LL},
                       {QStringLiteral("range"), range},
                       {QStringLiteral("empty"), true}};
    if (!isOpen() && !open())
        return result;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 window = rangeMilliseconds(range);
    const qint64 start = now - window;
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT ts,cpu,mem,mem_total,disk_r,disk_w,net_r,net_t,gpu FROM samples "
        "WHERE ts>=? ORDER BY ts"));
    query.addBindValue(start);
    if (!query.exec()) {
        m_error = query.lastError().text();
        return result;
    }

    struct Bucket {
        qint64 sumTs = 0;
        int count = 0;
        double cpu = 0;
        double mem = 0;
        double diskRead = 0;
        double diskWrite = 0;
        double netRx = 0;
        double netTx = 0;
        double gpu = 0;
        qint64 memTotal = 0;
    };

    const qint64 bucketMs = qMax<qint64>(1000, window / qMax(1, maxPoints));
    QVector<Bucket> buckets;
    qint64 firstTs = 0, lastTs = 0;
    while (query.next()) {
        const qint64 ts = query.value(0).toLongLong();
        if (firstTs == 0)
            firstTs = ts;
        lastTs = ts;
        const int index = int((ts - start) / bucketMs);
        if (index < 0)
            continue;
        if (buckets.size() <= index)
            buckets.resize(index + 1);
        Bucket &bucket = buckets[index];
        bucket.sumTs += ts;
        ++bucket.count;
        bucket.cpu += query.value(1).toDouble();
        bucket.mem += query.value(2).toDouble();
        bucket.memTotal = query.value(3).toLongLong();
        bucket.diskRead += query.value(4).toDouble();
        bucket.diskWrite += query.value(5).toDouble();
        bucket.netRx += query.value(6).toDouble();
        bucket.netTx += query.value(7).toDouble();
        bucket.gpu += query.value(8).toDouble();
    }

    QVariantList times, cpu, mem, diskRead, diskWrite, netRx, netTx, gpu;
    for (const Bucket &bucket : buckets) {
        if (bucket.count == 0)
            continue;
        const double divisor = bucket.count;
        times.append(bucket.sumTs / bucket.count);
        cpu.append(bucket.cpu / divisor);
        mem.append(bucket.mem / divisor);
        diskRead.append(bucket.diskRead / divisor);
        diskWrite.append(bucket.diskWrite / divisor);
        netRx.append(bucket.netRx / divisor);
        netTx.append(bucket.netTx / divisor);
        gpu.append(bucket.gpu / divisor);
    }

    result.insert(QStringLiteral("times"), times);
    result.insert(QStringLiteral("cpu"), cpu);
    result.insert(QStringLiteral("mem"), mem);
    result.insert(QStringLiteral("diskRead"), diskRead);
    result.insert(QStringLiteral("diskWrite"), diskWrite);
    result.insert(QStringLiteral("netRx"), netRx);
    result.insert(QStringLiteral("netTx"), netTx);
    result.insert(QStringLiteral("gpu"), gpu);
    result.insert(QStringLiteral("memTotal"), buckets.isEmpty() ? 0 : buckets.last().memTotal);
    result.insert(QStringLiteral("start"), firstTs);
    result.insert(QStringLiteral("end"), lastTs);
    result.insert(QStringLiteral("empty"), times.isEmpty());
    return result;
}

QVariantList HistoryStore::topAt(qint64 timestamp, int limit)
{
    QVariantList rows;
    if (!isOpen() && !open())
        return rows;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT ts FROM samples WHERE ts<=? ORDER BY ts DESC LIMIT 1"));
    query.addBindValue(timestamp);
    qint64 frame = -1;
    if (query.exec() && query.next())
        frame = query.value(0).toLongLong();
    if (frame < 0) {
        query.prepare(QStringLiteral("SELECT ts FROM samples WHERE ts>=? ORDER BY ts ASC LIMIT 1"));
        query.addBindValue(timestamp);
        if (query.exec() && query.next())
            frame = query.value(0).toLongLong();
    }
    if (frame < 0)
        return rows;

    query.prepare(QStringLiteral(
        "SELECT pid,name,cpu,mem FROM top_procs WHERE ts=? ORDER BY cpu DESC, mem DESC LIMIT ?"));
    query.addBindValue(frame);
    query.addBindValue(limit);
    if (!query.exec())
        return rows;
    while (query.next()) {
        rows.append(QVariantMap{{QStringLiteral("pid"), query.value(0).toInt()},
                                {QStringLiteral("name"), query.value(1).toString()},
                                {QStringLiteral("cpu"), query.value(2).toDouble()},
                                {QStringLiteral("mem"), query.value(3).toLongLong()},
                                {QStringLiteral("time"), frame}});
    }
    return rows;
}

qint64 HistoryStore::bytes() const
{
    qint64 total = QFileInfo(m_path).size();
    total += QFileInfo(m_path + QStringLiteral("-wal")).size();
    total += QFileInfo(m_path + QStringLiteral("-shm")).size();
    return total;
}

void HistoryStore::clear()
{
    if (!isOpen() && !open())
        return;
    QSqlQuery query(m_db);
    query.exec(QStringLiteral("DELETE FROM top_procs"));
    query.exec(QStringLiteral("DELETE FROM samples"));
    query.exec(QStringLiteral("VACUUM"));
}

void HistoryStore::prune(qint64 keepMilliseconds)
{
    if (!isOpen() && !open())
        return;
    const qint64 cutoff = QDateTime::currentMSecsSinceEpoch() - keepMilliseconds;
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("DELETE FROM samples WHERE ts<?"));
    query.addBindValue(cutoff);
    query.exec();
    query.prepare(QStringLiteral("DELETE FROM top_procs WHERE ts NOT IN (SELECT ts FROM samples)"));
    query.exec();
}
