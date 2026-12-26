// AppLifecycle.cpp — see header for design.
#include "AppLifecycle.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSocketNotifier>
#include <QVariantMap>
#include <QDebug>

using namespace caspian::lifecycle;

namespace {
// Total RAM in MB (0 when /proc/meminfo is unreadable).
qint64 QGuiApplication_totalMb()
{
    const ProcFs::MemInfo m = ProcFs::readMemInfo();
    if (!m.valid)
        return 0;
    return ProcFs::totalKb(m) / 1024;
}
} // namespace

AppLifecycle::AppLifecycle(QObject *parent)
    : QObject(parent)
{
    // Defaults tuned for a 512 MB target (20% warn / 8% critical / 25% safe band).
    m_policy.setBands(20, 8, 25);
    m_leaks.setThresholds(4.0, 40.0);     // 240 KB/min slow, 2.4 MB/min fast
    m_leaks.setWindow(4, 60);             // need 4 samples within a 60s window
    const ProcFs::MemInfo boot = ProcFs::readMemInfo();
    m_totalKb = ProcFs::totalKb(boot);
    m_availKb = ProcFs::availableKb(boot);
    m_manageTimer.setInterval(1500);
    connect(&m_manageTimer, &QTimer::timeout, this, &AppLifecycle::onManageTick);
    applyDeviceProfile();
}

void AppLifecycle::init() {
    if (m_initialised)
        return;                    // main.cpp and Main.qml both call init()
    m_initialised = true;
    // Install the SIGCHLD self-pipe reaper and wire its read end to the Qt
    // event loop so exited children are reaped the instant they die (no
    // zombies, no waiting for the 1.5 s manage tick).
    m_registry.installReaper();
    const int fd = m_registry.reapPipeFd();
    if (fd >= 0) {
        m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated, this, &AppLifecycle::onPipeReady);
        m_notifier->setEnabled(true);
    }
    m_totalKb = ProcFs::totalKb(ProcFs::readMemInfo());
    m_availKb = ProcFs::availableKb(ProcFs::readMemInfo());
    applyDeviceProfile();
    m_manageTimer.start();
    emit memoryTick();
    emit appsChanged();
}

void AppLifecycle::registerApp(const QString &appId, qint64 pid,
                               bool neverFreeze, bool neverKill) {
    AppPriority p = AppPriority::Foreground;  // newly launched -> foreground
    m_registry.registerApp(appId.toStdString(), static_cast<pid_t>(pid), p);
    if (neverFreeze) m_registry.setNeverFreeze(appId.toStdString(), true);
    if (neverKill)   m_registry.setNeverKill(appId.toStdString(), true);
    m_registry.setRss(appId.toStdString(),
                      ProcFs::readPidStat(static_cast<pid_t>(pid)).rssKb);
    emit appsChanged();
}

void AppLifecycle::unregisterApp(const QString &appId) {
    m_registry.unregisterApp(appId.toStdString());
    m_leaks.forget(static_cast<pid_t>(0));  // no-op safety
    emit appsChanged();
}

void AppLifecycle::setForeground(const QString &appId) {
    m_registry.setForeground(appId.toStdString());
    emit appsChanged();
}

void AppLifecycle::setBackground(const QString &appId) {
    m_registry.setBackground(appId.toStdString(), AppPriority::BackgroundNormal);
    emit appsChanged();
}

bool AppLifecycle::freeze(const QString &appId) {
    bool ok = m_registry.freeze(appId.toStdString(), true);
    if (ok) emit actionLogged(QStringLiteral("freeze %1").arg(appId));
    emit appsChanged();
    return ok;
}

bool AppLifecycle::thaw(const QString &appId) {
    bool ok = m_registry.freeze(appId.toStdString(), false);
    if (ok) emit actionLogged(QStringLiteral("thaw %1").arg(appId));
    emit appsChanged();
    return ok;
}

bool AppLifecycle::kill(const QString &appId, bool polite) {
    emit actionLogged(QStringLiteral("kill %1 (polite=%2)").arg(appId).arg(polite));
    bool ok = m_registry.kill(appId.toStdString(), polite);
    // Reap immediately so the zombie is collected without waiting for the tick.
    m_registry.reap();
    return ok;
}

void AppLifecycle::applyDeviceProfile() {
    const MemoryProfile p = profileForTotalMb(QGuiApplication_totalMb());
    m_policy.setBands(p.warnPct, p.criticalPct, p.safePct);
    m_freezeDelayMs = p.freezeDelayMs;
    m_deviceProfile = QString::fromLatin1(p.name);
    emit configChanged();
    emit bandsChanged();
}

int AppLifecycle::backgroundApps() const {
    int n = 0;
    for (const auto &c : m_registry.candidates())
        if (c.priority != AppPriority::Foreground)
            ++n;
    return n;
}

int AppLifecycle::freeBackgroundApps() {
    int freed = 0;
    auto cands = m_registry.candidates();
    std::sort(cands.begin(), cands.end(), [](const auto &a, const auto &b) {
        if (a.priority != b.priority)
            return static_cast<int>(a.priority) > static_cast<int>(b.priority);
        return a.lastActiveMs < b.lastActiveMs;
    });
    for (const auto &c : cands) {
        if (c.priority == AppPriority::Foreground || c.neverKill)
            continue;
        if (m_registry.kill(c.appId, /*polite=*/true)) {
            ++freed;
            emit actionLogged(QStringLiteral("free %1 (rss=%2 KB)")
                              .arg(QString::fromStdString(c.appId))
                              .arg(c.rssKb));
        }
    }
    m_registry.reap();
    const ProcFs::MemInfo m = ProcFs::readMemInfo();
    m_availKb = ProcFs::availableKb(m);
    emit memoryTick();
    emit appsChanged();
    return freed;
}

bool AppLifecycle::trimCaches() {
    const bool ok = ProcFs::dropCaches(1);
    emit actionLogged(ok ? QStringLiteral("trim caches") :
                           QStringLiteral("trim caches needs root"));
    const ProcFs::MemInfo m = ProcFs::readMemInfo();
    m_availKb = ProcFs::availableKb(m);
    emit memoryTick();
    return ok;
}

bool AppLifecycle::dropCaches(int level) {
    bool ok = ProcFs::dropCaches(level);
    if (ok) emit actionLogged(QStringLiteral("drop_caches level=%1").arg(level));
    return ok;
}

void AppLifecycle::sampleAllRss() {
    // Walk registered apps and refresh RSS for policy decisions + leak detection.
    auto cands = m_registry.candidates();
    int64_t t = nowMs();
    for (const auto &c : cands) {
        ProcFs::PidStat s = ProcFs::readPidStat(c.pid);
        if (!s.valid) continue;
        m_registry.setRss(c.appId, s.rssKb);
        m_leaks.sample(c.pid, t, s.rssKb);
        auto v = m_leaks.classify(c.pid);
        if (v.cls != LeakClass::Stable && v.samples >= 4) {
            emit leakDetected(QString::fromStdString(c.appId), c.pid, v.slopeKbPerSec,
                              QString::fromLatin1(leakClassName(v.cls)));
        }
    }
}

void AppLifecycle::onManageTick() {
    // 1. Reap any exited children (collected via SIGCHLD self-pipe).
    m_registry.reap();

    // 2. Refresh memory snapshot and RSS per app.
    ProcFs::MemInfo m = ProcFs::readMemInfo();
    m_availKb = ProcFs::availableKb(m);
    sampleAllRss();

    // 3. Classify pressure and act per policy.
    MemoryPolicy::Pressure p = m_policy.classify(m);
    Pressure qp = p == MemoryPolicy::Pressure::Critical ? Pressure::Critical
               : p == MemoryPolicy::Pressure::Warn ? Pressure::Warn
               : Pressure::None;
    if (qp != m_pressure) {
        m_pressure = qp;
        emit pressureChanged(pressure());
    }
    emit memoryTick();

    if (qp != Pressure::None) {
        QVariantMap report = manage();
        if (!report.value(QStringLiteral("actions")).toList().isEmpty())
            ; // already logged via actionLogged
    }
}

QVariantMap AppLifecycle::manage() {
    QVariantMap report;
    QVariantList actions;

    ProcFs::MemInfo m = ProcFs::readMemInfo();
    MemoryPolicy::Pressure p = m_policy.classify(m);

    // Step A: drop caches (cheap, reversible) on any pressure before killing.
    if (p != MemoryPolicy::Pressure::None && m_dropCaches) {
        if (ProcFs::dropCaches(1)) {
            actions.append(QStringLiteral("drop_caches"));
            emit actionLogged(QStringLiteral("drop_caches (pressure=%1%)")
                              .arg(100 - availablePct()));
            m = ProcFs::readMemInfo();
            m_availKb = ProcFs::availableKb(m);
            p = m_policy.classify(m);  // re-classify after drop
        }
    }

    // Step B: freezing is driven by QML's manageApps() (it owns the per-app
    // idle timer and calls AppLifecycle.freeze(appId)), because only QML knows
    // which surface is foreground and the freeze delay. This engine's job is
    // pressure relief: drop caches (Step A) then batch-kill (Step C).

    // Step C: under critical pressure, batch-kill until the safe band is reached.
    if (p == MemoryPolicy::Pressure::Critical) {
        auto cands = m_registry.candidates();
        auto plan = m_policy.killPlan(m, cands);
        for (const auto &v : plan) {
            if (m_registry.kill(v.appId, /*polite=*/false)) {
                actions.append(QString::fromStdString(v.appId));
                emit actionLogged(QStringLiteral("LRU-kill %1 (rss=%2 KB, prio=%3)")
                                  .arg(QString::fromStdString(v.appId))
                                  .arg(v.rssKb)
                                  .arg(QString::fromLatin1(priorityName(v.priority))));
            }
        }
        // Reap the freshly-killed so zombies don't linger.
        m_registry.reap();
        m = ProcFs::readMemInfo();
        m_availKb = ProcFs::availableKb(m);
    }

    report[QStringLiteral("pressure")] = pressure();
    report[QStringLiteral("availableKb")] = QVariant::fromValue(m_availKb);
    report[QStringLiteral("availablePct")] = availablePct();
    report[QStringLiteral("actions")] = actions;
    return report;
}

QVariantList AppLifecycle::runningApps() const {
    QVariantList out;
    for (const auto &c : m_registry.candidates()) {
        QVariantMap o;
        o[QStringLiteral("appId")] = QString::fromStdString(c.appId);
        o[QStringLiteral("pid")] = QVariant::fromValue(static_cast<qint64>(c.pid));
        o[QStringLiteral("priority")] = QString::fromLatin1(priorityName(c.priority));
        o[QStringLiteral("rssKb")] = QVariant::fromValue(static_cast<qint64>(c.rssKb));
        o[QStringLiteral("lastActiveMs")] = QVariant::fromValue(static_cast<qint64>(c.lastActiveMs));
        o[QStringLiteral("neverKill")] = c.neverKill;
        // Phase 6: leak classification for the process manager. slopeKbPerSec
        // is the RSS regression slope; leakClass is stable/leaking-slow/leaking-fast.
        const auto v = m_leaks.classify(c.pid);
        o[QStringLiteral("leakClass")] = QString::fromLatin1(leakClassName(v.cls));
        o[QStringLiteral("leakSlopeKbPerSec")] = v.slopeKbPerSec;
        out.append(o);
    }
    return out;
}

qint64 AppLifecycle::totalMemoryKb() const { return m_totalKb; }
qint64 AppLifecycle::availableMemoryKb() const { return m_availKb; }
int AppLifecycle::availablePct() const {
    if (m_totalKb <= 0) return 0;
    return static_cast<int>((m_availKb * 100) / m_totalKb);
}
QString AppLifecycle::pressure() const {
    switch (m_pressure) {
        case Pressure::Critical: return QStringLiteral("critical");
        case Pressure::Warn:     return QStringLiteral("warn");
        default:                 return QStringLiteral("none");
    }
}

int AppLifecycle::warnPct() const { return m_policy.warnPct(); }
int AppLifecycle::criticalPct() const { return m_policy.criticalPct(); }
int AppLifecycle::safePct() const { return m_policy.safePct(); }
void AppLifecycle::setWarnPct(int v)     { m_policy.setBands(v, criticalPct(), safePct()); emit bandsChanged(); }
void AppLifecycle::setCriticalPct(int v) { m_policy.setBands(warnPct(), v, safePct());     emit bandsChanged(); }
void AppLifecycle::setSafePct(int v)     { m_policy.setBands(warnPct(), criticalPct(), v); emit bandsChanged(); }
void AppLifecycle::setFreezeDelayMs(int v) { m_freezeDelayMs = v; emit configChanged(); }
void AppLifecycle::setDropCachesOnPressure(bool v) { m_dropCaches = v; emit configChanged(); }
void AppLifecycle::setLeakThresholds(double slow, double fast) { m_leaks.setThresholds(slow, fast); }

void AppLifecycle::onPipeReady(int) {
    m_registry.reap();
}
