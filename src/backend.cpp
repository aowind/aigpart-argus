#include "backend.h"

#include "fileusage.h"
#include "portalfilepicker.h"
#include "procparse.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkAddressEntry>
#include <QNetworkInterface>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSysInfo>
#include <QThread>
#include <QTimer>

#include <algorithm>
#include <pwd.h>
#include <signal.h>
#include <sys/resource.h>
#include <unistd.h>

namespace {
constexpr int kSeriesPoints = 90;
constexpr qint64 kHistoryIntervalMs = 5000;

QString userFor(uid_t uid)
{
    if (uid == 0)
        return QStringLiteral("root");
    struct passwd pwd;
    struct passwd *result = nullptr;
    char buffer[4096];
    if (getpwuid_r(uid, &pwd, buffer, sizeof(buffer), &result) == 0 && result)
        return QString::fromLocal8Bit(result->pw_name);
    return QString::number(uid);
}

QString cleanPath(QString path)
{
    if (path.endsWith(QLatin1String(" (deleted)")))
        path.chop(10);
    return path;
}

QString exeBase(const QString &exe)
{
    if (exe.isEmpty())
        return {};
    return QFileInfo(exe).fileName();
}

QString readLinkPath(const QString &path)
{
    return cleanPath(QFile::symLinkTarget(path));
}

void appendPoint(QVector<double> &values, double value)
{
    values.append(value);
    while (values.size() > kSeriesPoints)
        values.removeFirst();
}

QVariantList toVariantList(const QVector<double> &values)
{
    QVariantList list;
    list.reserve(values.size());
    for (double value : values)
        list.append(value);
    return list;
}

double readNumber(const QString &path, double fallback = 0)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fallback;
    bool ok = false;
    const double value = QString::fromUtf8(file.read(64)).trimmed().toDouble(&ok);
    return ok ? value : fallback;
}

QString readLine(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readLine()).trimmed();
}

bool visibleNetwork(const QString &name)
{
    if (name == QLatin1String("lo"))
        return false;
    if (name.startsWith(QLatin1String("veth")) || name.startsWith(QLatin1String("br-"))
        || name.startsWith(QLatin1String("docker")) || name.startsWith(QLatin1String("virbr"))
        || name.startsWith(QLatin1String("vmnet")) || name.startsWith(QLatin1String("lxc"))
        || name.startsWith(QLatin1String("cni")) || name.startsWith(QLatin1String("flannel")))
        return false;
    return true;
}

bool physicalDisk(const QString &name)
{
    static const QRegularExpression pattern(
        QStringLiteral("^(sd[a-z]+|vd[a-z]+|nvme\\d+n\\d+|mmcblk\\d+|dm-\\d+|md\\d+)$"));
    return pattern.match(name).hasMatch();
}

QString gpuVendorName(const QString &vendor)
{
    if (vendor == QLatin1String("0x1002"))
        return QStringLiteral("AMD");
    if (vendor == QLatin1String("0x10de"))
        return QStringLiteral("NVIDIA");
    if (vendor == QLatin1String("0x8086"))
        return QStringLiteral("Intel");
    return {};
}

struct DesktopIndex {
    QHash<QString, QString> byExe;
    QHash<QString, QString> byClass;
};

QString desktopValue(const QString &text, const QString &key)
{
    bool inDesktop = false;
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inDesktop = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!inDesktop)
            continue;
        const int equals = line.indexOf(QLatin1Char('='));
        if (equals <= 0)
            continue;
        if (line.left(equals).trimmed() == key)
            return line.mid(equals + 1).trimmed();
    }
    return {};
}

QString programFromExec(QString exec)
{
    exec = exec.trimmed();
    if (exec.startsWith(QLatin1Char('"'))) {
        const int close = exec.indexOf(QLatin1Char('"'), 1);
        if (close > 0)
            return QFileInfo(exec.mid(1, close - 1)).fileName().toLower();
    }
    const QStringList parts = exec.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    for (QString part : parts) {
        if (part.contains(QLatin1Char('=')) && !part.startsWith(QLatin1Char('/')))
            continue;
        if (part.startsWith(QLatin1Char('-')))
            continue;
        if (part.startsWith(QLatin1Char('%')))
            break;
        return QFileInfo(part).fileName().toLower();
    }
    return {};
}

const DesktopIndex &desktopIndex()
{
    static const DesktopIndex index = [] {
        DesktopIndex result;
        QStringList directories{QStringLiteral("/usr/share/applications"),
                                QStringLiteral("/usr/local/share/applications"),
                                QDir::homePath() + QStringLiteral("/.local/share/applications"),
                                QStringLiteral("/var/lib/flatpak/exports/share/applications"),
                                QDir::homePath() + QStringLiteral("/.local/share/flatpak/exports/share/applications"),
                                QStringLiteral("/var/lib/snapd/desktop/applications")};
        directories.removeDuplicates();
        for (const QString &directory : directories) {
            QDir dir(directory);
            if (!dir.exists())
                continue;
            const QStringList files = dir.entryList({QStringLiteral("*.desktop")}, QDir::Files);
            for (const QString &file : files) {
                QFile entry(dir.filePath(file));
                if (!entry.open(QIODevice::ReadOnly))
                    continue;
                const QString text = QString::fromUtf8(entry.read(256 * 1024));
                if (desktopValue(text, QStringLiteral("NoDisplay")) == QLatin1String("true"))
                    continue;
                const QString name = desktopValue(text, QStringLiteral("Name"));
                if (name.isEmpty())
                    continue;
                const QString program = programFromExec(desktopValue(text, QStringLiteral("Exec")));
                if (!program.isEmpty() && !result.byExe.contains(program))
                    result.byExe.insert(program, name);
                const QString wmClass = desktopValue(text, QStringLiteral("StartupWMClass"));
                if (!wmClass.isEmpty() && !result.byClass.contains(wmClass.toLower()))
                    result.byClass.insert(wmClass.toLower(), name);
                const QString stem = QFileInfo(file).completeBaseName();
                if (!stem.isEmpty() && !result.byExe.contains(stem.toLower()))
                    result.byExe.insert(stem.toLower(), name);
            }
        }
        return result;
    }();
    return index;
}

QString desktopNameFor(const QString &exe, const QString &comm, const QString &windowClass)
{
    const DesktopIndex &index = desktopIndex();
    if (!windowClass.isEmpty()) {
        const QString byClass = index.byClass.value(windowClass.toLower());
        if (!byClass.isEmpty())
            return byClass;
    }
    const QString byExe = index.byExe.value(exeBase(exe).toLower());
    return byExe.isEmpty() ? comm : byExe;
}

QString addressText(const QString &address)
{
    if (address.isEmpty())
        return QStringLiteral("*");
    if (address.contains(QLatin1Char(':')) && !address.startsWith(QLatin1Char('[')))
        return QLatin1Char('[') + address + QLatin1Char(']');
    return address;
}

QString settingsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/aigpart-argus");
}

QString rulesPath()
{
    return settingsPath() + QStringLiteral("/rules.json");
}

bool writeTextAtomic(const QString &path, const QString &text)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    file.write(text.toUtf8());
    return file.commit();
}

QString setDesktopHidden(const QString &text, bool hidden)
{
    QStringList lines = text.split(QLatin1Char('\n'));
    bool inDesktop = false;
    bool wroteHidden = false;
    bool wroteEnabled = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines.at(i).trimmed();
        if (trimmed.startsWith(QLatin1Char('['))) {
            inDesktop = trimmed == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!inDesktop)
            continue;
        if (trimmed.startsWith(QLatin1String("Hidden="))) {
            lines[i] = QStringLiteral("Hidden=%1").arg(hidden ? QStringLiteral("true") : QStringLiteral("false"));
            wroteHidden = true;
        } else if (trimmed.startsWith(QLatin1String("X-GNOME-Autostart-enabled="))) {
            lines[i] = QStringLiteral("X-GNOME-Autostart-enabled=%1")
                           .arg(hidden ? QStringLiteral("false") : QStringLiteral("true"));
            wroteEnabled = true;
        }
    }
    if (!wroteHidden || !wroteEnabled) {
        int insertAt = lines.size();
        for (int i = 0; i < lines.size(); ++i) {
            if (lines.at(i).trimmed() == QLatin1String("[Desktop Entry]")) {
                insertAt = i + 1;
                break;
            }
        }
        if (!wroteHidden)
            lines.insert(insertAt, QStringLiteral("Hidden=%1").arg(hidden ? QStringLiteral("true") : QStringLiteral("false")));
        if (!wroteEnabled)
            lines.insert(insertAt, QStringLiteral("X-GNOME-Autostart-enabled=%1")
                                       .arg(hidden ? QStringLiteral("false") : QStringLiteral("true")));
    }
    return lines.join(QLatin1Char('\n'));
}

QString defaultAutostartEntry()
{
    return QStringLiteral("[Desktop Entry]\n"
                          "Type=Application\n"
                          "Name=Aigpart Argus\n"
                          "Comment=Task manager\n"
                          "Exec=aigpart-argus\n"
                          "Icon=aigpart-argus\n"
                          "Terminal=false\n"
                          "Categories=System;Monitor;\n"
                          "X-GNOME-Autostart-enabled=true\n");
}
}

Backend::Backend(QObject *parent)
    : QObject(parent),
      m_history(HistoryStore::defaultDirectory())
{
    qRegisterMetaType<ProcessModel *>();
    loadSettings();
    loadRules();
    buildHardware();
    refreshWindowList();

    m_picker = new PortalFilePicker(this);
    connect(m_picker, &PortalFilePicker::picked, this, &Backend::findFileUsers);
    connect(m_picker, &PortalFilePicker::failed, this, [this](const QString &message) {
        m_fileUsageStatus = message;
        emit fileUsersChanged();
        notify(message, true);
    });

    m_history.open();
    m_historyBytes = m_history.bytes();

    m_clock.start();
    m_timer.setInterval(m_refreshMs);
    connect(&m_timer, &QTimer::timeout, this, &Backend::sample);

    sample();
    m_timer.start();
    QTimer::singleShot(350, this, &Backend::sample);
}

Backend::~Backend() = default;

void Backend::loadSettings()
{
    QSettings settings;
    m_refreshMs = qBound(250, settings.value(QStringLiteral("refreshMs"), 1000).toInt(), 10000);
    m_recording = settings.value(QStringLiteral("recordHistory"), true).toBool();
    m_overviewMode = settings.value(QStringLiteral("overviewMode"), QStringLiteral("auto")).toString();
    m_viewMode = settings.value(QStringLiteral("viewMode"), QStringLiteral("applications")).toString();
    if (m_viewMode != QLatin1String("applications") && m_viewMode != QLatin1String("tree")
        && m_viewMode != QLatin1String("list"))
        m_viewMode = QStringLiteral("applications");
    m_confirmKill = settings.value(QStringLiteral("confirmKill"), true).toBool();
    m_networkBits = settings.value(QStringLiteral("networkBits"), false).toBool();
    m_hideSystem = settings.value(QStringLiteral("hideSystem"), false).toBool();
    m_hideSystemConnections = settings.value(QStringLiteral("hideSystemConnections"), false).toBool();
    m_detailMode = qBound(0, settings.value(QStringLiteral("detailMode"), 0).toInt(), 2);
    m_sortColumn = settings.value(QStringLiteral("sortColumn"), QStringLiteral("name")).toString();
    m_sortDescending = settings.value(QStringLiteral("sortDescending"), false).toBool();
    m_performanceDevice = settings.value(QStringLiteral("performanceDevice"), QStringLiteral("cpu")).toString();
    m_historyRange = settings.value(QStringLiteral("historyRange"), QStringLiteral("1h")).toString();
    const QStringList collapsed = settings.value(QStringLiteral("collapsedCategories")).toStringList();
    for (const QString &item : collapsed) {
        bool ok = false;
        const int category = item.toInt(&ok);
        if (ok)
            m_collapsedCategories.insert(category);
    }
    m_startAtLogin = QFileInfo(QDir::homePath() + QStringLiteral("/.config/autostart/aigpart-argus.desktop")).exists();
}

QVariantMap Backend::settings() const
{
    return {{QStringLiteral("refreshMs"), m_refreshMs},
            {QStringLiteral("recordHistory"), m_recording},
            {QStringLiteral("overviewMode"), m_overviewMode},
            {QStringLiteral("defaultView"), m_viewMode},
            {QStringLiteral("confirmKill"), m_confirmKill},
            {QStringLiteral("networkBits"), m_networkBits},
            {QStringLiteral("hideSystem"), m_hideSystem},
            {QStringLiteral("hideSystemConnections"), m_hideSystemConnections},
            {QStringLiteral("detailMode"), m_detailMode},
            {QStringLiteral("sortColumn"), m_sortColumn},
            {QStringLiteral("sortDescending"), m_sortDescending},
            {QStringLiteral("startAtLogin"), m_startAtLogin},
            {QStringLiteral("historyRange"), m_historyRange},
            {QStringLiteral("performanceDevice"), m_performanceDevice},
            {QStringLiteral("historyBytes"), m_historyBytes}};
}

void Backend::setPage(int page)
{
    page = qBound(0, page, 7);
    if (page == m_page)
        return;
    m_page = page;
    emit pageChanged();
    if (page == 0) {
        rebuildRows(true);
        rebuildDetails();
    } else if (page == 2)
        refreshServices();
    else if (page == 3)
        refreshStartup();
    else if (page == 4)
        refreshConnections();
    else if (page == 5)
        loadHistoryFromStore(m_historyRange);
}

void Backend::setSearch(const QString &search)
{
    if (search == m_search)
        return;
    m_search = search;
    emit searchChanged();
    rebuildRows(true);
}

void Backend::setViewMode(const QString &mode)
{
    if (mode == m_viewMode)
        return;
    if (mode != QLatin1String("applications") && mode != QLatin1String("tree") && mode != QLatin1String("list"))
        return;
    m_viewMode = mode;
    QSettings().setValue(QStringLiteral("viewMode"), mode);
    emit viewModeChanged();
    emit settingsChanged();
    rebuildRows(true);
}

void Backend::setSortPaused(bool paused)
{
    if (paused == m_sortPaused)
        return;
    m_sortPaused = paused;
    emit sortPausedChanged();
    if (!paused)
        rebuildRows(true);
}

void Backend::setHideSystemProcesses(bool hide)
{
    if (hide == m_hideSystem)
        return;
    m_hideSystem = hide;
    QSettings().setValue(QStringLiteral("hideSystem"), hide);
    emit settingsChanged();
    rebuildRows(true);
}

void Backend::setHideSystemConnections(bool hide)
{
    if (hide == m_hideSystemConnections)
        return;
    m_hideSystemConnections = hide;
    QSettings().setValue(QStringLiteral("hideSystemConnections"), hide);
    emit settingsChanged();
}

void Backend::setDetailMode(int mode)
{
    mode = qBound(0, mode, 2);
    if (mode == m_detailMode)
        return;
    m_detailMode = mode;
    QSettings().setValue(QStringLiteral("detailMode"), mode);
    emit detailModeChanged();
    emit settingsChanged();
}

void Backend::setPerformanceDevice(const QString &device)
{
    if (device == m_performanceDevice)
        return;
    m_performanceDevice = device;
    QSettings().setValue(QStringLiteral("performanceDevice"), device);
    emit performanceDeviceChanged();
    emit settingsChanged();
}

void Backend::setPaused(bool paused)
{
    if (paused == m_paused)
        return;
    m_paused = paused;
    if (paused) {
        m_timer.stop();
    } else {
        m_timer.start();
        sample();
    }
    emit pausedChanged();
}

void Backend::selectKey(const QString &key)
{
    if (key == m_selectedKey)
        return;
    m_selectedKey = key;
    if (m_detailMode == 1 && key.isEmpty())
        m_detailMode = 0;
    emit selectionChanged();
    rebuildDetails();
}

void Backend::clearSelection()
{
    selectKey(QString());
}

void Backend::activateKey(const QString &key)
{
    toggleRow(key);
}

void Backend::toggleRow(const QString &key)
{
    if (key.startsWith(QLatin1String("cat:"))) {
        const int category = key.mid(4).toInt();
        if (m_collapsedCategories.contains(category))
            m_collapsedCategories.remove(category);
        else
            m_collapsedCategories.insert(category);
        QStringList collapsed;
        for (int value : m_collapsedCategories)
            collapsed.append(QString::number(value));
        QSettings().setValue(QStringLiteral("collapsedCategories"), collapsed);
        rebuildRows(true);
        return;
    }
    if (key.startsWith(QLatin1String("app:"))) {
        if (m_expandedApps.contains(key))
            m_expandedApps.remove(key);
        else
            m_expandedApps.insert(key);
        rebuildRows(true);
        return;
    }
    if (key.startsWith(QLatin1String("proc:"))) {
        bool ok = false;
        const int pid = key.mid(5).toInt(&ok);
        if (!ok)
            return;
        if (m_expandedPids.contains(pid))
            m_expandedPids.remove(pid);
        else
            m_expandedPids.insert(pid);
        rebuildRows(true);
    }
}

void Backend::sortBy(const QString &column)
{
    static const QStringList allowed{QStringLiteral("name"), QStringLiteral("cpu"), QStringLiteral("memory"),
                                     QStringLiteral("disk"), QStringLiteral("user"), QStringLiteral("pid")};
    if (!allowed.contains(column))
        return;
    if (column == m_sortColumn) {
        m_sortDescending = !m_sortDescending;
    } else {
        m_sortColumn = column;
        m_sortDescending = column != QLatin1String("name");
    }
    QSettings settings;
    settings.setValue(QStringLiteral("sortColumn"), m_sortColumn);
    settings.setValue(QStringLiteral("sortDescending"), m_sortDescending);
    emit sortChanged();
    emit settingsChanged();
    rebuildRows(true);
}

QString Backend::version() const
{
    return QCoreApplication::applicationVersion();
}

bool Backend::isRoot() const
{
    return geteuid() == 0;
}

QString Backend::permissionLabel() const
{
    return isRoot() ? tr("Administrator") : tr("Standard permissions");
}

QString Backend::hostname() const
{
    return QSysInfo::machineHostName();
}

void Backend::refreshWindowList()
{
    m_windowPids.clear();
    m_windowClasses.clear();
    if (qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE"))
        return;
    QProcess process;
    process.start(QStringLiteral("hyprctl"), {QStringLiteral("clients"), QStringLiteral("-j")});
    if (!process.waitForFinished(450)) {
        process.kill();
        return;
    }
    const QJsonArray clients = QJsonDocument::fromJson(process.readAllStandardOutput()).array();
    for (const QJsonValue &value : clients) {
        const QJsonObject client = value.toObject();
        const int pid = client.value(QStringLiteral("pid")).toInt();
        if (pid <= 0)
            continue;
        m_windowPids.insert(pid);
        const QString windowClass = client.value(QStringLiteral("class")).toString();
        if (!windowClass.isEmpty())
            m_windowClasses.insert(pid, windowClass);
    }
}

void Backend::loadMeta(int pid, ProcessEntry &entry)
{
    Meta meta;
    meta.starttime = entry.starttime;
    meta.uid = QFileInfo(QStringLiteral("/proc/%1").arg(pid)).ownerId();
    meta.user = userFor(meta.uid);
    meta.exe = readLinkPath(QStringLiteral("/proc/%1/exe").arg(pid));
    QFile commandLine(QStringLiteral("/proc/%1/cmdline").arg(pid));
    if (commandLine.open(QIODevice::ReadOnly))
        meta.cmdline = parseCmdline(commandLine.read(64 * 1024)).join(QLatin1Char(' '));
    meta.desktopName = desktopNameFor(meta.exe, entry.comm, m_windowClasses.value(pid));

    entry.exe = meta.exe;
    entry.cmdline = meta.cmdline;
    entry.user = meta.user;
    entry.uid = meta.uid;
    entry.desktopName = meta.desktopName;
    m_meta.insert(pid, meta);

    if (pid != getpid())
        applyRule(entry);
}

void Backend::classify(ProcessEntry &entry, const QHash<int, ProcessEntry> &all)
{
    const QString comm = entry.comm;
    if (entry.uid == 0 || entry.pid == 2 || comm.startsWith(QLatin1String("kworker"))
        || comm.startsWith(QLatin1String("ksoftirqd")) || comm.startsWith(QLatin1String("migration"))
        || comm.startsWith(QLatin1String("rcu")) || comm.startsWith(QLatin1String("watchdog"))) {
        entry.category = 2;
        return;
    }

    bool windowed = false;
    int parent = entry.pid;
    int windowPid = 0;
    for (int guard = 0; guard < 32 && parent > 0; ++guard) {
        if (m_windowPids.contains(parent)) {
            windowPid = parent;
            break;
        }
        const auto found = all.constFind(parent);
        if (found == all.constEnd())
            break;
        parent = found->ppid;
    }
    if (windowPid > 0) {
        // A terminal hosts whatever runs inside it. Only the window owner and
        // helpers built from the same executable join the application group;
        // shell commands stay background processes, as in Windows.
        windowed = entry.pid == windowPid || entry.exe == all.value(windowPid).exe;
    }
    if (!windowed && m_windowPids.isEmpty() && !entry.exe.isEmpty()) {
        const QString base = exeBase(entry.exe).toLower();
        windowed = !base.isEmpty() && desktopIndex().byExe.contains(base);
    }
    entry.category = windowed ? 0 : 1;
}

QString Backend::processName(const ProcessEntry &entry) const
{
    if (entry.category == 0 && !entry.desktopName.isEmpty())
        return entry.desktopName;
    const QString base = exeBase(entry.exe);
    return base.isEmpty() ? entry.comm : base;
}

QString Backend::appName(const ProcessEntry &entry) const
{
    return processName(entry);
}

QString Backend::appKey(const ProcessEntry &entry) const
{
    const QString identity = entry.exe.isEmpty() ? QStringLiteral("comm:") + entry.comm
                                                 : QStringLiteral("exe:") + entry.exe;
    return QStringLiteral("app:") + identity + QLatin1Char('|') + QString::number(entry.category);
}

QStringList Backend::matchingPidsForApp(const QString &key) const
{
    QStringList list;
    for (auto it = m_processes.constBegin(); it != m_processes.constEnd(); ++it) {
        if (appKey(*it) == key)
            list.append(QString::number(it.key()));
    }
    return list;
}

QVector<int> Backend::pidsForKey(const QString &key) const
{
    QVector<int> pids;
    if (key.startsWith(QLatin1String("proc:"))) {
        bool ok = false;
        const int pid = key.mid(5).toInt(&ok);
        if (ok && m_processes.contains(pid))
            pids.append(pid);
        return pids;
    }
    if (key.startsWith(QLatin1String("app:"))) {
        for (auto it = m_processes.constBegin(); it != m_processes.constEnd(); ++it)
            if (appKey(*it) == key)
                pids.append(it.key());
    }
    return pids;
}

QVariantMap Backend::rowForProcess(const ProcessEntry &entry, int depth, int kind) const
{
    const QString name = processName(entry);
    const QString base = exeBase(entry.exe);
    const QString subtitle = base == name ? QString() : base;
    QVariantMap row;
    row.insert(QStringLiteral("kind"), kind);
    row.insert(QStringLiteral("key"), QStringLiteral("proc:") + QString::number(entry.pid));
    row.insert(QStringLiteral("pid"), entry.pid);
    row.insert(QStringLiteral("ppid"), entry.ppid);
    row.insert(QStringLiteral("name"), name);
    row.insert(QStringLiteral("sub"), subtitle);
    row.insert(QStringLiteral("cpu"), entry.cpu);
    row.insert(QStringLiteral("memory"), entry.rssBytes);
    row.insert(QStringLiteral("disk"), entry.diskRead + entry.diskWrite);
    row.insert(QStringLiteral("gpu"), 0.0);
    row.insert(QStringLiteral("status"), QString(QChar(entry.state)));
    row.insert(QStringLiteral("user"), entry.user);
    row.insert(QStringLiteral("category"), entry.category);
    row.insert(QStringLiteral("count"), 1);
    row.insert(QStringLiteral("depth"), depth);
    row.insert(QStringLiteral("hasChildren"), false);
    row.insert(QStringLiteral("expanded"), false);
    row.insert(QStringLiteral("exe"), entry.exe);
    row.insert(QStringLiteral("cmdline"), entry.cmdline);
    row.insert(QStringLiteral("nice"), entry.nice);
    row.insert(QStringLiteral("threads"), entry.threads);
    row.insert(QStringLiteral("startTime"),
               (m_bootSeconds + entry.starttime / qMax(1, int(sysconf(_SC_CLK_TCK)))) * 1000);
    row.insert(QStringLiteral("efficiency"), entry.efficiency);
    row.insert(QStringLiteral("suspended"), entry.suspended);
    return row;
}

QVariantMap Backend::categoryRow(int category, const QVector<const ProcessEntry *> &entries,
                                int countOverride) const
{
    double cpu = 0, disk = 0;
    qint64 memory = 0;
    for (const ProcessEntry *entry : entries) {
        cpu += entry->cpu;
        memory += entry->rssBytes;
        disk += entry->diskRead + entry->diskWrite;
    }
    QString name;
    if (category == 0)
        name = tr("Applications");
    else if (category == 1)
        name = tr("Background processes");
    else
        name = tr("System processes");
    return {{QStringLiteral("kind"), ProcessModel::CategoryRow},
            {QStringLiteral("key"), QStringLiteral("cat:") + QString::number(category)},
            {QStringLiteral("pid"), -1},
            {QStringLiteral("ppid"), 0},
            {QStringLiteral("name"), name},
            {QStringLiteral("sub"), QString()},
            {QStringLiteral("cpu"), cpu},
            {QStringLiteral("memory"), memory},
            {QStringLiteral("disk"), disk},
            {QStringLiteral("gpu"), 0.0},
            {QStringLiteral("status"), QString()},
            {QStringLiteral("user"), QString()},
            {QStringLiteral("category"), category},
            {QStringLiteral("count"), countOverride >= 0 ? countOverride : entries.size()},
            {QStringLiteral("depth"), 0},
            {QStringLiteral("hasChildren"), true},
            {QStringLiteral("expanded"), !m_collapsedCategories.contains(category) || !m_search.isEmpty()},
            {QStringLiteral("exe"), QString()},
            {QStringLiteral("cmdline"), QString()},
            {QStringLiteral("nice"), 0},
            {QStringLiteral("threads"), 0},
            {QStringLiteral("startTime"), 0LL},
            {QStringLiteral("efficiency"), false},
            {QStringLiteral("suspended"), false}};
}

QVariantMap Backend::makeAppRow(const QString &key, const QVector<const ProcessEntry *> &members) const
{
    if (members.isEmpty())
        return {};
    const ProcessEntry *representative = members.first();
    double cpu = 0, disk = 0;
    qint64 memory = 0;
    qint64 start = std::numeric_limits<qint64>::max();
    int threads = 0;
    bool efficiency = true;
    bool suspended = true;
    QString user;
    bool sameUser = true;
    for (const ProcessEntry *entry : members) {
        if (entry->cpu > representative->cpu)
            representative = entry;
        cpu += entry->cpu;
        memory += entry->rssBytes;
        disk += entry->diskRead + entry->diskWrite;
        start = qMin(start, entry->starttime);
        threads += entry->threads;
        efficiency = efficiency && entry->efficiency;
        suspended = suspended && entry->suspended;
        if (user.isEmpty())
            user = entry->user;
        else if (user != entry->user)
            sameUser = false;
    }
    if (start == std::numeric_limits<qint64>::max())
        start = 0;
    return {{QStringLiteral("kind"), ProcessModel::AppRow},
            {QStringLiteral("key"), key},
            {QStringLiteral("pid"), -1},
            {QStringLiteral("ppid"), 0},
            {QStringLiteral("name"), appName(*representative)},
            {QStringLiteral("sub"), exeBase(representative->exe) == appName(*representative)
                                      ? QString() : exeBase(representative->exe)},
            {QStringLiteral("cpu"), cpu},
            {QStringLiteral("memory"), memory},
            {QStringLiteral("disk"), disk},
            {QStringLiteral("gpu"), 0.0},
            {QStringLiteral("status"), QString()},
            {QStringLiteral("user"), sameUser ? user : tr("Multiple users")},
            {QStringLiteral("category"), representative->category},
            {QStringLiteral("count"), members.size()},
            {QStringLiteral("depth"), 0},
            {QStringLiteral("hasChildren"), members.size() > 1},
            {QStringLiteral("expanded"), m_expandedApps.contains(key)},
            {QStringLiteral("exe"), representative->exe},
            {QStringLiteral("cmdline"), representative->cmdline},
            {QStringLiteral("nice"), representative->nice},
            {QStringLiteral("threads"), threads},
            {QStringLiteral("startTime"), (m_bootSeconds + start / qMax(1, int(sysconf(_SC_CLK_TCK)))) * 1000},
            {QStringLiteral("efficiency"), efficiency},
            {QStringLiteral("suspended"), suspended}};
}

bool Backend::rowLess(const QVariantMap &a, const QVariantMap &b) const
{
    int primary = 0;
    if (m_sortColumn == QLatin1String("cpu")) {
        primary = a.value(QStringLiteral("cpu")).toDouble() < b.value(QStringLiteral("cpu")).toDouble() ? -1
                : a.value(QStringLiteral("cpu")).toDouble() > b.value(QStringLiteral("cpu")).toDouble() ? 1 : 0;
    } else if (m_sortColumn == QLatin1String("memory")) {
        primary = a.value(QStringLiteral("memory")).toLongLong() < b.value(QStringLiteral("memory")).toLongLong() ? -1
                : a.value(QStringLiteral("memory")).toLongLong() > b.value(QStringLiteral("memory")).toLongLong() ? 1 : 0;
    } else if (m_sortColumn == QLatin1String("disk")) {
        primary = a.value(QStringLiteral("disk")).toDouble() < b.value(QStringLiteral("disk")).toDouble() ? -1
                : a.value(QStringLiteral("disk")).toDouble() > b.value(QStringLiteral("disk")).toDouble() ? 1 : 0;
    } else if (m_sortColumn == QLatin1String("user")) {
        primary = QString::localeAwareCompare(a.value(QStringLiteral("user")).toString().toLower(),
                                              b.value(QStringLiteral("user")).toString().toLower());
    } else if (m_sortColumn == QLatin1String("pid")) {
        primary = a.value(QStringLiteral("pid")).toInt() - b.value(QStringLiteral("pid")).toInt();
    } else {
        primary = QString::localeAwareCompare(a.value(QStringLiteral("name")).toString().toLower(),
                                              b.value(QStringLiteral("name")).toString().toLower());
    }
    if (primary == 0)
        return QString::localeAwareCompare(a.value(QStringLiteral("name")).toString().toLower(),
                                           b.value(QStringLiteral("name")).toString().toLower()) < 0;
    return m_sortDescending ? primary > 0 : primary < 0;
}

bool Backend::entryLess(const ProcessEntry &a, const ProcessEntry &b) const
{
    int primary = 0;
    if (m_sortColumn == QLatin1String("cpu"))
        primary = a.cpu < b.cpu ? -1 : a.cpu > b.cpu ? 1 : 0;
    else if (m_sortColumn == QLatin1String("memory"))
        primary = a.rssBytes < b.rssBytes ? -1 : a.rssBytes > b.rssBytes ? 1 : 0;
    else if (m_sortColumn == QLatin1String("disk")) {
        const double left = a.diskRead + a.diskWrite, right = b.diskRead + b.diskWrite;
        primary = left < right ? -1 : left > right ? 1 : 0;
    } else if (m_sortColumn == QLatin1String("user"))
        primary = QString::localeAwareCompare(a.user.toLower(), b.user.toLower());
    else if (m_sortColumn == QLatin1String("pid"))
        primary = a.pid - b.pid;
    else
        primary = QString::localeAwareCompare(processName(a).toLower(), processName(b).toLower());
    if (primary == 0)
        return QString::localeAwareCompare(processName(a).toLower(), processName(b).toLower()) < 0;
    return m_sortDescending ? primary > 0 : primary < 0;
}

QVector<QVariantMap> Backend::buildApplicationRows(const QVector<const ProcessEntry *> &entries,
                                                   bool groupByCategory)
{
    QHash<QString, QVector<const ProcessEntry *>> groups;
    for (const ProcessEntry *entry : entries)
        groups[appKey(*entry)].append(entry);

    auto appRows = [&](int category) {
        QVector<QVariantMap> rows;
        for (auto it = groups.constBegin(); it != groups.constEnd(); ++it) {
            if (it.value().isEmpty() || it.value().first()->category != category)
                continue;
            if (!m_search.isEmpty()) {
                bool matches = false;
                for (const ProcessEntry *member : it.value()) {
                    if (processName(*member).contains(m_search, Qt::CaseInsensitive)
                        || member->comm.contains(m_search, Qt::CaseInsensitive)
                        || member->exe.contains(m_search, Qt::CaseInsensitive)
                        || member->cmdline.contains(m_search, Qt::CaseInsensitive)
                        || member->user.contains(m_search, Qt::CaseInsensitive)
                        || QString::number(member->pid).contains(m_search)) {
                        matches = true;
                        break;
                    }
                }
                if (!matches)
                    continue;
            }
            rows.append(makeAppRow(it.key(), it.value()));
        }
        std::sort(rows.begin(), rows.end(), [this](const QVariantMap &a, const QVariantMap &b) {
            return rowLess(a, b);
        });
        return rows;
    };

    auto appendWithMembers = [&](QVector<QVariantMap> &rows, const QVariantMap &appRow) {
        rows.append(appRow);
        if (!appRow.value(QStringLiteral("expanded")).toBool())
            return;
        const QString key = appRow.value(QStringLiteral("key")).toString();
        QVector<const ProcessEntry *> members = groups.value(key);
        QVector<QVariantMap> children;
        for (const ProcessEntry *member : members)
            children.append(rowForProcess(*member, 1, ProcessModel::ProcessRow));
        std::sort(children.begin(), children.end(), [this](const QVariantMap &a, const QVariantMap &b) {
            return rowLess(a, b);
        });
        for (const QVariantMap &child : children)
            rows.append(child);
    };

    QVector<QVariantMap> result;
    if (groupByCategory) {
        for (int category = 0; category <= 2; ++category) {
            QVector<const ProcessEntry *> groupEntries;
            for (const ProcessEntry *entry : entries)
                if (entry->category == category)
                    groupEntries.append(entry);
            QVector<QVariantMap> rows = appRows(category);
            if (rows.isEmpty())
                continue;
            result.append(categoryRow(category, groupEntries, rows.size()));
            if (m_collapsedCategories.contains(category) && m_search.isEmpty())
                continue;
            for (const QVariantMap &row : rows)
                appendWithMembers(result, row);
        }
        return result;
    }

    QVector<QVariantMap> rows = appRows(-1);
    if (rows.isEmpty()) {
        for (int category = 0; category <= 2; ++category)
            rows += appRows(category);
        std::sort(rows.begin(), rows.end(), [this](const QVariantMap &a, const QVariantMap &b) {
            return rowLess(a, b);
        });
    }
    for (const QVariantMap &row : rows)
        appendWithMembers(result, row);
    return result;
}

QVector<QVariantMap> Backend::buildListRows(const QVector<const ProcessEntry *> &entries, bool groupByCategory)
{
    auto sorted = [this](QVector<const ProcessEntry *> list) {
        std::sort(list.begin(), list.end(), [this](const ProcessEntry *a, const ProcessEntry *b) {
            return entryLess(*a, *b);
        });
        return list;
    };

    QVector<QVariantMap> rows;
    if (groupByCategory) {
        for (int category = 0; category <= 2; ++category) {
            QVector<const ProcessEntry *> group;
            for (const ProcessEntry *entry : entries)
                if (entry->category == category)
                    group.append(entry);
            if (group.isEmpty())
                continue;
            rows.append(categoryRow(category, group));
            if (m_collapsedCategories.contains(category) && m_search.isEmpty())
                continue;
            for (const ProcessEntry *entry : sorted(group))
                rows.append(rowForProcess(*entry));
        }
        return rows;
    }
    for (const ProcessEntry *entry : sorted(entries))
        rows.append(rowForProcess(*entry));
    return rows;
}

QVector<QVariantMap> Backend::buildTreeRows(const QVector<const ProcessEntry *> &entries)
{
    QSet<int> visible;
    for (const ProcessEntry *entry : entries)
        visible.insert(entry->pid);

    if (!m_search.isEmpty()) {
        QSet<int> matched;
        for (const ProcessEntry *entry : entries) {
            if (processName(*entry).contains(m_search, Qt::CaseInsensitive)
                || entry->comm.contains(m_search, Qt::CaseInsensitive)
                || entry->exe.contains(m_search, Qt::CaseInsensitive)
                || entry->cmdline.contains(m_search, Qt::CaseInsensitive)
                || entry->user.contains(m_search, Qt::CaseInsensitive)
                || QString::number(entry->pid).contains(m_search))
                matched.insert(entry->pid);
        }
        for (int pid : matched) {
            int current = pid;
            for (int guard = 0; guard < 64 && current > 0; ++guard) {
                if (!m_hideSystem || (m_processes.contains(current) && m_processes[current].category != 2))
                    visible.insert(current);
                const auto found = m_processes.constFind(current);
                if (found == m_processes.constEnd())
                    break;
                current = found->ppid;
            }
        }
    }

    QHash<int, int> parentOf;
    for (int pid : visible) {
        int parent = m_processes.value(pid).ppid;
        QSet<int> guard;
        while (parent > 0 && !visible.contains(parent) && m_processes.contains(parent) && !guard.contains(parent)) {
            guard.insert(parent);
            parent = m_processes.value(parent).ppid;
        }
        parentOf.insert(pid, visible.contains(parent) && parent != pid ? parent : 0);
    }

    QHash<int, QVector<int>> children;
    QVector<int> roots;
    for (int pid : visible) {
        const int parent = parentOf.value(pid);
        if (parent > 0 && visible.contains(parent))
            children[parent].append(pid);
        else
            roots.append(pid);
    }

    auto comparePid = [this](int a, int b) {
        return entryLess(m_processes.value(a), m_processes.value(b));
    };
    std::sort(roots.begin(), roots.end(), comparePid);
    for (auto it = children.begin(); it != children.end(); ++it)
        std::sort(it.value().begin(), it.value().end(), comparePid);

    QVector<QVariantMap> rows;
    std::function<void(int, int, QSet<int> &)> append = [&](int pid, int depth, QSet<int> &path) {
        if (path.contains(pid))
            return;
        if (!m_processes.contains(pid))
            return;
        path.insert(pid);
        QVariantMap row = rowForProcess(m_processes.value(pid), depth);
        const bool hasChildren = !children.value(pid).isEmpty();
        const bool expanded = hasChildren && (!m_search.isEmpty() || m_expandedPids.contains(pid));
        row.insert(QStringLiteral("hasChildren"), hasChildren);
        row.insert(QStringLiteral("expanded"), expanded);
        rows.append(row);
        if (expanded) {
            for (int child : children.value(pid))
                append(child, depth + 1, path);
        }
        path.remove(pid);
    };
    QSet<int> path;
    for (int root : roots)
        append(root, 0, path);
    return rows;
}

void Backend::rebuildRows(bool reorder)
{
    m_processTotal = m_processes.size();
    m_processHidden = 0;
    for (const ProcessEntry &entry : m_processes)
        if (entry.category == 2)
            ++m_processHidden;

    QVector<const ProcessEntry *> entries;
    entries.reserve(m_processes.size());
    for (auto it = m_processes.constBegin(); it != m_processes.constEnd(); ++it) {
        const ProcessEntry &entry = *it;
        if (m_hideSystem && entry.category == 2)
            continue;
        entries.append(&entry);
    }

    QVector<QVariantMap> rows;
    if (m_viewMode == QLatin1String("applications")) {
        rows = buildApplicationRows(entries, m_sortColumn == QLatin1String("name"));
    } else if (m_viewMode == QLatin1String("tree")) {
        QVector<const ProcessEntry *> searched;
        for (const ProcessEntry *entry : entries) {
            if (m_search.isEmpty()
                || processName(*entry).contains(m_search, Qt::CaseInsensitive)
                || entry->comm.contains(m_search, Qt::CaseInsensitive)
                || entry->exe.contains(m_search, Qt::CaseInsensitive)
                || entry->cmdline.contains(m_search, Qt::CaseInsensitive)
                || entry->user.contains(m_search, Qt::CaseInsensitive)
                || QString::number(entry->pid).contains(m_search)) {
                searched.append(entry);
            }
        }
        rows = buildTreeRows(searched);
    } else {
        QVector<const ProcessEntry *> filtered;
        for (const ProcessEntry *entry : entries) {
            if (m_search.isEmpty()
                || processName(*entry).contains(m_search, Qt::CaseInsensitive)
                || entry->comm.contains(m_search, Qt::CaseInsensitive)
                || entry->exe.contains(m_search, Qt::CaseInsensitive)
                || entry->cmdline.contains(m_search, Qt::CaseInsensitive)
                || entry->user.contains(m_search, Qt::CaseInsensitive)
                || QString::number(entry->pid).contains(m_search)) {
                filtered.append(entry);
            }
        }
        rows = buildListRows(filtered, m_sortColumn == QLatin1String("name"));
    }
    m_model.setRows(rows, reorder);
}

void Backend::rebuildDetails()
{
    if (m_selectedKey.isEmpty()) {
        m_details = {{QStringLiteral("kind"), QStringLiteral("none")}};
        emit detailsChanged();
        return;
    }

    if (m_selectedKey.startsWith(QLatin1String("app:"))) {
        QVector<const ProcessEntry *> members;
        for (auto it = m_processes.constBegin(); it != m_processes.constEnd(); ++it)
            if (appKey(*it) == m_selectedKey)
                members.append(&*it);
        if (members.isEmpty()) {
            m_selectedKey.clear();
            emit selectionChanged();
            m_details = {{QStringLiteral("kind"), QStringLiteral("none")}};
            emit detailsChanged();
            return;
        }
        QVariantMap map = makeAppRow(m_selectedKey, members);
        QVariantList memberList;
        QVector<const ProcessEntry *> sorted = members;
        std::sort(sorted.begin(), sorted.end(), [](const ProcessEntry *a, const ProcessEntry *b) {
            return a->cpu > b->cpu;
        });
        for (const ProcessEntry *member : sorted) {
            memberList.append(QVariantMap{{QStringLiteral("pid"), member->pid},
                                          {QStringLiteral("name"), processName(*member)},
                                          {QStringLiteral("exe"), member->exe},
                                          {QStringLiteral("cpu"), member->cpu},
                                          {QStringLiteral("memory"), member->rssBytes},
                                          {QStringLiteral("threads"), member->threads},
                                          {QStringLiteral("state"), QString(QChar(member->state))},
                                          {QStringLiteral("startTime"),
                                           (m_bootSeconds + member->starttime
                                            / qMax(1, int(sysconf(_SC_CLK_TCK)))) * 1000}});
        }
        map.insert(QStringLiteral("members"), memberList);
        map.insert(QStringLiteral("cpuSeries"), toVariantList(m_appCpuSeries.value(m_selectedKey)));
        map.insert(QStringLiteral("memSeries"), toVariantList(m_appMemSeries.value(m_selectedKey)));
        map.insert(QStringLiteral("kindName"), QStringLiteral("app"));
        m_details = map;
        emit detailsChanged();
        return;
    }

    if (m_selectedKey.startsWith(QLatin1String("proc:"))) {
        bool ok = false;
        const int pid = m_selectedKey.mid(5).toInt(&ok);
        if (!ok || !m_processes.contains(pid)) {
            m_selectedKey.clear();
            emit selectionChanged();
            m_details = {{QStringLiteral("kind"), QStringLiteral("none")}};
            emit detailsChanged();
            return;
        }
        const ProcessEntry &entry = m_processes[pid];
        QVariantMap map = rowForProcess(entry);
        map.insert(QStringLiteral("kindName"), QStringLiteral("process"));
        map.insert(QStringLiteral("ppidName"),
                   m_processes.contains(entry.ppid) ? processName(m_processes.value(entry.ppid)) : QString());
        map.insert(QStringLiteral("cpuSeries"), toVariantList(m_processCpuSeries.value(pid)));
        map.insert(QStringLiteral("memSeries"), toVariantList(m_processMemSeries.value(pid)));
        m_details = map;
        emit detailsChanged();
        return;
    }

    m_details = {{QStringLiteral("kind"), QStringLiteral("none")}};
    emit detailsChanged();
}

void Backend::appendSeries()
{
    appendPoint(m_cpuSeries, m_cpuUsage);
    for (int core = 0; core < m_coreUsage.size(); ++core) {
        if (m_perCoreSeries.size() <= core)
            m_perCoreSeries.resize(core + 1);
        appendPoint(m_perCoreSeries[core], m_coreUsage.at(core));
    }
    const QVariantMap memory = m_metrics.value(QStringLiteral("memory")).toMap();
    appendPoint(m_memSeries, memory.value(QStringLiteral("used")).toDouble());
    appendPoint(m_diskReadSeries, m_metrics.value(QStringLiteral("diskRead")).toDouble());
    appendPoint(m_diskWriteSeries, m_metrics.value(QStringLiteral("diskWrite")).toDouble());
    const QVariantMap network = m_metrics.value(QStringLiteral("network")).toMap();
    appendPoint(m_netRxSeries, network.value(QStringLiteral("rx")).toDouble());
    appendPoint(m_netTxSeries, network.value(QStringLiteral("tx")).toDouble());
    appendPoint(m_gpuSeries, m_metrics.value(QStringLiteral("gpu")).toMap().value(QStringLiteral("usage")).toDouble());

    QHash<QString, QPair<double, qint64>> apps;
    for (auto it = m_processes.constBegin(); it != m_processes.constEnd(); ++it) {
        const ProcessEntry &entry = *it;
        appendPoint(m_processCpuSeries[entry.pid], entry.cpu);
        appendPoint(m_processMemSeries[entry.pid], entry.rssBytes);
        auto &aggregate = apps[appKey(entry)];
        aggregate.first += entry.cpu;
        aggregate.second += entry.rssBytes;
    }
    for (auto it = apps.constBegin(); it != apps.constEnd(); ++it) {
        appendPoint(m_appCpuSeries[it.key()], it->first);
        appendPoint(m_appMemSeries[it.key()], it->second);
    }

    for (auto it = m_processCpuSeries.begin(); it != m_processCpuSeries.end();) {
        if (!m_processes.contains(it.key()))
            it = m_processCpuSeries.erase(it);
        else
            ++it;
    }
    for (auto it = m_processMemSeries.begin(); it != m_processMemSeries.end();) {
        if (!m_processes.contains(it.key()))
            it = m_processMemSeries.erase(it);
        else
            ++it;
    }
    for (auto it = m_appCpuSeries.begin(); it != m_appCpuSeries.end();) {
        if (!apps.contains(it.key()))
            it = m_appCpuSeries.erase(it);
        else
            ++it;
    }
    for (auto it = m_appMemSeries.begin(); it != m_appMemSeries.end();) {
        if (!apps.contains(it.key()))
            it = m_appMemSeries.erase(it);
        else
            ++it;
    }
}

void Backend::sample()
{
    const qint64 nowMs = m_clock.elapsed();
    double elapsed = m_lastSampleMs > 0 ? (nowMs - m_lastSampleMs) / 1000.0 : 0.0;
    if (elapsed < 0.05)
        elapsed = 0.05;
    m_lastSampleMs = nowMs;

    if (nowMs - m_lastWindowRefreshMs > 5000) {
        refreshWindowList();
        m_lastWindowRefreshMs = nowMs;
    }

    // Whole-system CPU.
    const QVector<CpuTick> ticks = parseCpuStat(readTextFile(QStringLiteral("/proc/stat")));
    if (!ticks.isEmpty()) {
        if (m_cpuTicks.size() == ticks.size()) {
            m_coreUsage.clear();
            qint64 totalDelta = 0, idleDelta = 0;
            for (int i = 0; i < ticks.size(); ++i) {
                const qint64 coreTotal = ticks.at(i).total - m_cpuTicks.at(i);
                const qint64 coreIdle = ticks.at(i).idle - m_cpuIdle.at(i);
                totalDelta += qMax<qint64>(0, coreTotal);
                idleDelta += qMax<qint64>(0, coreIdle);
                const double usage = coreTotal > 0 ? (coreTotal - coreIdle) * 100.0 / coreTotal : 0.0;
                m_coreUsage.append(qBound(0.0, usage, 100.0));
            }
            m_cpuUsage = totalDelta > 0 ? qBound(0.0, (totalDelta - idleDelta) * 100.0 / totalDelta, 100.0) : 0;
        } else {
            m_coreUsage.clear();
            for (int i = 0; i < ticks.size(); ++i)
                m_coreUsage.append(0);
            m_cpuUsage = 0;
        }
        m_cpuTicks.clear();
        m_cpuIdle.clear();
        for (const CpuTick &tick : ticks) {
            m_cpuTicks.append(tick.total);
            m_cpuIdle.append(tick.idle);
        }
    }
    m_coreCount = qMax(1, m_coreUsage.size());

    // Frequency per core.
    m_coreFreq.resize(m_coreCount);
    double frequencyTotal = 0;
    for (int core = 0; core < m_coreCount; ++core) {
        double mhz = readNumber(QStringLiteral("/sys/devices/system/cpu/cpu%1/cpufreq/scaling_cur_freq").arg(core)) / 1000.0;
        if (mhz <= 0)
            mhz = m_hardware.value(QStringLiteral("cpuBaseMhz")).toDouble();
        m_coreFreq[core] = mhz;
        frequencyTotal += mhz;
    }
    const double frequency = m_coreCount > 0 ? frequencyTotal / m_coreCount : 0;

    // Memory.
    const MemoryInfo mem = parseMemInfo(readTextFile(QStringLiteral("/proc/meminfo")));
    const qint64 memUsed = qMax<qint64>(0, mem.total - mem.available);
    const qint64 cached = qMax<qint64>(0, mem.cached + mem.reclaimable - mem.shmem);
    const double memPercent = mem.total > 0 ? memUsed * 100.0 / mem.total : 0;

    // Disk throughput.
    QVariantList diskList;
    double diskRead = 0, diskWrite = 0;
    const QVector<DiskSample> diskStats = parseDiskStats(readTextFile(QStringLiteral("/proc/diskstats")));
    QStringList diskNames;
    for (const DiskSample &disk : diskStats) {
        if (!physicalDisk(disk.name))
            continue;
        diskNames.append(disk.name);
        const QVector<qint64> previous = m_diskPrevious.value(disk.name);
        double readRate = 0, writeRate = 0, busy = 0;
        if (previous.size() == 3) {
            readRate = qMax<qint64>(0, disk.readSectors - previous[0]) * 512.0 / elapsed;
            writeRate = qMax<qint64>(0, disk.writeSectors - previous[1]) * 512.0 / elapsed;
            busy = qBound(0.0, qMax<qint64>(0, disk.ioMs - previous[2]) / (elapsed * 1000.0) * 100.0, 100.0);
        }
        m_diskPrevious.insert(disk.name, {disk.readSectors, disk.writeSectors, disk.ioMs});
        diskRead += readRate;
        diskWrite += writeRate;
        if (!m_diskModels.contains(disk.name)) {
            QString model = readLine(QStringLiteral("/sys/block/%1/device/model").arg(disk.name));
            if (model.isEmpty())
                model = disk.name;
            m_diskModels.insert(disk.name, model);
        }
        if (!m_diskSizes.contains(disk.name))
            m_diskSizes.insert(disk.name, readNumber(QStringLiteral("/sys/block/%1/size").arg(disk.name)) * 512);
        QVariantMap entry{{QStringLiteral("name"), disk.name},
                          {QStringLiteral("model"), m_diskModels.value(disk.name)},
                          {QStringLiteral("read"), readRate},
                          {QStringLiteral("write"), writeRate},
                          {QStringLiteral("busy"), busy},
                          {QStringLiteral("size"), m_diskSizes.value(disk.name)}};
        if (disk.name == m_rootDisk) {
            entry.insert(QStringLiteral("rootUsed"), m_rootUsed);
            entry.insert(QStringLiteral("rootTotal"), m_rootTotal);
        }
        diskList.append(entry);
    }
    m_diskNames = diskNames;

    // Network throughput.
    QVariantList networkList;
    double netRx = 0, netTx = 0;
    const QVector<NetSample> netStats = parseNetDev(readTextFile(QStringLiteral("/proc/net/dev")));
    for (const NetSample &net : netStats) {
        if (!visibleNetwork(net.name))
            continue;
        const QVector<qint64> previous = m_netPrevious.value(net.name);
        double rx = 0, tx = 0;
        if (previous.size() == 2) {
            rx = qMax<qint64>(0, net.rxBytes - previous[0]) / elapsed;
            tx = qMax<qint64>(0, net.txBytes - previous[1]) / elapsed;
        }
        m_netPrevious.insert(net.name, {net.rxBytes, net.txBytes});
        netRx += rx;
        netTx += tx;
        networkList.append(QVariantMap{{QStringLiteral("name"), net.name},
                                       {QStringLiteral("rx"), rx},
                                       {QStringLiteral("tx"), tx},
                                       {QStringLiteral("addresses"), m_netAddresses.value(net.name)},
                                       {QStringLiteral("speed"), m_netSpeeds.value(net.name, 0)},
                                       {QStringLiteral("up"), readLine(QStringLiteral("/sys/class/net/%1/operstate").arg(net.name)) == QLatin1String("up")}});
    }

    // GPU.
    QVariantMap gpuMap{{QStringLiteral("available"), !m_gpuCards.isEmpty()},
                       {QStringLiteral("name"), m_gpuCards.isEmpty() ? QString()
                                                                     : m_hardware.value(QStringLiteral("gpu")).toString()},
                       {QStringLiteral("usage"), 0.0},
                       {QStringLiteral("temp"), -1.0},
                       {QStringLiteral("vramUsed"), 0LL},
                       {QStringLiteral("vramTotal"), 0LL},
                       {QStringLiteral("gttUsed"), 0LL},
                       {QStringLiteral("gttTotal"), 0LL}};
    if (!m_gpuCards.isEmpty()) {
        const QString card = m_gpuCards.first();
        const double usage = readNumber(QStringLiteral("/sys/class/drm/%1/device/gpu_busy_percent").arg(card), -1);
        const double temp = m_gpuTempPath.isEmpty() ? -1 : readNumber(m_gpuTempPath, -1) / 1000.0;
        qint64 vramUsed = readNumber(QStringLiteral("/sys/class/drm/%1/device/mem_info_vram_used").arg(card));
        qint64 vramTotal = readNumber(QStringLiteral("/sys/class/drm/%1/device/mem_info_vram_total").arg(card));
        qint64 gttUsed = readNumber(QStringLiteral("/sys/class/drm/%1/device/mem_info_gtt_used").arg(card));
        qint64 gttTotal = readNumber(QStringLiteral("/sys/class/drm/%1/device/mem_info_gtt_total").arg(card));
        gpuMap.insert(QStringLiteral("usage"), qBound(0.0, usage, 100.0));
        gpuMap.insert(QStringLiteral("temp"), temp);
        gpuMap.insert(QStringLiteral("vramUsed"), vramUsed);
        gpuMap.insert(QStringLiteral("vramTotal"), vramTotal);
        gpuMap.insert(QStringLiteral("gttUsed"), gttUsed);
        gpuMap.insert(QStringLiteral("gttTotal"), gttTotal);
    }

    // Temperature and power.
    if (nowMs - m_lastHardwareRefreshMs > 30000) {
        m_lastHardwareRefreshMs = nowMs;
        refreshHardwareVolumes();
    }
    const double temperature = m_coolingTempPath.isEmpty() ? -1 : readNumber(m_coolingTempPath, -1) / 1000.0;
    const double power = m_cpuPowerPath.isEmpty() ? -1 : readNumber(m_cpuPowerPath, -1) / 1000000.0;
    m_bootSeconds = 0;
    {
        const QString uptime = readTextFile(QStringLiteral("/proc/uptime"), 128);
        if (!uptime.isEmpty())
            m_bootSeconds = QDateTime::currentSecsSinceEpoch() - qint64(uptime.split(QLatin1Char(' ')).first().toDouble());
    }

    // Processes.
    QHash<int, ProcessEntry> current;
    const QByteArray pageSizeText = QByteArray::number(sysconf(_SC_PAGESIZE));
    const qint64 pageSize = pageSizeText.toLongLong();
    const qint64 clockTicks = qMax(1, int(sysconf(_SC_CLK_TCK)));
    const QStringList procEntries = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entryName : procEntries) {
        bool numeric = false;
        const int pid = entryName.toInt(&numeric);
        if (!numeric || pid <= 0)
            continue;
        ProcStat stat = parseProcStat(readTextFile(QStringLiteral("/proc/%1/stat").arg(pid), 8192));
        if (!stat.valid)
            continue;
        ProcessEntry entry;
        entry.pid = pid;
        entry.ppid = stat.ppid;
        entry.comm = stat.comm;
        entry.starttime = stat.starttime;
        entry.state = stat.state;
        entry.threads = stat.threads;
        entry.nice = stat.nice;
        entry.cpuTicks = stat.utime + stat.stime;
        entry.rssBytes = stat.rssPages * pageSize;

        const QString ioText = readTextFile(QStringLiteral("/proc/%1/io").arg(pid), 4096);
        for (const QString &line : ioText.split(QLatin1Char('\n'))) {
            if (line.startsWith(QLatin1String("read_bytes:")))
                entry.ioRead = line.section(QLatin1Char(' '), 1, 1).toLongLong();
            else if (line.startsWith(QLatin1String("write_bytes:")))
                entry.ioWrite = line.section(QLatin1Char(' '), 1, 1).toLongLong();
        }

        const auto previous = m_processes.constFind(pid);
        if (previous != m_processes.constEnd() && previous->starttime == entry.starttime) {
            entry.cpu = qMax<qint64>(0, entry.cpuTicks - previous->cpuTicks) * 100.0
                        / (elapsed * clockTicks * m_coreCount);
            entry.diskRead = qMax<qint64>(0, entry.ioRead - previous->ioRead) / elapsed;
            entry.diskWrite = qMax<qint64>(0, entry.ioWrite - previous->ioWrite) / elapsed;
            entry.suspended = previous->suspended;
        }
        entry.suspended = entry.suspended || entry.state == 'T' || entry.state == 't';
        entry.efficiency = m_efficiency.contains(pid);

        const Meta meta = m_meta.value(pid);
        if (meta.starttime != entry.starttime || meta.user.isEmpty()) {
            loadMeta(pid, entry);
        } else {
            entry.exe = meta.exe;
            entry.cmdline = meta.cmdline;
            entry.desktopName = meta.desktopName;
            entry.user = meta.user;
            entry.uid = meta.uid;
        }
        current.insert(pid, entry);
    }

    for (auto it = current.begin(); it != current.end(); ++it)
        classify(*it, current);
    m_processes = current;
    m_processTotal = m_processes.size();
    m_processHidden = 0;
    for (const ProcessEntry &entry : m_processes)
        if (entry.category == 2)
            ++m_processHidden;

    for (auto it = m_meta.begin(); it != m_meta.end();) {
        if (!m_processes.contains(it.key()))
            it = m_meta.erase(it);
        else
            ++it;
    }
    for (auto it = m_efficiency.begin(); it != m_efficiency.end();) {
        if (!m_processes.contains(*it))
            it = m_efficiency.erase(it);
        else
            ++it;
    }
    if (nowMs - m_lastMetaPruneMs > 60000) {
        m_lastMetaPruneMs = nowMs;
        m_ruleApplied.clear();
    }

    // Metrics map.
    QVariantList cores;
    for (double usage : m_coreUsage)
        cores.append(usage);
    QVariantList coreFreqs;
    for (double mhz : m_coreFreq)
        coreFreqs.append(mhz);

    qint64 threads = 0;
    QVariantList topForHistory;
    for (const ProcessEntry &entry : m_processes)
        threads += entry.threads;
    const QStringList handleFields = readTextFile(QStringLiteral("/proc/sys/fs/file-nr"), 128)
                                         .split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    const qint64 handles = handleFields.value(0).toLongLong();
    const QStringList loadParts = readTextFile(QStringLiteral("/proc/loadavg"), 128).split(QLatin1Char(' '));

    m_metrics = {{QStringLiteral("cpu"),
                  QVariantMap{{QStringLiteral("usage"), m_cpuUsage},
                              {QStringLiteral("freqMhz"), frequency},
                              {QStringLiteral("temp"), temperature},
                              {QStringLiteral("power"), power},
                              {QStringLiteral("cores"), m_coreCount},
                              {QStringLiteral("perCore"), cores},
                              {QStringLiteral("perCoreFreq"), coreFreqs},
                              {QStringLiteral("model"), m_cpuModel}}},
                 {QStringLiteral("memory"),
                  QVariantMap{{QStringLiteral("total"), mem.total},
                              {QStringLiteral("used"), memUsed},
                              {QStringLiteral("available"), mem.available},
                              {QStringLiteral("free"), mem.free},
                              {QStringLiteral("cached"), cached},
                              {QStringLiteral("buffers"), mem.buffers},
                              {QStringLiteral("swapTotal"), mem.swapTotal},
                              {QStringLiteral("swapUsed"), mem.swapTotal - mem.swapFree},
                              {QStringLiteral("percent"), memPercent}}},
                 {QStringLiteral("disks"), diskList},
                 {QStringLiteral("diskRead"), diskRead},
                 {QStringLiteral("diskWrite"), diskWrite},
                 {QStringLiteral("networks"), networkList},
                 {QStringLiteral("network"), QVariantMap{{QStringLiteral("rx"), netRx}, {QStringLiteral("tx"), netTx}}},
                 {QStringLiteral("gpu"), gpuMap},
                 {QStringLiteral("threads"), threads},
                 {QStringLiteral("handles"), handles},
                 {QStringLiteral("uptime"), qint64(QDateTime::currentSecsSinceEpoch() - m_bootSeconds)},
                 {QStringLiteral("processTotal"), m_processTotal},
                 {QStringLiteral("processHidden"), m_processHidden},
                 {QStringLiteral("load"), QVariantList{loadParts.value(0).toDouble(),
                                                       loadParts.value(1).toDouble(),
                                                       loadParts.value(2).toDouble()}}};

    // Keep the most useful processes for the history page.
    {
        QVector<const ProcessEntry *> ranked;
        for (const ProcessEntry &entry : m_processes)
            ranked.append(&entry);
        std::sort(ranked.begin(), ranked.end(), [](const ProcessEntry *a, const ProcessEntry *b) {
            return a->cpu > b->cpu;
        });
        QSet<int> chosen;
        for (int i = 0; i < ranked.size() && i < 10; ++i) {
            const ProcessEntry *entry = ranked.at(i);
            chosen.insert(entry->pid);
            topForHistory.append(QVariantMap{{QStringLiteral("pid"), entry->pid},
                                             {QStringLiteral("name"), processName(*entry)},
                                             {QStringLiteral("cpu"), entry->cpu},
                                             {QStringLiteral("mem"), entry->rssBytes}});
        }
        std::sort(ranked.begin(), ranked.end(), [](const ProcessEntry *a, const ProcessEntry *b) {
            return a->rssBytes > b->rssBytes;
        });
        for (int i = 0; i < ranked.size() && topForHistory.size() < 12; ++i) {
            const ProcessEntry *entry = ranked.at(i);
            if (chosen.contains(entry->pid))
                continue;
            chosen.insert(entry->pid);
            topForHistory.append(QVariantMap{{QStringLiteral("pid"), entry->pid},
                                             {QStringLiteral("name"), processName(*entry)},
                                             {QStringLiteral("cpu"), entry->cpu},
                                             {QStringLiteral("mem"), entry->rssBytes}});
        }
    }

    appendSeries();
    m_seriesMap = {{QStringLiteral("cpu"), toVariantList(m_cpuSeries)},
                   {QStringLiteral("perCore"), QVariantList{}},
                   {QStringLiteral("mem"), toVariantList(m_memSeries)},
                   {QStringLiteral("diskRead"), toVariantList(m_diskReadSeries)},
                   {QStringLiteral("diskWrite"), toVariantList(m_diskWriteSeries)},
                   {QStringLiteral("netRx"), toVariantList(m_netRxSeries)},
                   {QStringLiteral("netTx"), toVariantList(m_netTxSeries)},
                   {QStringLiteral("gpu"), toVariantList(m_gpuSeries)}};
    QVariantList perCoreLists;
    for (const QVector<double> &values : m_perCoreSeries)
        perCoreLists.append(toVariantList(values));
    m_seriesMap.insert(QStringLiteral("perCore"), perCoreLists);

    if (m_page == 0) {
        rebuildRows(m_sortColumn != QLatin1String("name") && !m_sortPaused);
        rebuildDetails();
    }
    emit sampleChanged();
    emit seriesChanged();

    if (m_recording && nowMs - m_lastHistoryMs >= kHistoryIntervalMs) {
        m_lastHistoryMs = nowMs;
        const QVariantMap frame{{QStringLiteral("cpu"), m_cpuUsage},
                                {QStringLiteral("mem"), memUsed},
                                {QStringLiteral("memTotal"), mem.total},
                                {QStringLiteral("diskRead"), diskRead},
                                {QStringLiteral("diskWrite"), diskWrite},
                                {QStringLiteral("netRx"), netRx},
                                {QStringLiteral("netTx"), netTx},
                                {QStringLiteral("gpu"), gpuMap.value(QStringLiteral("usage")).toDouble()},
                                {QStringLiteral("procs"), topForHistory}};
        m_history.record(QDateTime::currentMSecsSinceEpoch(), frame);
        if (nowMs - m_lastPruneMs > 3600000) {
            m_lastPruneMs = nowMs;
            m_history.prune();
            m_historyBytes = m_history.bytes();
            emit historyBytesChanged();
        }
    }
}

void Backend::refreshHardwareVolumes()
{
    const QStorageInfo root = QStorageInfo::root();
    if (root.isValid()) {
        m_rootTotal = root.bytesTotal();
        m_rootUsed = root.bytesTotal() - root.bytesFree();
        QString device = QFileInfo(root.device()).fileName();
        static const QRegularExpression pattern(
            QStringLiteral("^(sd[a-z]+|vd[a-z]+|nvme\\d+n\\d+|mmcblk\\d+)"));
        const auto match = pattern.match(device);
        if (match.hasMatch())
            m_rootDisk = match.captured(1);
    }
    m_hardware.insert(QStringLiteral("rootTotal"), m_rootTotal);
    m_hardware.insert(QStringLiteral("rootUsed"), m_rootUsed);
    m_hardware.insert(QStringLiteral("rootDisk"), m_rootDisk);
    emit hardwareChanged();
}

void Backend::buildHardware()
{
    QString cpuModel;
    QFile cpuInfo(QStringLiteral("/proc/cpuinfo"));
    if (cpuInfo.open(QIODevice::ReadOnly)) {
        const QStringList lines = QString::fromUtf8(cpuInfo.readAll()).split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            if (line.startsWith(QLatin1String("model name"))) {
                cpuModel = line.section(QLatin1Char(':'), 1).trimmed();
                break;
            }
        }
    }
    if (cpuModel.isEmpty())
        cpuModel = QSysInfo::currentCpuArchitecture();
    m_cpuModel = cpuModel;

    const MemoryInfo mem = parseMemInfo(readTextFile(QStringLiteral("/proc/meminfo")));

    // hwmon sensors.
    m_coolingTempPath.clear();
    m_cpuPowerPath.clear();
    m_gpuTempPath.clear();
    const QStringList hwmons = QDir(QStringLiteral("/sys/class/hwmon")).entryList(
        {QStringLiteral("hwmon*")}, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &hwmon : hwmons) {
        const QString directory = QStringLiteral("/sys/class/hwmon/") + hwmon;
        const QString name = readLine(directory + QStringLiteral("/name"));
        if (name == QLatin1String("k10temp") || name == QLatin1String("coretemp")
            || name == QLatin1String("zenpower") || name == QLatin1String("cpu_thermal")) {
            if (m_coolingTempPath.isEmpty() && QFileInfo::exists(directory + QStringLiteral("/temp1_input")))
                m_coolingTempPath = directory + QStringLiteral("/temp1_input");
        }
        if (name == QLatin1String("fam15h_power") || name == QLatin1String("zenpower")) {
            if (m_cpuPowerPath.isEmpty() && QFileInfo::exists(directory + QStringLiteral("/power1_average")))
                m_cpuPowerPath = directory + QStringLiteral("/power1_average");
        }
    }

    // GPUs.
    m_gpuCards.clear();
    const QStringList drmEntries = QDir(QStringLiteral("/sys/class/drm")).entryList(
        {QStringLiteral("card[0-9]*")}, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &card : drmEntries) {
        const QString busy = QStringLiteral("/sys/class/drm/%1/device/gpu_busy_percent").arg(card);
        if (!QFileInfo::exists(busy))
            continue;
        m_gpuCards.append(card);
        if (m_gpuTempPath.isEmpty()) {
            const QString hwmonDirectory = QStringLiteral("/sys/class/drm/%1/device/hwmon").arg(card);
            const QStringList sensors = QDir(hwmonDirectory).entryList(
                {QStringLiteral("hwmon*")}, QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QString &sensor : sensors) {
                const QString path = hwmonDirectory + QLatin1Char('/') + sensor + QStringLiteral("/temp1_input");
                if (QFileInfo::exists(path)) {
                    m_gpuTempPath = path;
                    break;
                }
            }
        }
    }

    // Disks and network.
    QVariantList disks;
    const QStringList blockEntries = QDir(QStringLiteral("/sys/block")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &disk : blockEntries) {
        if (!physicalDisk(disk))
            continue;
        QString model = readLine(QStringLiteral("/sys/block/%1/device/model").arg(disk));
        if (model.isEmpty())
            model = disk;
        const qint64 size = qint64(readNumber(QStringLiteral("/sys/block/%1/size").arg(disk)) * 512);
        m_diskModels.insert(disk, model);
        m_diskSizes.insert(disk, size);
        disks.append(QVariantMap{{QStringLiteral("name"), disk}, {QStringLiteral("model"), model}, {QStringLiteral("size"), size}});
    }

    QVariantList networks;
    for (const QNetworkInterface &interface : QNetworkInterface::allInterfaces()) {
        if (interface.flags().testFlag(QNetworkInterface::IsLoopBack) || !visibleNetwork(interface.name()))
            continue;
        QStringList addresses;
        for (const QNetworkAddressEntry &entry : interface.addressEntries())
            addresses.append(entry.ip().toString());
        m_netAddresses.insert(interface.name(), addresses);
        const int speed = int(readNumber(QStringLiteral("/sys/class/net/%1/speed").arg(interface.name()), 0));
        if (speed > 0)
            m_netSpeeds.insert(interface.name(), speed);
        networks.append(QVariantMap{{QStringLiteral("name"), interface.name()},
                                    {QStringLiteral("addresses"), addresses},
                                    {QStringLiteral("speed"), speed}});
    }

    QString gpuName;
    if (!m_gpuCards.isEmpty()) {
        const QString vendor = readLine(QStringLiteral("/sys/class/drm/%1/device/vendor").arg(m_gpuCards.first()));
        const QString vendorName = gpuVendorName(vendor);
        gpuName = vendorName.isEmpty() ? QStringLiteral("GPU 0") : vendorName + QStringLiteral(" GPU");
    }

    m_hardware = {{QStringLiteral("cpuModel"), cpuModel},
                  {QStringLiteral("cpuCores"), QThread::idealThreadCount()},
                  {QStringLiteral("cpuBaseMhz"), 0.0},
                  {QStringLiteral("memoryTotal"), mem.total},
                  {QStringLiteral("hostname"), QSysInfo::machineHostName()},
                  {QStringLiteral("os"), QSysInfo::prettyProductName()},
                  {QStringLiteral("kernel"), QSysInfo::kernelVersion()},
                  {QStringLiteral("qt"), QString::fromLatin1(qVersion())},
                  {QStringLiteral("disks"), disks},
                  {QStringLiteral("networks"), networks},
                  {QStringLiteral("gpu"), gpuName},
                  {QStringLiteral("gpuAvailable"), !m_gpuCards.isEmpty()},
                  {QStringLiteral("rootTotal"), m_rootTotal},
                  {QStringLiteral("rootUsed"), m_rootUsed},
                  {QStringLiteral("rootDisk"), m_rootDisk}};
    refreshHardwareVolumes();
    emit hardwareChanged();
}

void Backend::killPids(const QVector<int> &pids, bool tree, bool force)
{
    QSet<int> targets;
    QVector<int> queue = pids;
    while (!queue.isEmpty()) {
        const int pid = queue.takeLast();
        if (pid <= 0 || pid == getpid() || pid == 1 || targets.contains(pid))
            continue;
        targets.insert(pid);
        if (tree) {
            for (auto it = m_processes.constBegin(); it != m_processes.constEnd(); ++it)
                if (it->ppid == pid)
                    queue.append(it.key());
        }
    }

    int sent = 0, denied = 0;
    for (int pid : targets) {
        if (::kill(pid, force ? SIGKILL : SIGTERM) == 0)
            ++sent;
        else
            ++denied;
    }
    if (!force && sent > 0) {
        QVector<int> pending;
        for (int pid : targets)
            if (::kill(pid, 0) == 0)
                pending.append(pid);
        if (!pending.isEmpty()) {
            QTimer::singleShot(1800, this, [pending] {
                for (int pid : pending)
                    if (::kill(pid, 0) == 0)
                        ::kill(pid, SIGKILL);
            });
        }
    }
    if (sent > 0)
        notify(tr("%n process(es) ended.", "", sent));
    if (denied > 0)
        notify(tr("Some processes could not be ended. Run Aigpart Argus as administrator to end them."), true);
}

void Backend::killKey(const QString &key, bool tree, bool force)
{
    const QVector<int> pids = pidsForKey(key);
    if (pids.isEmpty()) {
        notify(tr("The process has already exited."), true);
        return;
    }
    killPids(pids, tree, force);
}

void Backend::setPriorityKey(const QString &key, int nice)
{
    nice = qBound(-20, nice, 19);
    int changed = 0, denied = 0;
    for (int pid : pidsForKey(key)) {
        if (pid == getpid())
            continue;
        if (setpriority(PRIO_PROCESS, pid, nice) == 0)
            ++changed;
        else
            ++denied;
    }
    if (changed > 0)
        notify(tr("Priority changed for %n process(es).", "", changed));
    if (denied > 0)
        notify(tr("Priority could not be changed. Run Aigpart Argus as administrator."), true);
}

void Backend::applyEfficiency(const QVector<int> &pids, bool enabled)
{
    for (int pid : pids) {
        if (pid == getpid())
            continue;
        if (enabled) {
            m_restoreNice.insert(pid, m_processes.value(pid).nice);
            setpriority(PRIO_PROCESS, pid, 19);
            QProcess::startDetached(QStringLiteral("ionice"), {QStringLiteral("-c"), QStringLiteral("3"),
                                                               QStringLiteral("-p"), QString::number(pid)});
            m_efficiency.insert(pid);
        } else {
            setpriority(PRIO_PROCESS, pid, m_restoreNice.value(pid, 0));
            QProcess::startDetached(QStringLiteral("ionice"), {QStringLiteral("-c"), QStringLiteral("2"),
                                                               QStringLiteral("-n"), QStringLiteral("4"),
                                                               QStringLiteral("-p"), QString::number(pid)});
            m_efficiency.remove(pid);
            m_restoreNice.remove(pid);
        }
    }
}

void Backend::toggleEfficiencyKey(const QString &key)
{
    const QVector<int> pids = pidsForKey(key);
    if (pids.isEmpty())
        return;
    bool allEfficient = true;
    for (int pid : pids)
        allEfficient = allEfficient && m_efficiency.contains(pid);
    applyEfficiency(pids, !allEfficient);
    notify(allEfficient ? tr("Efficiency mode disabled.") : tr("Efficiency mode enabled."));
}

void Backend::toggleSuspendKey(const QString &key)
{
    const QVector<int> pids = pidsForKey(key);
    if (pids.isEmpty())
        return;
    bool allSuspended = true;
    for (int pid : pids)
        allSuspended = allSuspended && m_processes.value(pid).suspended;
    int changed = 0;
    for (int pid : pids) {
        if (pid == getpid() || pid == 1)
            continue;
        if (::kill(pid, allSuspended ? SIGCONT : SIGSTOP) == 0)
            ++changed;
    }
    notify(allSuspended ? tr("%n process(es) resumed.", "", changed)
                        : tr("%n process(es) suspended.", "", changed));
}

void Backend::addRuleForKey(const QString &key)
{
    const QVector<int> pids = pidsForKey(key);
    if (pids.isEmpty())
        return;
    const ProcessEntry entry = m_processes.value(pids.first());
    if (entry.exe.isEmpty()) {
        notify(tr("This process has no executable file to match."), true);
        return;
    }
    QVariantList list = m_rules;
    bool replaced = false;
    for (int i = 0; i < list.size(); ++i) {
        QVariantMap rule = list.at(i).toMap();
        if (rule.value(QStringLiteral("exe")).toString() == entry.exe) {
            rule.insert(QStringLiteral("name"), processName(entry));
            rule.insert(QStringLiteral("nice"), entry.nice);
            rule.insert(QStringLiteral("efficiency"), entry.efficiency);
            list[i] = rule;
            replaced = true;
            break;
        }
    }
    if (!replaced) {
        list.append(QVariantMap{{QStringLiteral("name"), processName(entry)},
                                {QStringLiteral("exe"), entry.exe},
                                {QStringLiteral("nice"), entry.nice},
                                {QStringLiteral("efficiency"), entry.efficiency}});
    }
    m_rules = list;
    saveRules();
    emit rulesChanged();
    notify(tr("A rule was added for %1.").arg(processName(entry)));
}

void Backend::removeRule(int index)
{
    if (index < 0 || index >= m_rules.size())
        return;
    m_rules.removeAt(index);
    saveRules();
    emit rulesChanged();
}

void Backend::loadRules()
{
    m_rules.clear();
    QFile file(rulesPath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    QJsonArray array;
    if (document.isArray())
        array = document.array();
    else
        array = document.object().value(QStringLiteral("rules")).toArray();
    for (const QJsonValue &value : array)
        m_rules.append(value.toObject().toVariantMap());
}

void Backend::saveRules()
{
    QJsonArray array;
    for (const QVariant &value : m_rules)
        array.append(QJsonObject::fromVariantMap(value.toMap()));
    const QJsonObject root{{QStringLiteral("rules"), array}};
    writeTextAtomic(rulesPath(), QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)));
}

void Backend::applyRule(ProcessEntry &entry)
{
    if (entry.exe.isEmpty())
        return;
    for (const QVariant &value : m_rules) {
        const QVariantMap rule = value.toMap();
        if (rule.value(QStringLiteral("exe")).toString() != entry.exe)
            continue;
        const int nice = rule.value(QStringLiteral("nice"), 0).toInt();
        if (nice != 0)
            setpriority(PRIO_PROCESS, entry.pid, nice);
        if (rule.value(QStringLiteral("efficiency")).toBool()) {
            m_restoreNice.insert(entry.pid, entry.nice);
            setpriority(PRIO_PROCESS, entry.pid, 19);
            QProcess::startDetached(QStringLiteral("ionice"), {QStringLiteral("-c"), QStringLiteral("3"),
                                                               QStringLiteral("-p"), QString::number(entry.pid)});
            m_efficiency.insert(entry.pid);
            entry.efficiency = true;
        } else if (nice != 0) {
            entry.nice = nice;
        }
        m_ruleApplied.insert(entry.pid);
        break;
    }
}

void Backend::openLocationForKey(const QString &key)
{
    const QVector<int> pids = pidsForKey(key);
    if (pids.isEmpty())
        return;
    const QString exe = m_processes.value(pids.first()).exe;
    if (exe.isEmpty()) {
        notify(tr("This process has no executable file."), true);
        return;
    }
    const QString directory = QFileInfo(exe).absolutePath();
    if (!QProcess::startDetached(QStringLiteral("xdg-open"), {directory}))
        notify(tr("Could not open %1.").arg(directory), true);
}

void Backend::copyText(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
    notify(tr("Copied."));
}

void Backend::runCommand(const QString &command, bool elevated)
{
    const QString trimmed = command.trimmed();
    if (trimmed.isEmpty()) {
        notify(tr("Enter a program or command to run."), true);
        return;
    }
    bool started = false;
    if (elevated)
        started = QProcess::startDetached(QStringLiteral("pkexec"), {QStringLiteral("sh"), QStringLiteral("-c"), trimmed});
    else
        started = QProcess::startDetached(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), trimmed},
                                          QDir::homePath());
    if (!started) {
        notify(tr("The command could not be started."), true);
        return;
    }
    notify(elevated ? tr("Started with administrator rights.") : tr("Started."));
}

void Backend::refreshServices()
{
    QProcess process;
    process.start(QStringLiteral("systemctl"),
                  {QStringLiteral("list-units"), QStringLiteral("--type=service"), QStringLiteral("--all"),
                   QStringLiteral("--plain"), QStringLiteral("--no-legend"), QStringLiteral("--no-pager")});
    if (!process.waitForFinished(5000)) {
        process.kill();
        notify(tr("systemctl did not answer."), true);
        return;
    }

    QHash<QString, QString> unitFiles;
    QProcess files;
    files.start(QStringLiteral("systemctl"),
                {QStringLiteral("list-unit-files"), QStringLiteral("--type=service"),
                 QStringLiteral("--no-legend"), QStringLiteral("--no-pager")});
    if (files.waitForFinished(5000)) {
        for (const QString &line : QString::fromUtf8(files.readAllStandardOutput()).split(QLatin1Char('\n'))) {
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() >= 2)
                unitFiles.insert(parts.at(0), parts.at(1));
        }
    } else {
        files.kill();
    }

    QVariantList list;
    static const QRegularExpression pattern(
        QStringLiteral("^(\\S+)\\s+(\\S+)\\s+(\\S+)\\s+(\\S+)\\s+(.*)$"));
    for (const QString &line : QString::fromUtf8(process.readAllStandardOutput()).split(QLatin1Char('\n'))) {
        const auto match = pattern.match(line.trimmed());
        if (!match.hasMatch())
            continue;
        const QString unit = match.captured(1);
        if (!unit.endsWith(QLatin1String(".service")))
            continue;
        const QString active = match.captured(3);
        list.append(QVariantMap{{QStringLiteral("unit"), unit},
                                {QStringLiteral("name"), unit.chopped(8)},
                                {QStringLiteral("load"), match.captured(2)},
                                {QStringLiteral("active"), active},
                                {QStringLiteral("sub"), match.captured(4)},
                                {QStringLiteral("description"), match.captured(5)},
                                {QStringLiteral("unitFile"), unitFiles.value(unit)},
                                {QStringLiteral("running"), active == QLatin1String("active")},
                                {QStringLiteral("failed"), active == QLatin1String("failed")}});
    }
    QSet<QString> listed;
    for (const QVariant &entry : list)
        listed.insert(entry.toMap().value(QStringLiteral("unit")).toString());
    for (auto it = unitFiles.constBegin(); it != unitFiles.constEnd(); ++it) {
        if (listed.contains(it.key()))
            continue;
        list.append(QVariantMap{{QStringLiteral("unit"), it.key()},
                                {QStringLiteral("name"), it.key().chopped(8)},
                                {QStringLiteral("load"), QStringLiteral("loaded")},
                                {QStringLiteral("active"), QStringLiteral("inactive")},
                                {QStringLiteral("sub"), QStringLiteral("dead")},
                                {QStringLiteral("description"), QString()},
                                {QStringLiteral("unitFile"), it.value()},
                                {QStringLiteral("running"), false},
                                {QStringLiteral("failed"), false}});
    }
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("unit")).toString()
             < b.toMap().value(QStringLiteral("unit")).toString();
    });
    m_services = list;
    emit servicesChanged();
}

void Backend::serviceAction(const QString &unit, const QString &action)
{
    static const QStringList allowed{QStringLiteral("start"), QStringLiteral("stop"), QStringLiteral("restart"),
                                     QStringLiteral("enable"), QStringLiteral("disable")};
    if (!allowed.contains(action) || unit.isEmpty())
        return;
    auto *process = new QProcess(this);
    auto *timeout = new QTimer(process);
    timeout->setSingleShot(true);
    timeout->setInterval(20000);
    connect(timeout, &QTimer::timeout, process, [process] {
        process->kill();
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, process, timeout, unit, action](int code, QProcess::ExitStatus status) {
        timeout->stop();
        const QString error = QString::fromUtf8(process->readAllStandardError()).trimmed();
        QString actionLabel = action;
        if (action == QLatin1String("start"))
            actionLabel = tr("start");
        else if (action == QLatin1String("stop"))
            actionLabel = tr("stop");
        else if (action == QLatin1String("restart"))
            actionLabel = tr("restart");
        else if (action == QLatin1String("enable"))
            actionLabel = tr("enable");
        else if (action == QLatin1String("disable"))
            actionLabel = tr("disable");
        if (code == 0 && status == QProcess::NormalExit)
            notify(tr("%1: %2 succeeded.").arg(unit, actionLabel));
        else
            notify(error.isEmpty() ? tr("%1: %2 failed.").arg(unit, actionLabel) : error, true);
        process->deleteLater();
        QTimer::singleShot(800, this, &Backend::refreshServices);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, timeout](QProcess::ProcessError) {
        timeout->stop();
        notify(tr("systemctl could not be started."), true);
        process->deleteLater();
    });
    timeout->start();
    process->start(QStringLiteral("systemctl"), {action, unit});
}

void Backend::refreshStartup()
{
    struct Item {
        QString path;
        QString origin;
        bool system = false;
        QVariantMap fields;
    };
    QHash<QString, Item> byName;
    const QString userDirectory = QDir::homePath() + QStringLiteral("/.config/autostart");

    auto readItem = [](const QString &path) {
        QVariantMap fields;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return fields;
        const QString text = QString::fromUtf8(file.read(256 * 1024));
        fields.insert(QStringLiteral("name"), desktopValue(text, QStringLiteral("Name")));
        fields.insert(QStringLiteral("exec"), desktopValue(text, QStringLiteral("Exec")));
        fields.insert(QStringLiteral("hidden"),
                      desktopValue(text, QStringLiteral("Hidden")) == QLatin1String("true"));
        fields.insert(QStringLiteral("gnomeDisabled"),
                      desktopValue(text, QStringLiteral("X-GNOME-Autostart-enabled")) == QLatin1String("false"));
        fields.insert(QStringLiteral("comment"), desktopValue(text, QStringLiteral("Comment")));
        return fields;
    };

    const QStringList systemDirectories{QStringLiteral("/etc/xdg/autostart"),
                                        QStringLiteral("/usr/share/autostart")};
    for (const QString &directoryPath : systemDirectories) {
        QDir directory(directoryPath);
        if (!directory.exists())
            continue;
        for (const QString &entry : directory.entryList({QStringLiteral("*.desktop")}, QDir::Files)) {
            Item item;
            item.path = directory.filePath(entry);
            item.origin = item.path;
            item.system = true;
            item.fields = readItem(item.path);
            const QString override = userDirectory + QLatin1Char('/') + entry;
            if (QFileInfo::exists(override)) {
                const QVariantMap userFields = readItem(override);
                item.path = override;
                item.fields.insert(QStringLiteral("hidden"), userFields.value(QStringLiteral("hidden")));
                item.fields.insert(QStringLiteral("gnomeDisabled"), userFields.value(QStringLiteral("gnomeDisabled")));
            }
            byName.insert(entry, item);
        }
    }
    QDir userDir(userDirectory);
    if (userDir.exists()) {
        for (const QString &entry : userDir.entryList({QStringLiteral("*.desktop")}, QDir::Files)) {
            const QString path = userDir.filePath(entry);
            if (byName.contains(entry) && byName.value(entry).system)
                continue;
            Item item;
            item.path = path;
            item.origin = path;
            item.system = false;
            item.fields = readItem(path);
            byName.insert(entry, item);
        }
    }

    QVariantList items;
    for (const Item &item : byName) {
        if (item.fields.value(QStringLiteral("name")).toString().isEmpty())
            continue;
        const bool hidden = item.fields.value(QStringLiteral("hidden")).toBool()
                            || item.fields.value(QStringLiteral("gnomeDisabled")).toBool();
        items.append(QVariantMap{{QStringLiteral("path"), item.path},
                                 {QStringLiteral("origin"), item.origin},
                                 {QStringLiteral("system"), item.system},
                                 {QStringLiteral("name"), item.fields.value(QStringLiteral("name"))},
                                 {QStringLiteral("exec"), item.fields.value(QStringLiteral("exec"))},
                                 {QStringLiteral("comment"), item.fields.value(QStringLiteral("comment"))},
                                 {QStringLiteral("enabled"), !hidden}});
    }
    std::sort(items.begin(), items.end(), [](const QVariant &a, const QVariant &b) {
        return QString::localeAwareCompare(a.toMap().value(QStringLiteral("name")).toString().toLower(),
                                           b.toMap().value(QStringLiteral("name")).toString().toLower()) < 0;
    });
    m_startupItems = items;
    emit startupChanged();
}

void Backend::toggleStartup(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        notify(tr("The startup item could not be read."), true);
        return;
    }
    const QString text = QString::fromUtf8(file.read(256 * 1024));
    file.close();
    const QVariantMap fields = [&] {
        QVariantMap map;
        map.insert(QStringLiteral("hidden"), desktopValue(text, QStringLiteral("Hidden")) == QLatin1String("true"));
        map.insert(QStringLiteral("gnomeDisabled"),
                   desktopValue(text, QStringLiteral("X-GNOME-Autostart-enabled")) == QLatin1String("false"));
        return map;
    }();
    const bool currentlyHidden = fields.value(QStringLiteral("hidden")).toBool()
                                 || fields.value(QStringLiteral("gnomeDisabled")).toBool();
    const bool enable = currentlyHidden;
    const QString userDirectory = QDir::homePath() + QStringLiteral("/.config/autostart");

    if (path.startsWith(QStringLiteral("/etc/xdg/autostart/")) || path.startsWith(QStringLiteral("/usr/share/autostart/"))) {
        const QString target = userDirectory + QLatin1Char('/') + QFileInfo(path).fileName();
        if (!writeTextAtomic(target, setDesktopHidden(text, true))) {
            notify(tr("The startup item could not be changed."), true);
            return;
        }
        notify(tr("The startup item was disabled for this user."));
    } else {
        if (!writeTextAtomic(path, setDesktopHidden(text, !enable))) {
            notify(tr("The startup item could not be changed."), true);
            return;
        }
        notify(enable ? tr("The startup item was enabled.") : tr("The startup item was disabled."));
    }
    refreshStartup();
}

void Backend::setStartAtLogin(bool enabled)
{
    const QString path = QDir::homePath() + QStringLiteral("/.config/autostart/aigpart-argus.desktop");
    if (enabled) {
        if (!writeTextAtomic(path, defaultAutostartEntry())) {
            notify(tr("Could not create the autostart entry."), true);
            return;
        }
    } else if (QFileInfo::exists(path)) {
        QFile::remove(path);
    }
    m_startAtLogin = enabled;
    QSettings().setValue(QStringLiteral("startAtLogin"), enabled);
    emit settingsChanged();
    notify(enabled ? tr("Aigpart Argus will start when you sign in.") : tr("Aigpart Argus will not start when you sign in."));
}

void Backend::refreshConnections()
{
    QProcess process;
    process.start(QStringLiteral("ss"), {QStringLiteral("-H"), QStringLiteral("-tunap")});
    if (!process.waitForFinished(2500)) {
        process.kill();
        notify(tr("ss did not answer."), true);
        return;
    }
    QVariantList rows;
    for (const SocketRow &row : parseSs(QString::fromUtf8(process.readAllStandardOutput()))) {
        QString processName = row.process;
        bool system = false;
        if (row.pid > 0 && m_processes.contains(row.pid)) {
            const ProcessEntry &entry = m_processes.value(row.pid);
            if (processName.isEmpty() || processName == QLatin1String("—"))
                processName = this->processName(entry);
            system = entry.category == 2;
        } else if (row.pid <= 0) {
            system = true;
        }
        rows.append(QVariantMap{{QStringLiteral("protocol"), row.protocol.toUpper()},
                                {QStringLiteral("state"), row.state},
                                {QStringLiteral("localAddress"), addressText(row.localAddress)},
                                {QStringLiteral("localPort"), row.localPort},
                                {QStringLiteral("peerAddress"), addressText(row.peerAddress)},
                                {QStringLiteral("peerPort"), row.peerPort},
                                {QStringLiteral("pid"), row.pid},
                                {QStringLiteral("process"), processName},
                                {QStringLiteral("system"), system},
                                {QStringLiteral("v6"), row.localAddress.contains(QLatin1Char(':'))}});
    }
    std::sort(rows.begin(), rows.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap left = a.toMap();
        const QVariantMap right = b.toMap();
        if (left.value(QStringLiteral("localPort")).toInt() != right.value(QStringLiteral("localPort")).toInt())
            return left.value(QStringLiteral("localPort")).toInt() < right.value(QStringLiteral("localPort")).toInt();
        return left.value(QStringLiteral("process")).toString()
             < right.value(QStringLiteral("process")).toString();
    });
    m_connections = rows;
    emit connectionsChanged();
}

void Backend::disconnectSocket(const QString &protocol, const QString &localAddress, int localPort,
                               const QString &peerAddress, int peerPort)
{
    Q_UNUSED(localAddress)
    Q_UNUSED(peerAddress)
    if (protocol.compare(QLatin1String("TCP"), Qt::CaseInsensitive) != 0) {
        notify(tr("Only TCP connections can be disconnected."), true);
        return;
    }
    QStringList arguments{QStringLiteral("-K"), QStringLiteral("-t")};
    if (peerPort > 0) {
        arguments << QStringLiteral("dport") << QStringLiteral("=") << QStringLiteral(":%1").arg(peerPort);
    }
    arguments << QStringLiteral("sport") << QStringLiteral("=") << QStringLiteral(":%1").arg(localPort);
    QProcess process;
    process.start(QStringLiteral("ss"), arguments);
    if (!process.waitForFinished(3000)) {
        process.kill();
        notify(tr("The connection could not be disconnected."), true);
        return;
    }
    const QString error = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (process.exitCode() == 0 && error.isEmpty())
        notify(tr("The connection was disconnected."));
    else
        notify(error.isEmpty() ? tr("The connection could not be disconnected. Administrator rights are required.")
                               : error,
               true);
    refreshConnections();
}

void Backend::findFileUsers(const QString &path)
{
    m_fileUsagePath = path;
    m_fileUsers.clear();
    m_fileUsageStatus = tr("Checking…");
    emit fileUsersChanged();
    const QString target = path;
    QTimer::singleShot(30, this, [this, target] {
        if (!QFileInfo::exists(target)) {
            m_fileUsageStatus = tr("The file or folder no longer exists.");
            emit fileUsersChanged();
            return;
        }
        int scanned = 0;
        m_fileUsers = ::findFileUsers(target, &scanned);
        if (m_fileUsers.isEmpty())
            m_fileUsageStatus = tr("No process is using this file or folder.");
        else
            m_fileUsageStatus = tr("Found %n process(es) using this file or folder.", "", m_fileUsers.size());
        emit fileUsersChanged();
    });
}

void Backend::choosePath(bool directory)
{
    m_picker->open(directory);
}

void Backend::loadHistory(const QString &range)
{
    m_historyRange = range;
    QSettings().setValue(QStringLiteral("historyRange"), range);
    loadHistoryFromStore(range);
}

void Backend::loadHistoryFromStore(const QString &range)
{
    m_historyData = m_history.load(range);
    m_historyBytes = m_history.bytes();
    emit historyBytesChanged();
    emit historyChanged();
}

void Backend::selectHistoryTime(qint64 timestamp)
{
    m_pageSelectionTime = timestamp;
    m_historyTop = m_history.topAt(timestamp, 8);
    emit historyTopChanged();
}

void Backend::clearHistorySelection()
{
    m_pageSelectionTime = 0;
    m_historyTop.clear();
    emit historyTopChanged();
}

void Backend::clearHistory()
{
    m_history.clear();
    m_historyTop.clear();
    emit historyTopChanged();
    loadHistoryFromStore(m_historyRange);
    m_historyBytes = m_history.bytes();
    emit historyBytesChanged();
    notify(tr("History cleared."));
}

void Backend::saveSetting(const QString &key, const QVariant &value)
{
    if (key == QLatin1String("refreshMs")) {
        m_refreshMs = qBound(250, value.toInt(), 10000);
        m_timer.setInterval(m_refreshMs);
    } else if (key == QLatin1String("recordHistory")) {
        m_recording = value.toBool();
    } else if (key == QLatin1String("overviewMode")) {
        const QString mode = value.toString();
        if (mode == QLatin1String("auto") || mode == QLatin1String("always") || mode == QLatin1String("hidden"))
            m_overviewMode = mode;
    } else if (key == QLatin1String("confirmKill")) {
        m_confirmKill = value.toBool();
    } else if (key == QLatin1String("networkBits")) {
        m_networkBits = value.toBool();
    } else if (key == QLatin1String("hideSystem")) {
        setHideSystemProcesses(value.toBool());
        return;
    } else if (key == QLatin1String("hideSystemConnections")) {
        setHideSystemConnections(value.toBool());
        return;
    } else if (key == QLatin1String("defaultView")) {
        setViewMode(value.toString());
        return;
    } else if (key == QLatin1String("detailMode")) {
        setDetailMode(value.toInt());
        return;
    } else if (key == QLatin1String("startAtLogin")) {
        setStartAtLogin(value.toBool());
        return;
    } else if (key == QLatin1String("historyRange")) {
        loadHistory(value.toString());
        return;
    } else if (key == QLatin1String("performanceDevice")) {
        setPerformanceDevice(value.toString());
        return;
    } else {
        return;
    }
    QSettings().setValue(key, value);
    emit settingsChanged();
}

void Backend::refreshNow()
{
    sample();
}

void Backend::notify(const QString &text, bool error)
{
    emit toast(text, error);
}
