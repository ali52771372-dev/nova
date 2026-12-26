// Xwm.h - standalone X window manager for the compositor's rootless Xwayland.
//
// The compositor already spawns a rootless Xwayland (see XWaylandManager) and
// publishes DISPLAY=:N to launched X11 clients. What was missing — and is the
// reason X11 apps never appeared — is the X *window manager* half: a process
// that owns SubstructureRedirect on the X root, tracks each top-level window,
// reads its pixels and forwards pointer/keyboard input so it is actually
// visible and usable inside the shell.
//
// This class is that XWM. It runs its xcb event loop on the GUI thread:
// a QSocketNotifier on the xcb connection fd drives event handling, and a
// QTimer periodically pulls the focused window's pixels with xcb_get_image
// (a fast local-socket round-trip; one small window per tick, ~15 fps). All
// xcb access is therefore from a single thread, and the model + frameReady
// signal live on the GUI thread, so QML reads are safe with no cross-thread
// marshalling. Q_INVOKABLE management/input calls execute inline on the GUI
// thread.
//
// All libxcb usage is confined to Xwm.cpp and guarded by CASPIAN_HAVE_XCB (set by
// CMake when libxcb is found). This header is xcb-free so the rest of the
// shell builds even on systems without xcb development headers — in which case
// start() simply returns false and X11 stays disabled, and everything else
// (Wayland apps, task switcher, RAM manager) keeps working.
#pragma once

#include <QAbstractListModel>
#include <QImage>
#include <QObject>
#include <QString>
#include <QVector>
#include <QtQuick/QQuickImageProvider>

struct XcbState;   // opaque; defined in Xwm.cpp, xcb-dependent

struct XWindow {
    quint32 id = 0;
    QString title;        // _NET_WM_NAME / WM_NAME
    QString appId;        // WM_CLASS res_class  (e.g. "XTerm")
    QString instance;     // WM_CLASS res_name
    qint64  pid = 0;      // _NET_WM_PID
    int x = 0, y = 0, w = 1, h = 1;
    bool fullscreen = false;
    bool minimized = false;
    bool dialog = false;  // WM_TRANSIENT_FOR or _NET_WM_WINDOW_TYPE_DIALOG
    bool overrideRedirect = false;
    QImage icon;          // first _NET_WM_ICON
};

class XWindowListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    explicit XWindowListModel(QObject *parent = nullptr);

    enum Roles {
        WinIdRole = Qt::UserRole + 1,
        TitleRole,
        AppIdRole,
        PidRole,
        XRole, YRole, WidthRole, HeightRole,
        FullscreenRole,
        MinimizedRole,
        DialogRole,
        FocusedRole,
        IconUrlRole
    };
    Q_ENUM(Roles)

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setList(const QVector<XWindow> &wins, quint32 focused);
    quint32 focusedWin() const { return m_focused; }
    const QVector<XWindow> &windows() const { return m_wins; }
    // Convenience for QML: the whole tracked set as a list of maps (winId,
    // title, appId, pid, geometry, fullscreen/minimized/dialog/focused).
    Q_INVOKABLE QVariantList toVariantList() const;

private:
    QVector<XWindow> m_wins;
    quint32 m_focused = 0;
};

class Xwm : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    explicit Xwm(QObject *parent = nullptr);
    ~Xwm();

    // `display` is the X display string, e.g. ":2". Opens the connection,
    // becomes the WM on the root window of that display's default screen, and
    // sets up the GUI-thread QSocketNotifier + frame QTimer. Returns false if
    // xcb is unavailable, the connection fails, or another WM owns the root.
    bool start(const QString &display);
    void stop();

    bool running() const { return m_running; }

    // ---- window management (GUI thread -> worker via queued connection) ----
    Q_INVOKABLE void focusWindow(quint32 wnd);
    Q_INVOKABLE void closeWindow(quint32 wnd);
    Q_INVOKABLE void minimizeWindow(quint32 wnd);
    Q_INVOKABLE void toggleFullscreen(quint32 wnd);
    Q_INVOKABLE void moveWindow(quint32 wnd, int x, int y);
    Q_INVOKABLE void resizeWindow(quint32 wnd, int w, int h);
    Q_INVOKABLE void raiseWindow(quint32 wnd);

    // ---- input forwarding (window-local coordinates) ----
    // state: bitmask of currently-held X buttons (Button1Mask=256, etc.);
    // button: 1=left 2=middle 3=right 4=wheel-up 5=wheel-down (0 for pure motion)
    Q_INVOKABLE void sendPointer(quint32 wnd, int x, int y, int state, int button);
    // qtKey: a Qt::Key value; mapped to an X keycode via the server keymap.
    Q_INVOKABLE void sendKey(quint32 wnd, int qtKey, bool pressed);

signals:
    void runningChanged();
    // Emitted on the GUI thread. XSurfaceItem filters by window id and repaints.
    void frameReady(quint32 wnd, const QImage &frame);
    // Emitted whenever the tracked window set or any tracked window's
    // title/icon/geometry/state changes. The model (owned by XWaylandManager,
    // also GUI thread) connects to this and rebuilds its list.
    void windowsChanged(const QVector<XWindow> &wins, quint32 focused);

private:
    // All run on the GUI thread:
    void scanExisting();           // adopt top-levels that pre-existed start()
    void onXcbReadable();
    void pullFrames();
    void flushModel();

    XcbState *m_x = nullptr;            // opaque xcb state (nullptr if no xcb)
    bool m_running = false;
};

// XWindow is carried across threads by the windowsChanged signal.
Q_DECLARE_METATYPE(XWindow)

// Serves each X11 window's _NET_WM_ICON (already decoded into the model) to
// QML as image://xicon/<winId>. Registered in main.cpp.
class XIconProvider : public QQuickImageProvider
{
public:
    explicit XIconProvider(XWindowListModel *model);
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    XWindowListModel *m_model;
};

