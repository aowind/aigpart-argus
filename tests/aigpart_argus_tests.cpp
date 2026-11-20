#include <QDir>
#include <unistd.h>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>

#include "fileusage.h"
#include "historystore.h"
#include "procparse.h"
#include "theme.h"
#include "translator.h"

class AigpartArgusTests : public QObject {
    Q_OBJECT

private slots:
    void parsesProcessStat();
    void parsesCpuStatWithoutAggregate();
    void parsesMemoryWithPaddedFields();
    void parsesDiskAndNetworkCounters();
    void parsesSockets();
    void storesAndReadsHistory();
    void findsOpenFileUsers();
    void readsThemeAccent();
    void loadsLanguageCatalog();
};

void AigpartArgusTests::parsesProcessStat()
{
    QFile stat(QStringLiteral("/proc/self/stat"));
    QVERIFY(stat.open(QIODevice::ReadOnly));
    const ProcStat parsed = parseProcStat(QString::fromUtf8(stat.readAll()));
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.pid, int(getpid()));
    QVERIFY(!parsed.comm.isEmpty());
    QVERIFY(parsed.ppid > 0);
    QVERIFY(parsed.threads >= 1);
    QVERIFY(parsed.starttime > 0);
}

void AigpartArgusTests::parsesCpuStatWithoutAggregate()
{
    const QString text = QStringLiteral(
        "cpu  100 0 100 800 0 0 0 0 0 0\n"
        "cpu0 50 0 50 400 0 0 0 0 0 0\n"
        "cpu1 50 0 50 400 0 0 0 0 0 0\n");
    const QVector<CpuTick> ticks = parseCpuStat(text);
    QCOMPARE(ticks.size(), 2);
    QCOMPARE(ticks.at(0).total, qint64(500));
    QCOMPARE(ticks.at(0).idle, qint64(400));
    QCOMPARE(ticks.at(1).total, qint64(500));
}

void AigpartArgusTests::parsesMemoryWithPaddedFields()
{
    const QString text = QStringLiteral(
        "MemTotal:        7030272 kB\n"
        "MemFree:         1432524 kB\n"
        "MemAvailable:    3650496 kB\n"
        "Buffers:           40960 kB\n"
        "Cached:          2874462 kB\n"
        "SReclaimable:     100000 kB\n"
        "Shmem:             50000 kB\n"
        "SwapTotal:      14397472 kB\n"
        "SwapFree:       14200000 kB\n");
    const MemoryInfo info = parseMemInfo(text);
    QCOMPARE(info.total, qint64(7030272) * 1024);
    QCOMPARE(info.available, qint64(3650496) * 1024);
    QCOMPARE(info.cached, qint64(2874462) * 1024);
    QCOMPARE(info.swapTotal - info.swapFree, qint64(197472) * 1024);
}

void AigpartArgusTests::parsesDiskAndNetworkCounters()
{
    const QString diskText = QStringLiteral(
        "   8       0 sda 100 0 2000 50 300 0 4000 60 0 70 80 0 0 0 0 0 0\n"
        "   8       1 sda1 10 0 20 3 4 0 5 6 0 7 8 0 0 0 0 0 0\n");
    const QVector<DiskSample> disks = parseDiskStats(diskText);
    QCOMPARE(disks.size(), 2);
    QCOMPARE(disks.at(0).name, QStringLiteral("sda"));
    QCOMPARE(disks.at(0).readSectors, qint64(2000));
    QCOMPARE(disks.at(0).writeSectors, qint64(4000));
    QCOMPARE(disks.at(0).ioMs, qint64(70));

    const QString netText = QStringLiteral(
        "Inter-|   Receive                                                |  Transmit\n"
        " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
        "    lo: 100 1 0 0 0 0 0 0 200 2 0 0 0 0 0 0\n"
        "enp3s0: 1000 10 0 0 0 0 0 0 2000 20 0 0 0 0 0 0\n");
    const QVector<NetSample> net = parseNetDev(netText);
    QCOMPARE(net.size(), 2);
    QCOMPARE(net.at(0).name, QStringLiteral("lo"));
    QCOMPARE(net.at(0).rxBytes, qint64(100));
    QCOMPARE(net.at(0).txBytes, qint64(200));
    QCOMPARE(net.at(1).name, QStringLiteral("enp3s0"));
}

void AigpartArgusTests::parsesSockets()
{
    const QString text = QStringLiteral(
        "tcp   LISTEN 0      4096     127.0.0.1:631      0.0.0.0:*    users:((\"cupsd\",pid=123,fd=7))\n"
        "tcp   ESTAB  0      0        192.168.7.67:52144 203.0.113.10:443\n"
        "udp   UNCONN 0      0        127.0.0.53%lo:53    0.0.0.0:*\n"
        "tcp6  LISTEN 0      128      [::]:22            [::]:*     users:((\"sshd\",pid=456,fd=3))\n");
    const QVector<SocketRow> rows = parseSs(text);
    QCOMPARE(rows.size(), 4);
    QCOMPARE(rows.at(0).protocol, QStringLiteral("tcp"));
    QCOMPARE(rows.at(0).state, QStringLiteral("LISTEN"));
    QCOMPARE(rows.at(0).localAddress, QStringLiteral("127.0.0.1"));
    QCOMPARE(rows.at(0).localPort, 631);
    QCOMPARE(rows.at(0).pid, 123);
    QCOMPARE(rows.at(0).process, QStringLiteral("cupsd"));
    QCOMPARE(rows.at(1).localPort, 52144);
    QCOMPARE(rows.at(1).peerAddress, QStringLiteral("203.0.113.10"));
    QCOMPARE(rows.at(1).peerPort, 443);
    QCOMPARE(rows.at(2).localAddress, QStringLiteral("127.0.0.53"));
    QCOMPARE(rows.at(2).localPort, 53);
    QCOMPARE(rows.at(3).localAddress, QStringLiteral("::"));
    QCOMPARE(rows.at(3).localPort, 22);
    QCOMPARE(rows.at(3).pid, 456);
}

void AigpartArgusTests::storesAndReadsHistory()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    HistoryStore store(directory.path(), QStringLiteral("aigpart-argus-test-history"));
    QVERIFY(store.open());

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (int i = 0; i < 3; ++i) {
        const qint64 time = now - 10000 + i * 5000;
        const QVariantMap frame{{QStringLiteral("cpu"), 10.0 + i},
                                {QStringLiteral("mem"), qint64(1000 + i)},
                                {QStringLiteral("memTotal"), qint64(10000)},
                                {QStringLiteral("diskRead"), 100.0},
                                {QStringLiteral("diskWrite"), 200.0},
                                {QStringLiteral("netRx"), 300.0},
                                {QStringLiteral("netTx"), 400.0},
                                {QStringLiteral("gpu"), 5.0},
                                {QStringLiteral("procs"), QVariantList{QVariantMap{
                                     {QStringLiteral("pid"), 42},
                                     {QStringLiteral("name"), QStringLiteral("test")},
                                     {QStringLiteral("cpu"), 7.0},
                                     {QStringLiteral("mem"), qint64(512)}}}}};
        QVERIFY(store.record(time, frame));
    }

    const QVariantMap loaded = store.load(QStringLiteral("1h"));
    QCOMPARE(loaded.value(QStringLiteral("empty")).toBool(), false);
    QVERIFY(loaded.value(QStringLiteral("times")).toList().size() >= 2);
    QCOMPARE(loaded.value(QStringLiteral("memTotal")).toLongLong(), qint64(10000));

    const QVariantList top = store.topAt(now - 5000, 4);
    QCOMPARE(top.size(), 1);
    QCOMPARE(top.at(0).toMap().value(QStringLiteral("pid")).toInt(), 42);

    store.clear();
    const QVariantMap cleared = store.load(QStringLiteral("1h"));
    QCOMPARE(cleared.value(QStringLiteral("empty")).toBool(), true);
}

void AigpartArgusTests::findsOpenFileUsers()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("held.txt"));
    QFile held(path);
    QVERIFY(held.open(QIODevice::WriteOnly));
    held.write("hello");
    held.flush();

    int scanned = 0;
    const QVariantList users = findFileUsers(path, &scanned);
    QVERIFY(scanned > 0);
    bool found = false;
    for (const QVariant &entry : users) {
        const QVariantMap map = entry.toMap();
        if (map.value(QStringLiteral("pid")).toInt() == int(getpid())) {
            found = true;
            QVERIFY(map.value(QStringLiteral("handles")).toInt() >= 1);
        }
    }
    QVERIFY(found);
}

void AigpartArgusTests::readsThemeAccent()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("colors.toml"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("accent = \"#123456\"\nforeground = \"#abcdef\"\n");
    file.close();

    QCOMPARE(Theme::readAccent(path), QStringLiteral("#123456"));
    const QVariantMap palette = Theme::readPalette(path);
    QCOMPARE(palette.value(QStringLiteral("foreground")).toString(), QStringLiteral("#abcdef"));
}

void AigpartArgusTests::loadsLanguageCatalog()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString languageFile = directory.filePath(QStringLiteral("language"));
    QFile language(languageFile);
    QVERIFY(language.open(QIODevice::WriteOnly));
    language.write("zh-CN\n");
    language.close();

    const QString catalogDirectory = directory.filePath(QStringLiteral("i18n"));
    QVERIFY(QDir().mkpath(catalogDirectory));
    QFile catalog(catalogDirectory + QStringLiteral("/zh-CN.json"));
    QVERIFY(catalog.open(QIODevice::WriteOnly));
    catalog.write("{\"Search\":\"搜索\",\"%n items\":{\"other\":\"%n 项\"}}");
    catalog.close();

    Translator translator(languageFile, catalogDirectory);
    QCOMPARE(translator.language(), QStringLiteral("zh-CN"));
    QCOMPARE(translator.translate("", "Search"), QStringLiteral("搜索"));
    QCOMPARE(translator.translate("", "%n items", nullptr, 3), QStringLiteral("%n 项"));
    QCOMPARE(translator.translate("", "Unknown"), QString());
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    AigpartArgusTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "aigpart_argus_tests.moc"
