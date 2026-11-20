#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

// Pure parsing helpers for the files under /proc and the text output of ss.
// They are kept free of application state so the tests can exercise them
// without a display or a running sampler.

struct ProcStat {
    int pid = -1;
    QString comm;
    char state = '?';
    int ppid = -1;
    qint64 utime = 0;
    qint64 stime = 0;
    qint64 cutime = 0;
    qint64 cstime = 0;
    int priority = 0;
    int nice = 0;
    int threads = 0;
    qint64 starttime = 0;
    qint64 vsize = 0;
    qint64 rssPages = 0;
    int processor = -1;
    bool valid = false;
};

struct CpuTick {
    qint64 total = 0;
    qint64 idle = 0;
};

struct DiskSample {
    QString name;
    qint64 readSectors = 0;
    qint64 writeSectors = 0;
    qint64 ioMs = 0;
};

struct NetSample {
    QString name;
    qint64 rxBytes = 0;
    qint64 txBytes = 0;
};

struct SocketRow {
    QString protocol;
    QString state;
    QString localAddress;
    int localPort = -1;
    QString peerAddress;
    int peerPort = -1;
    int pid = -1;
    QString process;
};

struct MemoryInfo {
    qint64 total = 0;
    qint64 free = 0;
    qint64 available = 0;
    qint64 buffers = 0;
    qint64 cached = 0;
    qint64 reclaimable = 0;
    qint64 shmem = 0;
    qint64 swapTotal = 0;
    qint64 swapFree = 0;
};

QString readTextFile(const QString &path, qint64 limit = 1 << 20);
ProcStat parseProcStat(const QString &line);
QStringList parseCmdline(const QByteArray &data);
QHash<QString, QString> parseProcStatus(const QString &text);
QVector<CpuTick> parseCpuStat(const QString &text);
MemoryInfo parseMemInfo(const QString &text);
QVector<DiskSample> parseDiskStats(const QString &text);
QVector<NetSample> parseNetDev(const QString &text);
QVector<SocketRow> parseSs(const QString &text);
