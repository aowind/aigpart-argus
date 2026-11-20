#include "procparse.h"

#include <QFile>
#include <QRegularExpression>

QString readTextFile(const QString &path, qint64 limit)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.read(limit));
}

ProcStat parseProcStat(const QString &line)
{
    ProcStat stat;
    const int open = line.indexOf('(');
    const int close = line.lastIndexOf(')');
    if (open < 0 || close <= open)
        return stat;

    stat.pid = line.left(open).trimmed().toInt();
    stat.comm = line.mid(open + 1, close - open - 1);

    const QStringList rest = line.mid(close + 1).split(' ', Qt::SkipEmptyParts);
    if (rest.size() < 22)
        return stat;

    auto value = [&rest](int index) { return rest.value(index).toLongLong(); };
    stat.state = rest.value(0).isEmpty() ? '?' : rest.value(0).at(0).toLatin1();
    stat.ppid = rest.value(1).toInt();
    stat.utime = value(11);
    stat.stime = value(12);
    stat.cutime = value(13);
    stat.cstime = value(14);
    stat.priority = rest.value(15).toInt();
    stat.nice = rest.value(16).toInt();
    stat.threads = rest.value(17).toInt();
    stat.starttime = value(19);
    stat.vsize = value(20);
    stat.rssPages = value(21);
    if (rest.size() > 36)
        stat.processor = rest.value(36).toInt();
    stat.valid = true;
    return stat;
}

QStringList parseCmdline(const QByteArray &data)
{
    QStringList arguments;
    for (const QByteArray &part : data.split('\0')) {
        if (part.isEmpty())
            continue;
        arguments.append(QString::fromUtf8(part));
    }
    return arguments;
}

QHash<QString, QString> parseProcStatus(const QString &text)
{
    QHash<QString, QString> values;
    for (const QString &line : text.split('\n')) {
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        values.insert(line.left(colon).trimmed(), line.mid(colon + 1).trimmed());
    }
    return values;
}

QVector<CpuTick> parseCpuStat(const QString &text)
{
    QVector<CpuTick> cpus;
    static const QRegularExpression spaces("\\s+");
    for (const QString &line : text.split('\n')) {
        if (!line.startsWith(QLatin1String("cpu")))
            continue;
        const QStringList fields = line.split(spaces, Qt::SkipEmptyParts);
        if (fields.size() < 5 || fields.first() == QLatin1String("cpu"))
            continue;
        CpuTick tick;
        for (int i = 1; i < fields.size(); ++i)
            tick.total += fields.at(i).toLongLong();
        tick.idle = fields.value(4).toLongLong();
        if (fields.size() > 5)
            tick.idle += fields.value(5).toLongLong();
        cpus.append(tick);
    }
    return cpus;
}

MemoryInfo parseMemInfo(const QString &text)
{
    MemoryInfo info;
    static const QRegularExpression spaces("\\s+");
    auto kb = [](const QString &line) {
        const QStringList fields = line.split(spaces, Qt::SkipEmptyParts);
        return fields.value(1).toLongLong() * 1024;
    };
    for (const QString &line : text.split('\n')) {
        if (line.startsWith(QLatin1String("MemTotal:")))
            info.total = kb(line);
        else if (line.startsWith(QLatin1String("MemFree:")))
            info.free = kb(line);
        else if (line.startsWith(QLatin1String("MemAvailable:")))
            info.available = kb(line);
        else if (line.startsWith(QLatin1String("Buffers:")))
            info.buffers = kb(line);
        else if (line.startsWith(QLatin1String("Cached:")))
            info.cached = kb(line);
        else if (line.startsWith(QLatin1String("SReclaimable:")))
            info.reclaimable = kb(line);
        else if (line.startsWith(QLatin1String("Shmem:")))
            info.shmem = kb(line);
        else if (line.startsWith(QLatin1String("SwapTotal:")))
            info.swapTotal = kb(line);
        else if (line.startsWith(QLatin1String("SwapFree:")))
            info.swapFree = kb(line);
    }
    if (info.available <= 0)
        info.available = info.free + info.buffers + info.cached;
    return info;
}

QVector<DiskSample> parseDiskStats(const QString &text)
{
    QVector<DiskSample> disks;
    for (const QString &line : text.split('\n')) {
        const QStringList fields = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (fields.size() < 14)
            continue;
        DiskSample sample;
        sample.name = fields.at(2);
        sample.readSectors = fields.value(5).toLongLong();
        sample.writeSectors = fields.value(9).toLongLong();
        sample.ioMs = fields.value(12).toLongLong();
        disks.append(sample);
    }
    return disks;
}

QVector<NetSample> parseNetDev(const QString &text)
{
    QVector<NetSample> interfaces;
    const QStringList lines = text.split('\n');
    for (const QString &line : lines) {
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        const QString name = line.left(colon).trimmed();
        if (name.isEmpty() || name == QLatin1String("Inter-|   Receive")
            || name == QLatin1String(" face"))
            continue;
        const QStringList fields = line.mid(colon + 1).split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (fields.size() < 16)
            continue;
        NetSample sample;
        sample.name = name;
        sample.rxBytes = fields.value(0).toLongLong();
        sample.txBytes = fields.value(8).toLongLong();
        interfaces.append(sample);
    }
    return interfaces;
}

namespace {
struct Endpoint {
    QString address;
    int port = -1;
};

Endpoint splitEndpoint(const QString &input)
{
    Endpoint endpoint;
    QString value = input.trimmed();
    const int scope = value.indexOf(QLatin1Char('%'));
    if (scope > 0) {
        int end = value.indexOf(QLatin1Char(']'), scope);
        if (end < 0)
            end = value.indexOf(QLatin1Char(':'), scope);
        if (end < 0)
            end = value.size();
        value.remove(scope, end - scope);
    }
    if (value.startsWith(QLatin1Char('['))) {
        const int close = value.indexOf(QLatin1Char(']'));
        if (close > 0) {
            endpoint.address = value.mid(1, close - 1);
            if (value.mid(close + 1).startsWith(QLatin1Char(':')))
                endpoint.port = value.mid(close + 2).toInt();
            return endpoint;
        }
    }
    const int colon = value.lastIndexOf(QLatin1Char(':'));
    if (colon >= 0) {
        endpoint.address = value.left(colon);
        const QString port = value.mid(colon + 1);
        if (port != QLatin1String("*"))
            endpoint.port = port.toInt();
    } else {
        endpoint.address = value;
    }
    if (endpoint.address == QLatin1String("*"))
        endpoint.address.clear();
    if (endpoint.address == QLatin1String("0.0.0.0"))
        endpoint.address = QStringLiteral("*");
    return endpoint;
}
}

QVector<SocketRow> parseSs(const QString &text)
{
    QVector<SocketRow> rows;
    static const QRegularExpression linePattern(
        QStringLiteral("^(\\S+)\\s+(\\S+)\\s+\\d+\\s+\\d+\\s+(\\S+)\\s+(\\S+)(?:\\s+(.*))?$"));
    static const QRegularExpression pidPattern(QStringLiteral("pid=(\\d+)"));
    static const QRegularExpression namePattern(QStringLiteral("users:\\(\\(\"([^\"]*)\""));

    for (const QString &line : text.split('\n')) {
        const auto match = linePattern.match(line.trimmed());
        if (!match.hasMatch())
            continue;
        SocketRow row;
        row.protocol = match.captured(1);
        row.state = match.captured(2);
        const Endpoint local = splitEndpoint(match.captured(3));
        const Endpoint peer = splitEndpoint(match.captured(4));
        row.localAddress = local.address;
        row.localPort = local.port;
        row.peerAddress = peer.address;
        row.peerPort = peer.port;

        const QString processField = match.captured(5);
        if (!processField.isEmpty()) {
            const auto pid = pidPattern.match(processField);
            if (pid.hasMatch())
                row.pid = pid.captured(1).toInt();
            const auto name = namePattern.match(processField);
            if (name.hasMatch())
                row.process = name.captured(1);
        }
        if (row.process.isEmpty() && row.pid < 0)
            row.process = QStringLiteral("—");
        rows.append(row);
    }
    return rows;
}
