// AppLauncher.h - scans .desktop files and starts apps connected to this
// compositor's Wayland socket.
#pragma once

#include <QTimer>
#include <QFileSystemWatcher>
#include <QObject>
#include <QtQml/QQmlEngine> // QML_ELEMENT macro
#include <QVariantList>

#include "AppLifecycle.h"   // full type: moc needs it for the Q_INVOKABLE
                            // setLifecycle(AppLifecycle*) signature.

class AppLauncher : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Name of the compositor's Wayland socket (usually "wayland-0").
    // Children get WAYLAND_DISPLAY=<socketName> so Qt/GTK apps connect to
    // THIS compositor instead of an outer session.
    Q_PROPERTY(QString socketName READ socketName WRITE setSocketName
               NOTIFY socketNameChanged FINAL)
    // true when this process is the Wayland compositor. Only then are
    // children forced onto our socket; in demo mode they keep the user's
    // normal session environment (otherwise they could not start at all).
    Q_PROPERTY(bool compositorActive READ compositorActive
               WRITE setCompositorActive NOTIFY compositorActiveChanged FINAL)
    Q_PROPERTY(int appCount READ appCount NOTIFY appsChanged FINAL)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged FINAL)

public:
    explicit AppLauncher(QObject *parent = nullptr);

    QString socketName() const { return m_socketName; }
    void setSocketName(const QString &name);
    int appCount() const { return m_apps.size(); }
    bool compositorActive() const { return m_compositorActive; }
    void setCompositorActive(bool on);

    // Wire the smart memory manager. When set, every launched app is registered
    // (pid<->appId, priority, never-freeze/never-kill flags) so the registry —
    // not a discarded startDetached pid — drives freeze/kill, and SIGCHLD is
    // reaped (no zombies). Set from Main.qml after AppLifecycle is constructed.
    Q_INVOKABLE void setLifecycle(AppLifecycle *lc);
    AppLifecycle *lifecycle() const { return m_lifecycle; }

    // XWayland display (":N") published by the compositor-side XWayland manager
    // (Phase 5). When non-empty, launched X11 clients get DISPLAY=<xwaylandDisplay>
    // instead of having DISPLAY stripped.
    Q_INVOKABLE void setXwaylandDisplay(const QString &d);
    QString xwaylandDisplay() const { return m_xwaylandDisplay; }

    // Scans $XDG_DATA_HOME/applications and $XDG_DATA_DIRS/*/applications
    // (defaults: ~/.local/share, /usr/local/share, /usr/share).
    // Later directories in XDG_DATA_DIRS must not override earlier ones per
    // spec; we insert in order and drop duplicates by desktop file id.
    Q_INVOKABLE void rescan();
    // absolute path of an app's live-face QML, or "" if it has none
    Q_INVOKABLE QString liveFileFor(const QString &desktopId) const;
    void applyUpdates(QVariantList &apps) const;
    // Uninstall a Caspian SDK app (desktop id "capp.<id>.desktop").
    Q_INVOKABLE void removeSdkApp(const QString &desktopId);

    // Launches by desktop file id (e.g. "foot.desktop").
    Q_INVOKABLE bool launch(const QString &desktopId);
    // Same, but with software rendering / GPU features off (fixes black windows).
    // The app is remembered and later launched this way automatically.
    Q_INVOKABLE bool launchSafe(const QString &desktopId);
    Q_INVOKABLE bool isSafeApp(const QString &desktopId) const;
    Q_INVOKABLE void forgetSafeApp(const QString &desktopId);
    Q_INVOKABLE bool launchAt(int row);
    // true if an icon file / theme icon exists (lets QML skip the provider
    // and its "Failed to get image" warning for missing icons)
    Q_INVOKABLE bool hasIcon(const QString &name) const;

    // ---- app lifecycle (Caspian style) --------------------------
    // Background apps are frozen (SIGSTOP, no CPU) and, when memory runs
    // low, the least recently used one is killed. All of these act on the
    // process AND its children (browsers, cage + X11 app, ...).
    //
    // These now delegate to the tested lifecycle core (ProcessTree children-
    // first, MemoryPolicy hysteresis, AppRegistry pid tracking + SIGCHLD reap).
    Q_INVOKABLE qint64 availableMemoryKb() const;   // MemAvailable, 0 if unknown
    Q_INVOKABLE qint64 totalMemoryKb() const;       // MemTotal, 0 if unknown
    Q_INVOKABLE void freezeProcess(qint64 pid, bool freeze);
    Q_INVOKABLE void killProcess(qint64 pid);
    // Move a stopped app's memory into compressed swap (see apps/compress).
    Q_INVOKABLE void compressProcess(qint64 pid);
    // apps in $CASPIAN_NOFREEZE are never frozen; apps in $CASPIAN_NOKILL are never
    // killed (separate concerns: a music player must not freeze, a VoIP call
    // must not be killed). Both are checked.
    Q_INVOKABLE bool freezeExempt(const QString &appId) const;
    Q_INVOKABLE bool killExempt(const QString &appId) const;

    // Writes $XDG_RUNTIME_DIR/caspian.env (WAYLAND_DISPLAY=..., DISPLAY=...) so the
    // systemd session wrapper can import it once the socket / XWayland exist.
    Q_INVOKABLE void publishSessionEnv();

    QVariantList apps() const { return m_apps; }   // for AppListModel::setApps

signals:
    void socketNameChanged();
    void compositorActiveChanged();
    void appsChanged();
    void launched(const QString &desktopId, const QString &name);

private:
    QList<qint64> processTree(qint64 pid) const;   // children-first (reverse BFS)
    bool launchImpl(const QString &desktopId, bool forceSafe);
    bool launchRow(int row, bool forceSafe);
    QVariantMap appMap(int row) const;

    // rescans when a .capp app is installed or removed while the shell runs
    QFileSystemWatcher m_appsWatcher;
    QTimer m_rescanTimer;
    QString m_socketName = QStringLiteral("wayland-0");
    bool m_compositorActive = false;
    QVariantList m_apps;  // {appId, name, icon, desktopId, path}
    AppLifecycle *m_lifecycle = nullptr;
    QString m_xwaylandDisplay;
};
