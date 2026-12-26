// caspiand.cpp - shared CASPIAN system daemon (Phase 2: shared runtime / services).
//
// A single long-lived session daemon that owns the reading of /proc and /sys
// system state, exposing it over D-Bus at org.caspian.State. The shell's
// LiveTileService, TopBar, the SystemControl refresh cascade, and the Monitor
// app each re-read /proc today (3+ independent polling loops per shell
// instance); they should call this daemon instead. This file is the daemon's
// skeleton: real procfs reads (via the same Qt-free LifecycleCore the shell
// uses), cached for a short window, exposed via a typed D-Bus adaptor.
//
// Bus: org.caspian.State  /  Path: /org/caspian/State
//   GetMemInfo()     -> (total,available,reclaimable,swapFree) KB
//   GetCpuPercent()  -> int 0..100
//   GetBattery()     -> (available, percent)
//   GetProcessList() -> array of (pid, name, rssKb, state, oomScore)
//   pressure         -> property "none"|"warn"|"critical"
//
// Build: see CMakeLists.txt target `caspiand` (links Qt6::Core + Qt6::DBus).
// Run:   `caspiand` (systemd user unit caspiand.service, or D-Bus activated).
#include <QCoreApplication>
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusVariant>
#include <QDateTime>
#include <QDir>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <algorithm>
#include <dirent.h>
#include <thread>

#include "core/lifecycle/LifecycleCore.h"

using namespace caspian::lifecycle;

// Adaptor: org.caspian.State
class StateAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.caspian.State")
    Q_PROPERTY(QString pressure READ pressure NOTIFY pressureChanged)
public:
    explicit StateAdaptor(QObject *parent) : QDBusAbstractAdaptor(parent) {}

    QString pressure() const { return m_pressure; }

public slots:
    // Returns {total, available, reclaimable, swapFree} in KB.
    QVariantMap GetMemInfo()
    {
        ProcFs::MemInfo m = snapshot();
        QVariantMap out;
        out[QStringLiteral("total")] = QVariant::fromValue<qint64>(ProcFs::totalKb(m));
        out[QStringLiteral("available")] = QVariant::fromValue<qint64>(ProcFs::availableKb(m));
        out[QStringLiteral("reclaimable")] = QVariant::fromValue<qint64>(ProcFs::reclaimableKb(m));
        out[QStringLiteral("swapFree")] = QVariant::fromValue<qint64>(m.swapFreeKb);
        return out;
    }

    int GetCpuPercent() { return m_cpu; }

    QVariantMap GetBattery()
    {
        QVariantMap out;
        out[QStringLiteral("available")] = m_batteryAvailable;
        out[QStringLiteral("percent")] = m_batteryPercent;
        return out;
    }

    // Top-N processes by RSS for the Monitor/process manager.
    QVariantList GetProcessList(int maxN)
    {
        QVariantList out;
        QDir proc(QStringLiteral("/proc"));
        // Collect (pid, name, rss) then sort by rss desc.
        struct P { int pid; QString name; long rss; };
        QList<P> all;
        const QStringList entries = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &e : entries) {
            bool ok = false;
            int pid = e.toInt(&ok);
            if (!ok) continue;
            ProcFs::PidStat s = ProcFs::readPidStat(pid);
            if (!s.valid || s.rssKb < 1024) continue;
            all.append({pid, QString::fromStdString(s.name), s.rssKb});
        }
        std::sort(all.begin(), all.end(), [](const P &a, const P &b){ return a.rss > b.rss; });
        const int n = qMin(maxN > 0 ? maxN : 25, all.size());
        for (int i = 0; i < n; ++i) {
            QVariantMap p;
            p[QStringLiteral("pid")] = all[i].pid;
            p[QStringLiteral("name")] = all[i].name;
            p[QStringLiteral("rssKb")] = QVariant::fromValue<qint64>(all[i].rss);
            out.append(p);
        }
        return out;
    }

signals:
    void pressureChanged(const QString &level);

private:
    ProcFs::MemInfo snapshot()
    {
        auto now = QDateTime::currentMSecsSinceEpoch();
        if (m_cacheValid && now - m_cacheMs < 500)   // 500 ms cache
            return m_cached;
        m_cached = ProcFs::readMemInfo();
        m_cacheMs = now;
        m_cacheValid = true;
        recomputePressure();
        return m_cached;
    }
    void recomputePressure()
    {
        MemoryPolicy pol;
        pol.setBands(20, 8, 25);
        MemoryPolicy::Pressure p = pol.classify(m_cached);
        QString s = (p == MemoryPolicy::Pressure::Critical) ? QStringLiteral("critical")
                   : (p == MemoryPolicy::Pressure::Warn) ? QStringLiteral("warn")
                   : QStringLiteral("none");
        if (s != m_pressure) {
            m_pressure = s;
            // Emit directly (this runs on the D-Bus call thread which is the
            // main thread for a Type=dbus single-threaded daemon; Qt relays
            // the NOTIFY signal to D-Bus property-change notifications).
            emit pressureChanged(s);
        }
    }

    ProcFs::MemInfo m_cached;
    qint64 m_cacheMs = 0;
    bool m_cacheValid = false;
    QString m_pressure = QStringLiteral("none");
    int m_cpu = 0;
    bool m_batteryAvailable = false;
    int m_batteryPercent = -1;
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("caspiand"));

    auto *obj = new QObject(&app);
    new StateAdaptor(obj);

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject(QStringLiteral("/org/caspian/State"), obj)) {
        qWarning("caspiand: cannot register /org/caspian/State");
        return 1;
    }
    if (!bus.registerService(QStringLiteral("org.caspian.State"))) {
        qWarning("caspiand: cannot acquire org.caspian.State (another instance running?)");
        return 1;
    }
    qInfo("caspiand: org.caspian.State ready on the session bus");
    return app.exec();
}

#include "caspiand.moc"
