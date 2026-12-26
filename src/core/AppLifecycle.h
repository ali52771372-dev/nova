// AppLifecycle.h — Qt/QML wrapper over the Qt-free lifecycle core
//
// Exposes the smart memory manager and Caspian app lifecycle model to
// QML (and to AppLauncher / Main.qml). All algorithm logic lives in
// lifecycle::LifecycleCore.h; this class only adapts types, owns the Qt event
// loop integration (QSocketNotifier on the SIGCHLD self-pipe, a periodic
// manage timer), and emits signals that QML binds to.
//
// Integration points (existing architecture preserved):
//   * AppLauncher launches apps via a parented QProcess whose pid is registered
//     here (replaces the startDetached-then-discard-pid anti-pattern).
//   * Main.qml calls manage() on a timer instead of hand-rolling freeze/kill,
//     and listens to appExited / leakDetected / memoryPressure signals.
//   * The Monitor app reads memoryModel() instead of re-reading /proc itself.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QHash>
#include <QString>
#include <QTimer>
#include <QSocketNotifier>

#include "lifecycle/LifecycleCore.h"

class AppLifecycle : public QObject {
    Q_OBJECT
    Q_PROPERTY(int warnPct READ warnPct WRITE setWarnPct NOTIFY bandsChanged)
    Q_PROPERTY(int criticalPct READ criticalPct WRITE setCriticalPct NOTIFY bandsChanged)
    Q_PROPERTY(int safePct READ safePct WRITE setSafePct NOTIFY bandsChanged)
    Q_PROPERTY(qint64 totalMemoryKb READ totalMemoryKb CONSTANT)
    Q_PROPERTY(qint64 availableMemoryKb READ availableMemoryKb NOTIFY memoryTick)
    Q_PROPERTY(int availablePct READ availablePct NOTIFY memoryTick)
    Q_PROPERTY(QString pressure READ pressure NOTIFY memoryTick)
    Q_PROPERTY(QVariantList runningApps READ runningApps NOTIFY appsChanged)
    Q_PROPERTY(int freezeDelayMs READ freezeDelayMs WRITE setFreezeDelayMs NOTIFY configChanged)
    Q_PROPERTY(bool dropCachesOnPressure READ dropCachesOnPressure WRITE setDropCachesOnPressure NOTIFY configChanged)
    // Human-readable device profile the bands were tuned for ("2 GB phone", ...)
    Q_PROPERTY(QString deviceProfile READ deviceProfile NOTIFY configChanged)
    Q_PROPERTY(int backgroundApps READ backgroundApps NOTIFY appsChanged)

public:
    // Pressure reported to QML as a string: "none" | "warn" | "critical"
    enum class Pressure { None, Warn, Critical };

    explicit AppLifecycle(QObject *parent = nullptr);

    // Called once at startup (from main.cpp) after the QGuiApplication exists,
    // so the QSocketNotifier can attach to the Qt event loop.
    Q_INVOKABLE void init();

    // ---- Registration (called by AppLauncher) ----
    // Register a freshly-launched app. appId is the .desktop id; pid is the
    // child process pid; neverKill/neverFreeze honor CASPIAN_NOFREEZE-style lists.
    Q_INVOKABLE void registerApp(const QString &appId, qint64 pid,
                                 bool neverFreeze = false, bool neverKill = false);
    Q_INVOKABLE void unregisterApp(const QString &appId);

    // ---- Foreground / background transitions (called by Main.qml) ----
    Q_INVOKABLE void setForeground(const QString &appId);
    Q_INVOKABLE void setBackground(const QString &appId);

    // ---- Device profile / user-requested memory actions ----
    // Picks warn/critical/safe bands and the freeze delay for the RAM this
    // device actually has. Called from init(); also exposed so the tests and
    // Settings can re-apply it.
    Q_INVOKABLE void applyDeviceProfile();
    // Close every background app (never the foreground, never an exempt one).
    // Returns how many were closed. This is the Settings "free memory" button:
    // the same LRU order the pressure policy uses, but on demand.
    Q_INVOKABLE int freeBackgroundApps();
    // Drop page cache + slab hints without killing anything.
    Q_INVOKABLE bool trimCaches();

    // ---- Lifecycle actions ----
    Q_INVOKABLE bool freeze(const QString &appId);   // SIGSTOP the tree
    Q_INVOKABLE bool thaw(const QString &appId);     // SIGCONT the tree
    Q_INVOKABLE bool kill(const QString &appId, bool polite = true);
    Q_INVOKABLE bool dropCaches(int level = 1);      // 1=pagecache 3=pagecache+slab

    // ---- The core manage() pass: runs the policy engine. Call on a timer. ----
    // Returns a structured report of what it did (for the Monitor / logs).
    Q_INVOKABLE QVariantMap manage();

    // ---- Read-only model for the Process Manager / Monitor ----
    QVariantList runningApps() const;
    qint64 totalMemoryKb() const;
    qint64 availableMemoryKb() const;
    int availablePct() const;
    QString pressure() const;
    QString deviceProfile() const { return m_deviceProfile; }
    int backgroundApps() const;

    // ---- Configuration ----
    int warnPct() const;
    int criticalPct() const;
    int safePct() const;
    void setWarnPct(int v);
    void setCriticalPct(int v);
    void setSafePct(int v);
    int freezeDelayMs() const { return m_freezeDelayMs; }
    void setFreezeDelayMs(int v);
    bool dropCachesOnPressure() const { return m_dropCaches; }
    void setDropCachesOnPressure(bool v);

    // Tune leak detector thresholds (KB/sec growth).
    Q_INVOKABLE void setLeakThresholds(double slowKbPerSec, double fastKbPerSec);

signals:
    void bandsChanged();
    void configChanged();
    void memoryTick();
    void appsChanged();
    // appId, pid, exitCode, crashed
    void appExited(const QString &appId, qint64 pid, int exitCode, bool crashed);
    // appId, pid, slopeKbPerSec, className
    void leakDetected(const QString &appId, qint64 pid, double slopeKbPerSec, const QString &className);
    // "none" | "warn" | "critical"
    void pressureChanged(const QString &level);
    // Human-readable action log line (freeze/kill/drop), for the Monitor feed.
    void actionLogged(const QString &line);

private slots:
    void onManageTick();
    void onPipeReady(int socket);

private:
    void sampleAllRss();
    void emitPressure(Pressure p);

    caspian::lifecycle::AppRegistry  m_registry;
    caspian::lifecycle::LeakDetector m_leaks;
    caspian::lifecycle::MemoryPolicy m_policy;
    QTimer m_manageTimer;
    QSocketNotifier *m_notifier = nullptr;
    qint64 m_totalKb = 0;
    qint64 m_availKb = 0;
    Pressure m_pressure = Pressure::None;
    int m_freezeDelayMs = 4000;
    bool m_dropCaches = true;
    bool m_initialised = false;
    QString m_deviceProfile = QStringLiteral("standard");
};
