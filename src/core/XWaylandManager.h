// XWaylandManager.h - compositor-managed Xwayland supervisor + X window manager.
//
// Spawns a rootless, self-terminating Xwayland server and exposes its display
// (":N") as a Q_PROPERTY so Main.qml can publish it to AppLauncher
// (AppLauncher.setXwaylandDisplay(...)). Launched X11 clients then get
// DISPLAY=:N instead of having DISPLAY stripped — the historical "X11 apps
// cannot start" gap.
//
// As soon as the display is up, this also owns and starts the standalone X
// window manager (Xwm — see Xwm.h): it becomes the WM on the Xwayland root,
// tracks top-level windows, reads their pixels and forwards input, and feeds
// a QAbstractListModel (XWindowListModel) so X11 apps appear in the task
// switcher and RAM manager exactly like native Wayland apps. Qt6 Wayland
// Compositor ships no ready-made XWayland QML type, so this standalone xcb
// XWM is the supported path (only libxcb is required; if it is absent at
// build time, Xwm::start() returns false and X11 stays disabled — everything
// else keeps working).
//
// Opt-in: only starts when CASPIAN_XWAYLAND=1 is set, or enable() is called.
#pragma once

#include <QObject>
#include <QString>
#include <QProcess>

#include "Xwm.h"   // Xwm + XWindowListModel must be COMPLETE here, not just
                   // forward-declared: the Q_PROPERTY(Xwm *xwm ...) and
                   // Q_PROPERTY(XWindowListModel *windows ...) below make moc
                   // register those pointer metatypes, which force-completes
                   // them via static_assert(sizeof(...)) inside moc_XWaylandManager.cpp.
                   // Forward decls trip that assert. Xwm.h defines both classes.

class XWaylandManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString displayName READ displayName NOTIFY displayChanged FINAL)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)
    Q_PROPERTY(bool running READ running NOTIFY displayChanged FINAL)
    // The X window manager (spawned once DISPLAY is ready). nullptr until then.
    Q_PROPERTY(Xwm *xwm READ xwm CONSTANT FINAL)
    // Live list of tracked X11 top-level windows (for the task switcher).
    Q_PROPERTY(XWindowListModel *windows READ windows CONSTANT FINAL)
    Q_PROPERTY(bool xwmRunning READ xwmRunning NOTIFY xwmRunningChanged FINAL)

public:
    explicit XWaylandManager(QObject *parent = nullptr);
    ~XWaylandManager();

    QString displayName() const { return m_display; }
    bool running() const { return m_process && m_process->state() != QProcess::NotRunning; }
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);

    Xwm *xwm() const { return m_xwm; }
    XWindowListModel *windows() const { return m_model; }
    bool xwmRunning() const;

    // The compositor's Wayland socket name (e.g. "wayland-0"); passed to
    // Xwayland as WAYLAND_DISPLAY so it connects to THIS compositor.
    Q_INVOKABLE void setSocketName(const QString &name) { m_socketName = name; }

    // Start Xwayland if enabled (env CASPIAN_XWAYLAND=1) and not already running.
    // Safe to call unconditionally; no-op if disabled.
    Q_INVOKABLE void start();

    Q_INVOKABLE void stop();

signals:
    void displayChanged(const QString &display);
    void enabledChanged();
    void xwmRunningChanged();

private slots:
    void onFinished(int exitCode, QProcess::ExitStatus status);

private:
    void startXwm(const QString &display);

    QProcess *m_process = nullptr;
    QString m_display;
    QString m_socketName;
    bool m_enabled = false;
    bool m_retried = false;

    Xwm *m_xwm = nullptr;
    XWindowListModel *m_model = nullptr;
};
