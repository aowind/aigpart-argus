#include "fileusage.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>

namespace {
QString canonical(const QString &path)
{
    QString value = path;
    if (value.endsWith(QLatin1String(" (deleted)")))
        value.chop(10);
    return QFileInfo(value).canonicalFilePath();
}

bool matchesTarget(const QString &candidate, const QString &target, bool directory)
{
    if (candidate.isEmpty())
        return false;
    if (directory)
        return candidate == target || candidate.startsWith(target + QLatin1Char('/'));
    return candidate == target;
}

QString processName(const QString &stat)
{
    const int open = stat.indexOf(QLatin1Char('('));
    const int close = stat.lastIndexOf(QLatin1Char(')'));
    if (open >= 0 && close > open)
        return stat.mid(open + 1, close - open - 1);
    return {};
}

QString userName(uid_t uid)
{
    if (uid == 0)
        return QStringLiteral("root");
    return QString::number(uid);
}
}

QVariantList findFileUsers(const QString &path, int *scannedProcesses)
{
    QVariantList result;
    if (scannedProcesses)
        *scannedProcesses = 0;

    const QFileInfo info(path);
    if (!info.exists())
        return result;
    const QString target = canonical(path);
    if (target.isEmpty())
        return result;
    const bool directory = info.isDir();

    QElapsedTimer clock;
    clock.start();
    const QStringList entries = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    int scanned = 0;

    for (const QString &entry : entries) {
        bool numeric = false;
        const int pid = entry.toInt(&numeric);
        if (!numeric || pid <= 0)
            continue;
        if (clock.elapsed() > 3000)
            break;
        ++scanned;

        const QString procDir = QStringLiteral("/proc/%1").arg(pid);
        QStringList matchedPaths;
        int handles = 0;

        auto consider = [&](const QString &candidate) {
            if (!matchesTarget(canonical(candidate), target, directory))
                return;
            ++handles;
            if (matchedPaths.size() < 3 && !matchedPaths.contains(candidate))
                matchedPaths.append(candidate);
        };

        consider(QFile::symLinkTarget(procDir + QStringLiteral("/exe")));
        consider(QFile::symLinkTarget(procDir + QStringLiteral("/cwd")));

        const QDir fdDir(procDir + QStringLiteral("/fd"));
        const QStringList fds = fdDir.entryList(QDir::Files | QDir::System | QDir::NoDotAndDotDot);
        for (const QString &fd : fds) {
            if (clock.elapsed() > 3000)
                break;
            consider(QFile::symLinkTarget(fdDir.filePath(fd)));
        }

        if (info.isFile()) {
            QFile maps(procDir + QStringLiteral("/maps"));
            if (maps.open(QIODevice::ReadOnly)) {
                const QStringList lines = QString::fromUtf8(maps.read(1 << 20)).split(QLatin1Char('\n'));
                for (const QString &line : lines) {
                    const QString mapped = line.section(QLatin1Char(' '), 5, 5, QString::SectionSkipEmpty);
                    if (mapped.isEmpty())
                        continue;
                    consider(mapped);
                }
            }
        }

        if (handles == 0)
            continue;

        QString name;
        QFile stat(procDir + QStringLiteral("/stat"));
        if (stat.open(QIODevice::ReadOnly))
            name = processName(QString::fromUtf8(stat.read(4096)));
        if (name.isEmpty())
            name = QFileInfo(procDir).fileName();

        QString exe = QFile::symLinkTarget(procDir + QStringLiteral("/exe"));
        uid_t uid = QFileInfo(procDir).ownerId();
        result.append(QVariantMap{{QStringLiteral("pid"), pid},
                                  {QStringLiteral("name"), name},
                                  {QStringLiteral("exe"), exe},
                                  {QStringLiteral("user"), userName(uid)},
                                  {QStringLiteral("handles"), handles},
                                  {QStringLiteral("paths"), matchedPaths.join(QStringLiteral("\n"))}});
    }

    if (scannedProcesses)
        *scannedProcesses = scanned;
    return result;
}
