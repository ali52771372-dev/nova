// LiveTileService.cpp - reads only standard Linux procfs/sysfs interfaces.
#include "LiveTileService.h"

#include <QDateTime>
#include <QLocale>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QStorageInfo>

namespace {
QString readText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

QVariantMap tile(const QString &value, const QString &subtitle,
                 const QString &heading, const QString &kind)
{
    return {{QStringLiteral("value"), value},
            {QStringLiteral("subtitle"), subtitle},
            {QStringLiteral("heading"), heading},
            {QStringLiteral("kind"), kind}};
}

// Static regexes: the old code constructed fresh QRegularExpression objects on
// every tileInfo() call (~10-100us compile each, possibly many times/sec).
static const QRegularExpression rxClock(QStringLiteral("clock|calendar|time|alarm"));
static const QRegularExpression rxBattery(QStringLiteral("battery|power|upower"));
static const QRegularExpression rxNet(QStringLiteral("network|wifi|wireless"));
static const QRegularExpression rxSystem(QStringLiteral("system-monitor|systemmonitor|task-manager|computer"));
static const QRegularExpression rxTotal(QStringLiteral("MemTotal:\\s+(\\d+)"));
static const QRegularExpression rxAvail(QStringLiteral("MemAvailable:\\s+(\\d+)"));
}

LiveTileService::LiveTileService(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &LiveTileService::refresh);
    m_timer.setInterval(m_intervalMs);
    refresh();
    if (m_active)
        m_timer.start();
}

void LiveTileService::setActive(bool on)
{
    if (on == m_active)
        return;
    m_active = on;
    if (on) {
        m_timer.setInterval(m_intervalMs);
        m_timer.start();
        refresh();   // immediately refresh on resume so tiles aren't stale
    } else {
        m_timer.stop();
    }
}

void LiveTileService::setSlowInterval(int ms)
{
    m_intervalMs = qBound(1000, ms, 30000);
    if (m_active)
        m_timer.setInterval(m_intervalMs);
}

QString LiveTileService::timeText() const
{
    return QLocale().toString(QTime::currentTime(), QLocale::ShortFormat);
}

QString LiveTileService::dateText() const
{
    return QLocale().toString(QDate::currentDate(), QStringLiteral("ddd, d MMM"));
}

void LiveTileService::readBattery()
{
    const QDir supplies(QStringLiteral("/sys/class/power_supply"));
    bool found = false;
    int percent = -1;
    for (const QString &entry : supplies.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString base = supplies.filePath(entry);
        if (readText(base + QStringLiteral("/type")).compare(QStringLiteral("Battery"), Qt::CaseInsensitive) != 0)
            continue;
        bool ok = false;
        const int value = readText(base + QStringLiteral("/capacity")).toInt(&ok);
        if (ok) {
            percent = qBound(0, value, 100);
            found = true;
            break;
        }
    }
    m_batteryAvailable = found;
    m_batteryPercent = found ? percent : -1;
}

void LiveTileService::readSystem()
{
    // ---- memory (cached for tileInfo() to reuse without re-reading /proc)
    const QString mem = readText(QStringLiteral("/proc/meminfo"));
    const auto tm = rxTotal.match(mem);
    const auto am = rxAvail.match(mem);
    if (tm.hasMatch() && am.hasMatch()) {
        m_memTotalKb = tm.captured(1).toDouble();
        m_memAvailKb = am.captured(1).toDouble();
        const double total = m_memTotalKb;
        const double avail = m_memAvailKb;
        m_memPercent = total > 0 ? qBound(0, qRound((total - avail) * 100.0 / total), 100) : 0;
        m_memText = QStringLiteral("%1 / %2 GiB")
                        .arg((total - avail) / 1048576.0, 0, 'f', 1)
                        .arg(total / 1048576.0, 0, 'f', 1);
    }

    // ---- cpu: usage since the previous refresh (first line of /proc/stat)
    QFile sf(QStringLiteral("/proc/stat"));
    if (sf.open(QIODevice::ReadOnly)) {
        const QStringList f = QString::fromLatin1(sf.readLine()).simplified().split(QLatin1Char(' '));
        if (f.size() >= 9) {
            qint64 tot = 0;
            for (int i = 1; i <= 8; ++i)
                tot += f.at(i).toLongLong();
            const qint64 idle = f.at(4).toLongLong() + f.at(5).toLongLong();
            if (m_prevTotal > 0 && tot > m_prevTotal)
                m_cpuPercent = qBound(0, int(100 - 100 * (idle - m_prevIdle) / (tot - m_prevTotal)), 100);
            m_prevTotal = tot;
            m_prevIdle = idle;
        }
    }

    // ---- storage is NOT read here: QStorageInfo(home) does a statvfs that
    // wakes the storage device every tick (~0.25% steady CPU, defeats low-power
    // states on eMMC/SD). It is read lazily in readStorage(), called only when
    // a disk tile/widget is actually rendered.

    // ---- uptime
    const int up = int(readText(QStringLiteral("/proc/uptime")).split(QLatin1Char(' ')).value(0).toDouble());
    m_uptimeText = up >= 86400
        ? QStringLiteral("%1 d %2 h").arg(up / 86400).arg((up / 3600) % 24)
        : QStringLiteral("%1 h %2 min").arg(up / 3600).arg((up / 60) % 60);

    // ---- hottest thermal zone
    double tmax = 0;
    const QDir thermal(QStringLiteral("/sys/class/thermal"));
    for (const QString &z : thermal.entryList({QStringLiteral("thermal_zone*")}, QDir::Dirs))
        tmax = qMax(tmax, readText(thermal.filePath(z + QStringLiteral("/temp"))).toDouble() / 1000.0);
    m_tempText = tmax > 0 ? QStringLiteral("%1 °C").arg(tmax, 0, 'f', 0) : QString();

    // ---- first interface that is up
    m_netText.clear();
    const QDir net(QStringLiteral("/sys/class/net"));
    for (const QString &iface : net.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (iface == QStringLiteral("lo"))
            continue;
        if (readText(net.filePath(iface + QStringLiteral("/operstate"))) == QStringLiteral("up")) {
            m_netText = iface;
            break;
        }
    }
}

void LiveTileService::readStorage()
{
    const QStorageInfo st(QDir::homePath());
    if (st.bytesTotal() > 0) {
        m_diskPercent = int(100 * (st.bytesTotal() - st.bytesAvailable()) / st.bytesTotal());
        m_diskText = QStringLiteral("%1 GiB free")
                         .arg(st.bytesAvailable() / 1073741824.0, 0, 'f', 1);
    }
}

void LiveTileService::setLiveContent(const QString &appId, const QVariantMap &content)
{
    if (appId.isEmpty())
        return;
    m_liveContent.insert(appId, content);
    emit dataChanged();   // tiles re-query tileInfo() on the next flip/paint
}

QVariantMap LiveTileService::liveContent(const QString &appId) const
{
    return m_liveContent.value(appId);
}

void LiveTileService::clearLiveContent(const QString &appId)
{
    if (m_liveContent.remove(appId) > 0)
        emit dataChanged();
}

static QString quickNotePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + QStringLiteral("/caspian/quicknote.txt");
}

QString LiveTileService::loadQuickNote() const
{
    QFile f(quickNotePath());
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

bool LiveTileService::saveQuickNote(const QString &text) const
{
    QDir().mkpath(QFileInfo(quickNotePath()).absolutePath());
    // Atomic write (QSaveFile commits via rename): a crash or OOM-kill mid-
    // write no longer leaves a truncated/empty quicknote.txt.
    QSaveFile f(quickNotePath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(text.toUtf8());
    return f.commit();
}

// Apps run in their own process, so they publish live content as small JSON
// files in $XDG_RUNTIME_DIR/caspian/live/<appId>.json (tmpfs, no SD wear).
// A file older than a minute belongs to an app that stopped: it is ignored.
void LiveTileService::readLiveDrops()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const QDir dir(base + QStringLiteral("/caspian/live"));
    QSet<QString> seen;
    const QDateTime now = QDateTime::currentDateTime();
    for (const QFileInfo &fi : dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files)) {
        const QString appId = fi.completeBaseName();
        if (fi.lastModified().secsTo(now) > 60) {
            QFile::remove(fi.absoluteFilePath());
            continue;
        }
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        const QString value = o.value(QStringLiteral("value")).toString();
        if (value.isEmpty())
            continue;
        seen.insert(appId);
        m_dropApps.insert(appId);
        m_liveContent.insert(appId, QVariantMap{
            { QStringLiteral("value"), value },
            { QStringLiteral("subtitle"), o.value(QStringLiteral("subtitle")).toString() },
            { QStringLiteral("heading"), o.value(QStringLiteral("heading")).toString() },
            { QStringLiteral("kind"), QStringLiteral("app") } });
    }
    // drop files that went away: the tile returns to its static face
    for (const QString &id : m_dropApps) {
        if (!seen.contains(id)) {
            m_liveContent.remove(id);
            m_dropApps.remove(id);
        }
    }
}

void LiveTileService::refresh()
{
    readBattery();
    readSystem();
    readLiveDrops();
    // Clock and date tiles need a periodic refresh even when battery state
    // has not changed.
    emit dataChanged();
}

QVariantMap LiveTileService::tileInfo(const QString &appId, const QString &name) const
{
    // Phase 4: prefer per-app live content pushed via setLiveContent() (message
    // counts, weather, now-playing, ...) over the built-in system kinds.
    if (!appId.isEmpty()) {
        const auto it = m_liveContent.constFind(appId);
        if (it != m_liveContent.constEnd() && !it.value().isEmpty())
            return it.value();
    }

    const QString key = (appId + QLatin1Char(' ') + name).toLower();

    if (key.contains(rxClock)) {
        if (key.contains(QStringLiteral("calendar"))) {
            const QDate today = QDate::currentDate();
            return tile(QString::number(today.day()),
                        QLocale().toString(today, QStringLiteral("dddd, MMMM yyyy")),
                        QStringLiteral("Calendar"), QStringLiteral("calendar"));
        }
        return tile(timeText(), dateText(), QStringLiteral("Clock"), QStringLiteral("clock"));
    }

    if (key.contains(rxBattery)) {
        if (!m_batteryAvailable)
            return tile(QStringLiteral("—"), QStringLiteral("No battery detected"),
                        QStringLiteral("Power"), QStringLiteral("battery"));
        return tile(QStringLiteral("%1%").arg(m_batteryPercent),
                    QStringLiteral("Battery level"), QStringLiteral("Power"),
                    QStringLiteral("battery"));
    }

    if (key.contains(rxNet)) {
        QString active;
        const QDir net(QStringLiteral("/sys/class/net"));
        for (const QString &iface : net.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (iface == QStringLiteral("lo"))
                continue;
            const QString state = readText(net.filePath(iface + QStringLiteral("/operstate")));
            const QString carrier = readText(net.filePath(iface + QStringLiteral("/carrier")));
            if (state == QStringLiteral("up") || carrier == QStringLiteral("1")) {
                active = iface;
                break;
            }
        }
        return active.isEmpty()
            ? tile(QStringLiteral("Offline"), QStringLiteral("No active connection"),
                   QStringLiteral("Network"), QStringLiteral("network"))
            : tile(QStringLiteral("Online"), active, QStringLiteral("Network"),
                   QStringLiteral("network"));
    }

    if (key.contains(rxSystem)) {
        // Reuse the meminfo cached by readSystem() instead of re-reading
        // /proc/meminfo on every system-tile paint (the old code re-opened the
        // file and re-compiled two regexes per call).
        if (m_memTotalKb > 0) {
            const double total = m_memTotalKb;
            const double available = m_memAvailKb;
            const int used = qBound(0, qRound((total - available) * 100.0 / total), 100);
            const QString detail = QStringLiteral("%1 / %2 GiB used")
                .arg((total - available) / 1048576.0, 0, 'f', 1)
                .arg(total / 1048576.0, 0, 'f', 1);
            // Lazily refresh disk stats only when a system tile is actually
            // rendered (QStorageInfo statvfs is expensive on slow storage).
            const_cast<LiveTileService*>(this)->readStorage();
            return tile(QStringLiteral("%1%").arg(used), detail,
                        QStringLiteral("Memory"), QStringLiteral("system"));
        }
        return tile(QStringLiteral("—"), QStringLiteral("System data unavailable"),
                    QStringLiteral("System"), QStringLiteral("system"));
    }

    return {};
}
