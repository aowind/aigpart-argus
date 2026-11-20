#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include "historystore.h"
#include "processmodel.h"

class PortalFilePicker;

// The application's state: samples /proc and /sys, groups processes for the
// three table views, and exposes the pages' data and actions to QML.
class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(ProcessModel *processModel READ processModel CONSTANT)
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(QString sortColumn READ sortColumn NOTIFY sortChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending NOTIFY sortChanged)
    Q_PROPERTY(bool sortPaused READ sortPaused WRITE setSortPaused NOTIFY sortPausedChanged)
    Q_PROPERTY(bool hideSystemProcesses READ hideSystemProcesses WRITE setHideSystemProcesses NOTIFY settingsChanged)
    Q_PROPERTY(int detailMode READ detailMode WRITE setDetailMode NOTIFY detailModeChanged)
    Q_PROPERTY(QString selectedKey READ selectedKey NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap metrics READ metrics NOTIFY sampleChanged)
    Q_PROPERTY(QVariantMap series READ series NOTIFY seriesChanged)
    Q_PROPERTY(QVariantMap hardware READ hardware NOTIFY hardwareChanged)
    Q_PROPERTY(QVariantMap details READ details NOTIFY detailsChanged)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList rules READ rules NOTIFY rulesChanged)
    Q_PROPERTY(QVariantList services READ services NOTIFY servicesChanged)
    Q_PROPERTY(QVariantList startupItems READ startupItems NOTIFY startupChanged)
    Q_PROPERTY(QVariantList connections READ connections NOTIFY connectionsChanged)
    Q_PROPERTY(bool hideSystemConnections READ hideSystemConnections WRITE setHideSystemConnections NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList fileUsers READ fileUsers NOTIFY fileUsersChanged)
    Q_PROPERTY(QString fileUsagePath READ fileUsagePath NOTIFY fileUsersChanged)
    Q_PROPERTY(QString fileUsageStatus READ fileUsageStatus NOTIFY fileUsersChanged)
    Q_PROPERTY(QVariantMap historyData READ historyData NOTIFY historyChanged)
    Q_PROPERTY(QVariantList historyTop READ historyTop NOTIFY historyTopChanged)
    Q_PROPERTY(qint64 historyBytes READ historyBytes NOTIFY historyBytesChanged)
    Q_PROPERTY(QString performanceDevice READ performanceDevice WRITE setPerformanceDevice NOTIFY performanceDeviceChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(int processTotal READ processTotal NOTIFY sampleChanged)
    Q_PROPERTY(int processHidden READ processHidden NOTIFY sampleChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool isRoot READ isRoot CONSTANT)
    Q_PROPERTY(QString permissionLabel READ permissionLabel NOTIFY sampleChanged)
    Q_PROPERTY(QString hostname READ hostname CONSTANT)

public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;

    ProcessModel *processModel() { return &m_model; }
    int page() const { return m_page; }
    void setPage(int page);
    QString search() const { return m_search; }
    void setSearch(const QString &search);
    QString viewMode() const { return m_viewMode; }
    void setViewMode(const QString &mode);
    QString sortColumn() const { return m_sortColumn; }
    bool sortDescending() const { return m_sortDescending; }
    bool sortPaused() const { return m_sortPaused; }
    void setSortPaused(bool paused);
    bool hideSystemProcesses() const { return m_hideSystem; }
    void setHideSystemProcesses(bool hide);
    int detailMode() const { return m_detailMode; }
    void setDetailMode(int mode);
    QString selectedKey() const { return m_selectedKey; }
    QVariantMap metrics() const { return m_metrics; }
    QVariantMap series() const { return m_seriesMap; }
    QVariantMap hardware() const { return m_hardware; }
    QVariantMap details() const { return m_details; }
    QVariantMap settings() const;
    QVariantList rules() const { return m_rules; }
    QVariantList services() const { return m_services; }
    QVariantList startupItems() const { return m_startupItems; }
    QVariantList connections() const { return m_connections; }
    bool hideSystemConnections() const { return m_hideSystemConnections; }
    void setHideSystemConnections(bool hide);
    QVariantList fileUsers() const { return m_fileUsers; }
    QString fileUsagePath() const { return m_fileUsagePath; }
    QString fileUsageStatus() const { return m_fileUsageStatus; }
    QVariantMap historyData() const { return m_historyData; }
    QVariantList historyTop() const { return m_historyTop; }
    qint64 historyBytes() const { return m_historyBytes; }
    QString performanceDevice() const { return m_performanceDevice; }
    void setPerformanceDevice(const QString &device);
    bool paused() const { return m_paused; }
    void setPaused(bool paused);
    int processTotal() const { return m_processTotal; }
    int processHidden() const { return m_processHidden; }
    QString version() const;
    bool isRoot() const;
    QString permissionLabel() const;
    QString hostname() const;

    Q_INVOKABLE void refreshNow();
    Q_INVOKABLE void selectKey(const QString &key);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void activateKey(const QString &key);
    Q_INVOKABLE void toggleRow(const QString &key);
    Q_INVOKABLE void sortBy(const QString &column);
    Q_INVOKABLE void killKey(const QString &key, bool tree, bool force);
    Q_INVOKABLE void setPriorityKey(const QString &key, int nice);
    Q_INVOKABLE void toggleEfficiencyKey(const QString &key);
    Q_INVOKABLE void toggleSuspendKey(const QString &key);
    Q_INVOKABLE void addRuleForKey(const QString &key);
    Q_INVOKABLE void removeRule(int index);
    Q_INVOKABLE void openLocationForKey(const QString &key);
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void runCommand(const QString &command, bool elevated);
    Q_INVOKABLE void refreshServices();
    Q_INVOKABLE void serviceAction(const QString &unit, const QString &action);
    Q_INVOKABLE void refreshStartup();
    Q_INVOKABLE void toggleStartup(const QString &path);
    Q_INVOKABLE void refreshConnections();
    Q_INVOKABLE void disconnectSocket(const QString &protocol, const QString &localAddress, int localPort,
                                      const QString &peerAddress, int peerPort);
    Q_INVOKABLE void findFileUsers(const QString &path);
    Q_INVOKABLE void choosePath(bool directory);
    Q_INVOKABLE void loadHistory(const QString &range);
    Q_INVOKABLE void selectHistoryTime(qint64 timestamp);
    Q_INVOKABLE void clearHistorySelection();
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void saveSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE void setStartAtLogin(bool enabled);

signals:
    void pageChanged();
    void searchChanged();
    void viewModeChanged();
    void sortChanged();
    void sortPausedChanged();
    void detailModeChanged();
    void selectionChanged();
    void sampleChanged();
    void seriesChanged();
    void hardwareChanged();
    void detailsChanged();
    void settingsChanged();
    void rulesChanged();
    void servicesChanged();
    void startupChanged();
    void connectionsChanged();
    void fileUsersChanged();
    void historyChanged();
    void historyTopChanged();
    void historyBytesChanged();
    void performanceDeviceChanged();
    void pausedChanged();
    void toast(const QString &text, bool error);
    void toggleRequested();

private:
    struct ProcessEntry {
        int pid = 0;
        int ppid = 0;
        qint64 starttime = 0;
        QString comm;
        QString exe;
        QString cmdline;
        QString desktopName;
        QString user;
        uid_t uid = 0;
        char state = '?';
        int threads = 0;
        int nice = 0;
        qint64 rssBytes = 0;
        qint64 cpuTicks = 0;
        qint64 ioRead = 0;
        qint64 ioWrite = 0;
        double cpu = 0;
        double diskRead = 0;
        double diskWrite = 0;
        int category = 1;
        bool suspended = false;
        bool efficiency = false;
    };

    struct Meta {
        qint64 starttime = 0;
        QString exe;
        QString cmdline;
        QString desktopName;
        QString user;
        uid_t uid = 0;
    };

    void loadSettings();
    void sample();
    void rebuildRows(bool reorder);
    void rebuildDetails();
    void refreshWindowList();
    void loadMeta(int pid, ProcessEntry &entry);
    void classify(ProcessEntry &entry, const QHash<int, ProcessEntry> &all);
    QString appKey(const ProcessEntry &entry) const;
    QString appName(const ProcessEntry &entry) const;
    QString processName(const ProcessEntry &entry) const;
    QStringList matchingPidsForApp(const QString &key) const;
    QVector<int> pidsForKey(const QString &key) const;
    void killPids(const QVector<int> &pids, bool tree, bool force);
    void applyEfficiency(const QVector<int> &pids, bool enabled);
    void saveRules();
    void loadRules();
    void applyRule(ProcessEntry &entry);
    void appendSeries();
    void buildHardware();
    void refreshHardwareVolumes();
    void loadHistoryFromStore(const QString &range);
    void notify(const QString &text, bool error = false);
    QStringList windowDescendantPids() const;
    qint64 bootTimeSeconds() const;

    QVector<QVariantMap> buildApplicationRows(const QVector<const ProcessEntry *> &entries, bool groupByCategory);
    QVector<QVariantMap> buildListRows(const QVector<const ProcessEntry *> &entries, bool groupByCategory);
    QVector<QVariantMap> buildTreeRows(const QVector<const ProcessEntry *> &entries);
    bool rowLess(const QVariantMap &a, const QVariantMap &b) const;
    bool entryLess(const ProcessEntry &a, const ProcessEntry &b) const;
    QVariantMap rowForProcess(const ProcessEntry &entry, int depth = 0, int kind = ProcessModel::ProcessRow) const;
    QVariantMap categoryRow(int category, const QVector<const ProcessEntry *> &entries,
                            int countOverride = -1) const;
    QVariantMap makeAppRow(const QString &key, const QVector<const ProcessEntry *> &members) const;

    ProcessModel m_model;
    QHash<int, ProcessEntry> m_processes;
    QHash<int, Meta> m_meta;
    QSet<int> m_efficiency;
    QHash<int, int> m_restoreNice;
    QSet<int> m_ruleApplied;
    QSet<int> m_windowPids;
    QHash<int, QString> m_windowClasses;

    QVector<qint64> m_cpuTicks;
    QVector<qint64> m_cpuIdle;
    QVector<double> m_coreUsage;
    QVector<double> m_coreFreq;
    QHash<int, QVector<double>> m_processCpuSeries;
    QHash<int, QVector<double>> m_processMemSeries;
    QHash<QString, QVector<double>> m_appCpuSeries;
    QHash<QString, QVector<double>> m_appMemSeries;
    QVector<double> m_cpuSeries;
    QVector<QVector<double>> m_perCoreSeries;
    QVector<double> m_memSeries;
    QVector<double> m_diskReadSeries;
    QVector<double> m_diskWriteSeries;
    QVector<double> m_netRxSeries;
    QVector<double> m_netTxSeries;
    QVector<double> m_gpuSeries;

    QHash<QString, QVector<qint64>> m_diskPrevious;
    QHash<QString, QVector<qint64>> m_netPrevious;
    QHash<QString, QString> m_diskModels;
    QHash<QString, qint64> m_diskSizes;
    QHash<QString, QStringList> m_netAddresses;
    QHash<QString, int> m_netSpeeds;
    QHash<QString, QString> m_gpuTempPaths;
    QStringList m_gpuCards;
    QStringList m_diskNames;
    QString m_rootDisk;
    qint64 m_rootUsed = 0;
    qint64 m_rootTotal = 0;
    qint64 m_bootSeconds = 0;
    QString m_cpuModel;
    QString m_coolingTempPath;
    QString m_cpuPowerPath;
    QString m_gpuTempPath;
    int m_coreCount = 1;
    qint64 m_lastMetaPruneMs = 0;

    QVariantMap m_metrics;
    QVariantMap m_seriesMap;
    QVariantMap m_hardware;
    QVariantMap m_details;
    QVariantMap m_historyData;
    QVariantList m_historyTop;
    QVariantList m_rules;
    QVariantList m_services;
    QVariantList m_startupItems;
    QVariantList m_connections;
    QVariantList m_fileUsers;
    QString m_fileUsagePath;
    QString m_fileUsageStatus;

    QSet<QString> m_expandedApps;
    QSet<int> m_expandedPids;
    QSet<int> m_collapsedCategories;

    QString m_pageSearch;
    QString m_search;
    QString m_viewMode = QStringLiteral("applications");
    QString m_sortColumn = QStringLiteral("name");
    bool m_sortDescending = false;
    bool m_sortPaused = false;
    bool m_paused = false;
    bool m_hideSystem = false;
    bool m_hideSystemConnections = false;
    int m_detailMode = 0;
    QString m_selectedKey;
    int m_page = 0;
    QString m_performanceDevice = QStringLiteral("cpu");

    int m_processTotal = 0;
    int m_processHidden = 0;
    double m_cpuUsage = 0;

    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_lastSampleMs = 0;
    qint64 m_lastHistoryMs = 0;
    qint64 m_lastWindowRefreshMs = 0;
    qint64 m_lastHardwareRefreshMs = 0;
    qint64 m_lastPruneMs = 0;
    int m_refreshMs = 1000;
    bool m_recording = true;
    QString m_overviewMode = QStringLiteral("auto");
    bool m_confirmKill = true;
    bool m_networkBits = false;
    bool m_startAtLogin = false;
    int m_historyPoints = 90;
    qint64 m_historyBytes = 0;
    QString m_historyRange = QStringLiteral("1h");

    HistoryStore m_history;
    PortalFilePicker *m_picker = nullptr;
    qint64 m_pageSelectionTime = 0;
};
