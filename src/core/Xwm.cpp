// Xwm.cpp - standalone X window manager. See Xwm.h for the design.
#include "Xwm.h"

#include <QHash>
#include <QImage>
#include <QSocketNotifier>
#include <QTimer>
#include <QVariantMap>
#include <QVector>
#include <QtGlobal>

// ---------------------------------------------------------------------------
// XWindowListModel  (always compiled; xcb-free)
// ---------------------------------------------------------------------------
XWindowListModel::XWindowListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int XWindowListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_wins.size();
}

QHash<int, QByteArray> XWindowListModel::roleNames() const
{
    return {
        {WinIdRole,     "winId"},
        {TitleRole,     "title"},
        {AppIdRole,     "appId"},
        {PidRole,       "pid"},
        {XRole,         "x"},
        {YRole,         "y"},
        {WidthRole,     "width"},
        {HeightRole,    "height"},
        {FullscreenRole,"fullscreen"},
        {MinimizedRole, "minimized"},
        {DialogRole,    "dialog"},
        {FocusedRole,   "focused"},
        {IconUrlRole,   "iconUrl"},
    };
}

QVariant XWindowListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_wins.size())
        return {};
    const XWindow &w = m_wins.at(index.row());
    switch (role) {
    case WinIdRole:      return w.id;
    case TitleRole:      return w.title;
    case AppIdRole:      return w.appId;
    case PidRole:        return w.pid;
    case XRole:          return w.x;
    case YRole:          return w.y;
    case WidthRole:      return w.w;
    case HeightRole:     return w.h;
    case FullscreenRole: return w.fullscreen;
    case MinimizedRole:  return w.minimized;
    case DialogRole:     return w.dialog;
    case FocusedRole:    return (m_focused != 0 && w.id == m_focused);
    case IconUrlRole: {
        // X11 window icons are exposed to QML through the dedicated
        // image://xicon/<winId> provider (registered in main.cpp), so the
        // model only carries the URL.
        return QStringLiteral("image://xicon/%1").arg(w.id);
    }
    }
    return {};
}

void XWindowListModel::setList(const QVector<XWindow> &wins, quint32 focused)
{
    beginResetModel();
    m_wins = wins;
    m_focused = focused;
    endResetModel();
}

QVariantList XWindowListModel::toVariantList() const
{
    QVariantList out;
    out.reserve(m_wins.size());
    for (const XWindow &w : m_wins) {
        QVariantMap m;
        m.insert(QStringLiteral("winId"), w.id);
        m.insert(QStringLiteral("title"), w.title);
        m.insert(QStringLiteral("appId"), w.appId);
        m.insert(QStringLiteral("pid"), w.pid);
        m.insert(QStringLiteral("x"), w.x);
        m.insert(QStringLiteral("y"), w.y);
        m.insert(QStringLiteral("width"), w.w);
        m.insert(QStringLiteral("height"), w.h);
        m.insert(QStringLiteral("fullscreen"), w.fullscreen);
        m.insert(QStringLiteral("minimized"), w.minimized);
        m.insert(QStringLiteral("dialog"), w.dialog);
        m.insert(QStringLiteral("focused"), m_focused != 0 && w.id == m_focused);
        out.append(m);
    }
    return out;
}

// ---------------------------------------------------------------------------
// Xwm — stub implementation used when libxcb is unavailable at build time.
// The shell still builds and runs; X11 support is simply disabled and
// start() reports false. The real implementation follows under the guard.
// ---------------------------------------------------------------------------
Xwm::Xwm(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<XWindow>();
}

Xwm::~Xwm()
{
    stop();
}

#if !defined(CASPIAN_HAVE_XCB)

bool Xwm::start(const QString &) { return false; }
void Xwm::stop() {}
void Xwm::scanExisting() {}
void Xwm::onXcbReadable() {}
void Xwm::pullFrames() {}
void Xwm::flushModel() {}
void Xwm::focusWindow(quint32) {}
void Xwm::closeWindow(quint32) {}
void Xwm::minimizeWindow(quint32) {}
void Xwm::toggleFullscreen(quint32) {}
void Xwm::moveWindow(quint32, int, int) {}
void Xwm::resizeWindow(quint32, int, int) {}
void Xwm::raiseWindow(quint32) {}
void Xwm::sendPointer(quint32, int, int, int, int) {}
void Xwm::sendKey(quint32, int, bool) {}

#else

#include <xcb/xcb.h>
#include <cstdlib>
#include <cstring>

// X keysym values (we hard-code these rather than include <X11/keysymdef.h>,
// so the only build dependency is libxcb itself).
namespace {
constexpr uint32_t XK_BackSpace = 0xff08;
constexpr uint32_t XK_Tab       = 0xff09;
constexpr uint32_t XK_Return    = 0xff0d;
constexpr uint32_t XK_Escape    = 0xff1b;
constexpr uint32_t XK_Delete    = 0xffff;
constexpr uint32_t XK_Home      = 0xff50;
constexpr uint32_t XK_Left      = 0xff51;
constexpr uint32_t XK_Up        = 0xff52;
constexpr uint32_t XK_Right     = 0xff53;
constexpr uint32_t XK_Down      = 0xff54;
constexpr uint32_t XK_Prior     = 0xff55; // Page_Up
constexpr uint32_t XK_Next      = 0xff56; // Page_Down
constexpr uint32_t XK_End       = 0xff57;
constexpr uint32_t XK_Shift_L   = 0xffe1;
constexpr uint32_t XK_Control_L = 0xffe3;
constexpr uint32_t XK_Alt_L     = 0xffe9;
constexpr uint32_t XK_Caps_Lock = 0xffe5;

// X button masks (the `state` field in button/motion events).
constexpr uint16_t Button1Mask = 1 << 8;
constexpr uint16_t Button2Mask = 1 << 9;
constexpr uint16_t Button3Mask = 1 << 10;
}

struct XcbState {
    xcb_connection_t *conn = nullptr;
    int screen = 0;
    xcb_window_t root = 0;
    xcb_window_t wmWin = 0;          // _NET_SUPPORTING_WM_CHECK child
    QSocketNotifier *notifier = nullptr;
    QTimer *frameTimer = nullptr;
    QHash<xcb_window_t, XWindow> windows;
    xcb_window_t focused = 0;
    uint16_t buttonMask = 0;         // currently-held X buttons

    // interned atoms
    xcb_atom_t net_supported = 0, net_supporting_wm_check = 0;
    xcb_atom_t net_active_window = 0, net_client_list = 0;
    xcb_atom_t net_wm_name = 0, utf8_string = 0;
    xcb_atom_t net_wm_icon = 0, net_wm_pid = 0;
    xcb_atom_t net_wm_state = 0, net_wm_state_fullscreen = 0;
    xcb_atom_t net_wm_state_hidden = 0, net_wm_state_above = 0;
    xcb_atom_t net_wm_window_type = 0, net_wm_window_type_dialog = 0;
    xcb_atom_t wm_protocols = 0, wm_delete_window = 0, wm_state = 0;
    xcb_atom_t net_wm_moveresize = 0;

    QHash<uint32_t, xcb_keycode_t> keymap;  // keysym -> keycode

    xcb_atom_t intern(const char *name, bool onlyIfExists = false) {
        xcb_intern_atom_cookie_t c = xcb_intern_atom(conn, onlyIfExists ? 1 : 0,
                                                     uint16_t(std::strlen(name)), name);
        xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(conn, c, nullptr);
        xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
        std::free(r);
        return a;
    }

    // Reads a STRING/UTF8 property as a QString.
    QString stringProp(xcb_window_t w, xcb_atom_t prop, xcb_atom_t type) {
        xcb_get_property_cookie_t c = xcb_get_property(conn, 0, w, prop, type, 0, 4096);
        xcb_get_property_reply_t *r = xcb_get_property_reply(conn, c, nullptr);
        QString out;
        if (r && r->type != XCB_ATOM_NONE && r->format == 8) {
            const char *data = static_cast<const char *>(xcb_get_property_value(r));
            int len = xcb_get_property_value_length(r);
            out = QString::fromUtf8(data, len);
        }
        std::free(r);
        return out;
    }
};

static uint32_t qtKeyToKeysym(int key)
{
    // Printable ASCII (letters, digits, punctuation) maps almost 1:1 to X
    // keysyms (letters lower-cased).
    if (key >= 0x20 && key <= 0x7e) {
        if (key >= 'A' && key <= 'Z')
            return uint32_t(key | 0x20);   // lower-case keysym
        return uint32_t(key);
    }
    switch (key) {
    case Qt::Key_Return:     return XK_Return;
    case Qt::Key_Enter:      return XK_Return;
    case Qt::Key_Backspace:  return XK_BackSpace;
    case Qt::Key_Tab:        return XK_Tab;
    case Qt::Key_Escape:     return XK_Escape;
    case Qt::Key_Delete:     return XK_Delete;
    case Qt::Key_Home:       return XK_Home;
    case Qt::Key_End:        return XK_End;
    case Qt::Key_Left:       return XK_Left;
    case Qt::Key_Up:         return XK_Up;
    case Qt::Key_Right:      return XK_Right;
    case Qt::Key_Down:       return XK_Down;
    case Qt::Key_PageUp:     return XK_Prior;
    case Qt::Key_PageDown:   return XK_Next;
    case Qt::Key_Shift:      return XK_Shift_L;
    case Qt::Key_Control:    return XK_Control_L;
    case Qt::Key_Alt:        return XK_Alt_L;
    case Qt::Key_CapsLock:   return XK_Caps_Lock;
    case Qt::Key_Space:      return uint32_t(' ');
    }
    return 0;
}

bool Xwm::start(const QString &display)
{
    if (m_running)
        return true;
    XcbState *x = new XcbState;
    int scr = 0;
    const QByteArray disp = display.toUtf8();
    // xcb_connect wants ":N" or ":N.M"; pass the display string as-is.
    x->conn = xcb_connect(disp.isEmpty() ? nullptr : disp.constData(), &scr);
    if (!x->conn || xcb_connection_has_error(x->conn)) {
        qWarning("Xwm: cannot connect to X display %s", qPrintable(display));
        xcb_disconnect(x->conn);
        delete x;
        return false;
    }
    x->screen = scr;
    const xcb_setup_t *setup = xcb_get_setup(x->conn);
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(setup);
    for (int i = 0; i < scr && it.rem > 1; ++i)
        xcb_screen_next(&it);
    xcb_screen_t *screen = it.data;
    x->root = screen->root;

    // Become the window manager: SubstructureRedirect on the root. If another
    // WM already owns it, the server returns BadAccess and we bail out.
    uint32_t mask = XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT
                    | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY
                    | XCB_EVENT_MASK_STRUCTURE_NOTIFY
                    | XCB_EVENT_MASK_PROPERTY_CHANGE;
    xcb_void_cookie_t cw = xcb_change_window_attributes_checked(x->conn, x->root,
                                                                XCB_CW_EVENT_MASK, &mask);
    if (xcb_generic_error_t *e = xcb_request_check(x->conn, cw)) {
        qWarning("Xwm: another window manager already owns the root of %s "
                 "(BadAccess) — X11 window management disabled",
                 qPrintable(display));
        std::free(e);
        xcb_disconnect(x->conn);
        delete x;
        return false;
    }

    // EWMH: advertise the WM and the protocols we support.
    x->net_supported = x->intern("_NET_SUPPORTED");
    x->net_supporting_wm_check = x->intern("_NET_SUPPORTING_WM_CHECK");
    x->net_active_window = x->intern("_NET_ACTIVE_WINDOW");
    x->net_client_list = x->intern("_NET_CLIENT_LIST");
    x->net_wm_name = x->intern("_NET_WM_NAME");
    x->utf8_string = x->intern("UTF8_STRING");
    x->net_wm_icon = x->intern("_NET_WM_ICON");
    x->net_wm_pid = x->intern("_NET_WM_PID");
    x->net_wm_state = x->intern("_NET_WM_STATE");
    x->net_wm_state_fullscreen = x->intern("_NET_WM_STATE_FULLSCREEN");
    x->net_wm_state_hidden = x->intern("_NET_WM_STATE_HIDDEN");
    x->net_wm_state_above = x->intern("_NET_WM_STATE_ABOVE");
    x->net_wm_window_type = x->intern("_NET_WM_WINDOW_TYPE");
    x->net_wm_window_type_dialog = x->intern("_NET_WM_WINDOW_TYPE_DIALOG");
    x->wm_protocols = x->intern("WM_PROTOCOLS");
    x->wm_delete_window = x->intern("WM_DELETE_WINDOW");
    x->wm_state = x->intern("WM_STATE");
    x->net_wm_moveresize = x->intern("_NET_WM_MOVERESIZE");

    x->wmWin = xcb_generate_id(x->conn);
    xcb_create_window(x->conn, XCB_COPY_FROM_PARENT, x->wmWin, x->root,
                      -1, -1, 1, 1, 0, XCB_WINDOW_CLASS_INPUT_ONLY,
                      XCB_COPY_FROM_PARENT, 0, nullptr);
    xcb_change_property(x->conn, XCB_PROP_MODE_REPLACE, x->root,
                        x->net_supporting_wm_check, XCB_ATOM_WINDOW, 32, 1, &x->wmWin);
    xcb_change_property(x->conn, XCB_PROP_MODE_REPLACE, x->wmWin,
                        x->net_supporting_wm_check, XCB_ATOM_WINDOW, 32, 1, &x->wmWin);
    const QByteArray wmName = QStringLiteral("caspian").toUtf8();
    xcb_change_property(x->conn, XCB_PROP_MODE_REPLACE, x->wmWin, x->net_wm_name,
                        x->utf8_string, 8, uint16_t(wmName.size()), wmName.constData());
    xcb_atom_t supported[] = {
        x->net_supported, x->net_supporting_wm_check, x->net_active_window,
        x->net_client_list, x->net_wm_name, x->net_wm_icon, x->net_wm_pid,
        x->net_wm_state, x->net_wm_state_fullscreen, x->net_wm_state_hidden,
        x->net_wm_state_above, x->net_wm_window_type, x->net_wm_window_type_dialog,
        x->wm_protocols, x->wm_delete_window
    };
    xcb_change_property(x->conn, XCB_PROP_MODE_REPLACE, x->root, x->net_supported,
                        XCB_ATOM_ATOM, 32, sizeof(supported) / sizeof(xcb_atom_t), supported);

    // Build the keysym -> keycode map from the server keymap so we can
    // synthesize keyboard events for the focused X window.
    const xcb_keycode_t minKc = setup->min_keycode;
    const xcb_keycode_t maxKc = setup->max_keycode;
    const int count = int(maxKc) - int(minKc) + 1;
    xcb_get_keyboard_mapping_cookie_t kc = xcb_get_keyboard_mapping(x->conn, minKc, uint8_t(count));
    xcb_get_keyboard_mapping_reply_t *kr = xcb_get_keyboard_mapping_reply(x->conn, kc, nullptr);
    if (kr) {
        const int per = kr->keysyms_per_keycode;
        const xcb_keysym_t *syms = xcb_get_keyboard_mapping_keysyms(kr);
        for (int i = 0; i < count; ++i) {
            const xcb_keysym_t s = syms[i * per];   // unshifted keysym
            if (s != 0 && !x->keymap.contains(uint32_t(s)))
                x->keymap.insert(uint32_t(s), xcb_keycode_t(minKc + i));
        }
        std::free(kr);
    }

    m_x = x;

    // GUI-thread event source: the xcb connection fd.
    m_x->notifier = new QSocketNotifier(xcb_get_file_descriptor(x->conn),
                                        QSocketNotifier::Read, this);
    connect(m_x->notifier, &QSocketNotifier::activated, this, &Xwm::onXcbReadable);
    // ~15 fps frame pull of the focused window (cheap local-socket round-trip).
    m_x->frameTimer = new QTimer(this);
    m_x->frameTimer->setInterval(66);
    connect(m_x->frameTimer, &QTimer::timeout, this, &Xwm::pullFrames);
    m_x->frameTimer->start();

    // Adopt any top-levels that mapped before we became the WM.
    scanExisting();

    m_running = true;
    emit runningChanged();
    qInfo("Xwm: managing %s, root=0x%x, %d existing window(s)",
          qPrintable(display), unsigned(x->root), int(x->windows.size()));
    flushModel();
    xcb_flush(x->conn);
    return true;
}

void Xwm::stop()
{
    if (!m_x)
        return;
    delete m_x->notifier;   m_x->notifier = nullptr;
    delete m_x->frameTimer; m_x->frameTimer = nullptr;
    xcb_disconnect(m_x->conn);
    m_x->conn = nullptr;
    delete m_x;
    m_x = nullptr;
    if (m_running) {
        m_running = false;
        emit runningChanged();
    }
}

// ---- property / geometry helpers (file-local) ----
static bool windowIsViewable(xcb_connection_t *c, xcb_window_t w)
{
    xcb_get_window_attributes_cookie_t ck = xcb_get_window_attributes(c, w);
    xcb_get_window_attributes_reply_t *r = xcb_get_window_attributes_reply(c, ck, nullptr);
    bool v = false;
    if (r) {
        v = (r->map_state == XCB_MAP_STATE_VIEWABLE);
        v = v || (r->override_redirect != 0);   // track override-redirect too
        std::free(r);
    }
    return v;
}

static void readWindowProps(XcbState *x, XWindow &wnd)
{
    // WM_CLASS (STRING): "instance\0class\0"
    xcb_get_property_cookie_t cc = xcb_get_property(x->conn, 0, wnd.id, XCB_ATOM_WM_CLASS,
                                                     XCB_ATOM_STRING, 0, 2048);
    xcb_get_property_reply_t *r = xcb_get_property_reply(x->conn, cc, nullptr);
    if (r && r->type != XCB_ATOM_NONE && r->format == 8) {
        const char *data = static_cast<const char *>(xcb_get_property_value(r));
        const int len = xcb_get_property_value_length(r);
        const QByteArray ba(data, len);
        const int n1 = ba.indexOf('\0');
        wnd.instance = QString::fromUtf8(ba.left(n1 < 0 ? len : n1));
        if (n1 >= 0 && n1 + 1 < len) {
            const QByteArray rest = ba.mid(n1 + 1);
            const int n2 = rest.indexOf('\0');
            wnd.appId = QString::fromUtf8(n2 < 0 ? rest : rest.left(n2));
        }
    }
    std::free(r);

    // title: prefer _NET_WM_NAME (UTF8), fall back to WM_NAME (STRING)
    wnd.title = x->stringProp(wnd.id, x->net_wm_name, x->utf8_string);
    if (wnd.title.isEmpty())
        wnd.title = x->stringProp(wnd.id, XCB_ATOM_WM_NAME, XCB_ATOM_STRING);

    // _NET_WM_PID (CARDINAL/32)
    {
        xcb_get_property_cookie_t c = xcb_get_property(x->conn, 0, wnd.id, x->net_wm_pid,
                                                       XCB_ATOM_CARDINAL, 0, 1);
        xcb_get_property_reply_t *rr = xcb_get_property_reply(x->conn, c, nullptr);
        if (rr && rr->type != XCB_ATOM_NONE && rr->format == 32 && rr->value_len >= 1)
            wnd.pid = qint64(*static_cast<uint32_t *>(xcb_get_property_value(rr)));
        std::free(rr);
    }

    // _NET_WM_STATE -> fullscreen?
    {
        xcb_get_property_cookie_t c = xcb_get_property(x->conn, 0, wnd.id, x->net_wm_state,
                                                       XCB_ATOM_ATOM, 0, 64);
        xcb_get_property_reply_t *rr = xcb_get_property_reply(x->conn, c, nullptr);
        if (rr && rr->format == 32) {
            const xcb_atom_t *atoms = static_cast<const xcb_atom_t *>(xcb_get_property_value(rr));
            for (unsigned i = 0; i < rr->value_len; ++i)
                if (atoms[i] == x->net_wm_state_fullscreen) wnd.fullscreen = true;
        }
        std::free(rr);
    }

    // dialog? WM_TRANSIENT_FOR or _NET_WM_WINDOW_TYPE_DIALOG
    {
        xcb_get_property_cookie_t c = xcb_get_property(x->conn, 0, wnd.id, XCB_ATOM_WM_TRANSIENT_FOR,
                                                       XCB_ATOM_WINDOW, 0, 1);
        xcb_get_property_reply_t *rr = xcb_get_property_reply(x->conn, c, nullptr);
        if (rr && rr->type != XCB_ATOM_NONE && rr->value_len >= 1) wnd.dialog = true;
        std::free(rr);
    }
    {
        xcb_get_property_cookie_t c = xcb_get_property(x->conn, 0, wnd.id, x->net_wm_window_type,
                                                       XCB_ATOM_ATOM, 0, 8);
        xcb_get_property_reply_t *rr = xcb_get_property_reply(x->conn, c, nullptr);
        if (rr && rr->format == 32) {
            const xcb_atom_t *atoms = static_cast<const xcb_atom_t *>(xcb_get_property_value(rr));
            for (unsigned i = 0; i < rr->value_len; ++i)
                if (atoms[i] == x->net_wm_window_type_dialog) wnd.dialog = true;
        }
        std::free(rr);
    }

    // _NET_WM_ICON (CARDINAL/32): first icon is [w, h, argb pixels...]
    {
        xcb_get_property_cookie_t c = xcb_get_property(x->conn, 0, wnd.id, x->net_wm_icon,
                                                       XCB_ATOM_CARDINAL, 0, 65536);
        xcb_get_property_reply_t *rr = xcb_get_property_reply(x->conn, c, nullptr);
        if (rr && rr->type != XCB_ATOM_NONE && rr->format == 32 && rr->value_len >= 2) {
            const uint32_t *data = static_cast<const uint32_t *>(xcb_get_property_value(rr));
            const uint32_t iw = data[0], ih = data[1];
            if (iw > 0 && ih > 0 && uint64_t(2) + uint64_t(iw) * ih <= rr->value_len) {
                QImage img(reinterpret_cast<const uchar *>(data + 2), int(iw), int(ih),
                           int(iw) * 4, QImage::Format_ARGB32);
                wnd.icon = img.copy();
            }
        }
        std::free(rr);
    }

    // geometry (relative to root for a top-level)
    {
        xcb_get_geometry_cookie_t c = xcb_get_geometry(x->conn, wnd.id);
        xcb_get_geometry_reply_t *rr = xcb_get_geometry_reply(x->conn, c, nullptr);
        if (rr) {
            wnd.x = rr->x; wnd.y = rr->y; wnd.w = rr->width; wnd.h = rr->height;
            std::free(rr);
        }
    }
}

void Xwm::scanExisting()
{
    xcb_query_tree_cookie_t c = xcb_query_tree(m_x->conn, m_x->root);
    xcb_query_tree_reply_t *r = xcb_query_tree_reply(m_x->conn, c, nullptr);
    if (!r) return;
    const int n = xcb_query_tree_children_length(r);
    const xcb_window_t *children = xcb_query_tree_children(r);
    for (int i = 0; i < n; ++i) {
        const xcb_window_t w = children[i];
        if (!windowIsViewable(m_x->conn, w))
            continue;
        XWindow wnd;
        wnd.id = w;
        readWindowProps(m_x, wnd);
        m_x->windows.insert(w, wnd);
    }
    std::free(r);
}

void Xwm::onXcbReadable()
{
    if (!m_x) return;
    xcb_generic_event_t *e;
    bool changed = false;
    while ((e = xcb_poll_for_event(m_x->conn))) {
        const uint8_t type = e->response_type & ~0x80;
        switch (type) {
        case XCB_MAP_REQUEST: {
            auto *r = reinterpret_cast<xcb_map_request_event_t *>(e);
            xcb_map_window(m_x->conn, r->window);
            XWindow wnd; wnd.id = r->window;
            readWindowProps(m_x, wnd);
            m_x->windows.insert(r->window, wnd);
            changed = true;
            focusWindow(r->window);
            break;
        }
        case XCB_DESTROY_NOTIFY: {
            auto *r = reinterpret_cast<xcb_destroy_notify_event_t *>(e);
            if (m_x->windows.remove(r->window)) {
                if (m_x->focused == r->window) m_x->focused = 0;
                changed = true;
            }
            break;
        }
        case XCB_UNMAP_NOTIFY: {
            auto *r = reinterpret_cast<xcb_unmap_notify_event_t *>(e);
            auto it = m_x->windows.find(r->window);
            if (it != m_x->windows.end()) { it->minimized = true; changed = true; }
            break;
        }
        case XCB_MAP_NOTIFY: {
            auto *r = reinterpret_cast<xcb_map_notify_event_t *>(e);
            auto it = m_x->windows.find(r->window);
            if (it != m_x->windows.end() && it->minimized) { it->minimized = false; changed = true; }
            break;
        }
        case XCB_CONFIGURE_REQUEST: {
            auto *r = reinterpret_cast<xcb_configure_request_event_t *>(e);
            const uint32_t vals[4] = { uint32_t(r->x), uint32_t(r->y), r->width, r->height };
            xcb_configure_window(m_x->conn, r->window,
                                 XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y
                                 | XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, vals);
            auto it = m_x->windows.find(r->window);
            if (it != m_x->windows.end()) {
                it->x = r->x; it->y = r->y; it->w = r->width; it->h = r->height;
                changed = true;
            }
            break;
        }
        case XCB_PROPERTY_NOTIFY: {
            auto *r = reinterpret_cast<xcb_property_notify_event_t *>(e);
            auto it = m_x->windows.find(r->window);
            if (it != m_x->windows.end()
                && (r->atom == m_x->net_wm_name || r->atom == XCB_ATOM_WM_NAME
                    || r->atom == m_x->net_wm_icon || r->atom == m_x->net_wm_state
                    || r->atom == XCB_ATOM_WM_CLASS || r->atom == m_x->net_wm_pid)) {
                readWindowProps(m_x, *it);
                changed = true;
            }
            break;
        }
        case XCB_CLIENT_MESSAGE: {
            auto *r = reinterpret_cast<xcb_client_message_event_t *>(e);
            if (r->type == m_x->net_wm_state) {
                auto it = m_x->windows.find(r->window);
                if (it != m_x->windows.end()) {
                    const xcb_atom_t a1 = r->data.data32[1];
                    if (a1 == m_x->net_wm_state_fullscreen) {
                        const int action = int(r->data.data32[0]); // 0=rem 1=add 2=toggle
                        if (action == 2) it->fullscreen = !it->fullscreen;
                        else it->fullscreen = (action == 1);
                        changed = true;
                    }
                }
            } else if (r->type == m_x->net_active_window) {
                focusWindow(r->window);
            }
            break;
        }
        default: break;
        }
        std::free(e);
    }
    xcb_flush(m_x->conn);
    if (changed) flushModel();
}

void Xwm::pullFrames()
{
    if (!m_x || m_x->windows.isEmpty()) return;
    xcb_window_t target = m_x->focused;
    if (!target || !m_x->windows.contains(target)) {
        for (auto it = m_x->windows.begin(); it != m_x->windows.end(); ++it) {
            if (!it->minimized) { target = it.key(); break; }
        }
    }
    if (!target || !m_x->windows.contains(target)) return;
    const XWindow &w = m_x->windows[target];
    if (w.minimized || w.w == 0 || w.h == 0) return;
    xcb_get_image_cookie_t c = xcb_get_image(m_x->conn, XCB_IMAGE_FORMAT_Z_PIXMAP,
                                             target, 0, 0, w.w, w.h, 0xffffffff);
    xcb_generic_error_t *err = nullptr;
    xcb_get_image_reply_t *r = xcb_get_image_reply(m_x->conn, c, &err);
    if (err) { std::free(err); }
    if (!r) return;
    const int len = xcb_get_image_data_length(r);
    const uint8_t *data = xcb_get_image_data(r);
    const int stride = w.h > 0 ? len / w.h : 0;
    if (stride <= 0) { std::free(r); return; }
    // 32-bit ARGB visuals: X pixel 0xAARRGGBB in little-endian memory is
    // B,G,R,A — identical to QImage::Format_ARGB32 on x86. 24-bit depth uses
    // the same 4-byte stride (alpha byte 0); Format_RGB32 renders it opaque.
    const QImage::Format fmt = (r->depth >= 32) ? QImage::Format_ARGB32
                                                : QImage::Format_RGB32;
    QImage img(data, w.w, w.h, stride, fmt);
    QImage copy = img.copy();   // detach from the xcb reply buffer before free
    std::free(r);
    if (!copy.isNull())
        emit frameReady(target, copy);
}

void Xwm::flushModel()
{
    if (!m_x) return;
    QVector<XWindow> list;
    list.reserve(m_x->windows.size());
    for (auto it = m_x->windows.begin(); it != m_x->windows.end(); ++it)
        list.append(*it);
    emit windowsChanged(list, m_x->focused);
}

// ---- window management ----
void Xwm::focusWindow(quint32 wnd)
{
    if (!m_x || wnd == 0) return;
    xcb_set_input_focus(m_x->conn, XCB_INPUT_FOCUS_PARENT, wnd, XCB_CURRENT_TIME);
    xcb_change_property(m_x->conn, XCB_PROP_MODE_REPLACE, m_x->root,
                        m_x->net_active_window, XCB_ATOM_WINDOW, 32, 1, &wnd);
    const uint32_t stack[] = { XCB_STACK_MODE_ABOVE };
    xcb_configure_window(m_x->conn, wnd, XCB_CONFIG_WINDOW_STACK_MODE, stack);
    m_x->focused = wnd;
    xcb_flush(m_x->conn);
    flushModel();
}

void Xwm::closeWindow(quint32 wnd)
{
    if (!m_x || wnd == 0) return;
    bool canDelete = false;
    xcb_get_property_cookie_t c = xcb_get_property(m_x->conn, 0, wnd, m_x->wm_protocols,
                                                   XCB_ATOM_ATOM, 0, 64);
    xcb_get_property_reply_t *r = xcb_get_property_reply(m_x->conn, c, nullptr);
    if (r && r->format == 32) {
        const xcb_atom_t *atoms = static_cast<const xcb_atom_t *>(xcb_get_property_value(r));
        for (unsigned i = 0; i < r->value_len; ++i)
            if (atoms[i] == m_x->wm_delete_window) { canDelete = true; break; }
    }
    std::free(r);
    if (canDelete) {
        xcb_client_message_event_t ev{};
        ev.response_type = XCB_CLIENT_MESSAGE;
        ev.window = wnd;
        ev.type = m_x->wm_protocols;
        ev.format = 32;
        ev.data.data32[0] = m_x->wm_delete_window;
        ev.data.data32[1] = XCB_CURRENT_TIME;
        xcb_send_event(m_x->conn, 0, wnd, XCB_EVENT_MASK_NO_EVENT,
                       reinterpret_cast<const char *>(&ev));
    } else {
        xcb_kill_client(m_x->conn, wnd);
    }
    xcb_flush(m_x->conn);
}

void Xwm::minimizeWindow(quint32 wnd)
{
    if (!m_x || !m_x->windows.contains(wnd)) return;
    const uint32_t state[2] = { 3 /*Iconic*/, 0 }; // WM_STATE = [state, icon]
    xcb_change_property(m_x->conn, XCB_PROP_MODE_REPLACE, wnd, m_x->wm_state,
                        m_x->wm_state, 32, 2, state);
    xcb_client_message_event_t ev{};
    ev.response_type = XCB_CLIENT_MESSAGE;
    ev.window = wnd; ev.type = m_x->net_wm_state; ev.format = 32;
    ev.data.data32[0] = 1 /*add*/;
    ev.data.data32[1] = m_x->net_wm_state_hidden;
    xcb_send_event(m_x->conn, 0, wnd, XCB_EVENT_MASK_NO_EVENT,
                   reinterpret_cast<const char *>(&ev));
    xcb_unmap_window(m_x->conn, wnd);
    m_x->windows[wnd].minimized = true;
    if (m_x->focused == wnd) m_x->focused = 0;
    xcb_flush(m_x->conn);
    flushModel();
}

void Xwm::toggleFullscreen(quint32 wnd)
{
    if (!m_x || !m_x->windows.contains(wnd)) return;
    XWindow &w = m_x->windows[wnd];
    w.fullscreen = !w.fullscreen;
    const xcb_setup_t *s = xcb_get_setup(m_x->conn);
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(s);
    for (int i = 0; i < m_x->screen && it.rem > 1; ++i) xcb_screen_next(&it);
    xcb_screen_t *scr = it.data;
    if (w.fullscreen) {
        const uint32_t vals[4] = { 0, 0, scr->width_in_pixels, scr->height_in_pixels };
        xcb_configure_window(m_x->conn, wnd,
                             XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y
                             | XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, vals);
        xcb_change_property(m_x->conn, XCB_PROP_MODE_APPEND, wnd, m_x->net_wm_state,
                            XCB_ATOM_ATOM, 32, 1, &m_x->net_wm_state_fullscreen);
    } else {
        xcb_delete_property(m_x->conn, wnd, m_x->net_wm_state);
    }
    const uint32_t stack[] = { XCB_STACK_MODE_ABOVE };
    xcb_configure_window(m_x->conn, wnd, XCB_CONFIG_WINDOW_STACK_MODE, stack);
    xcb_flush(m_x->conn);
    focusWindow(wnd);
}

void Xwm::moveWindow(quint32 wnd, int x, int y)
{
    if (!m_x) return;
    const uint32_t vals[2] = { uint32_t(x), uint32_t(y) };
    xcb_configure_window(m_x->conn, wnd, XCB_CONFIG_WINDOW_X | XCB_CONFIG_WINDOW_Y, vals);
    auto it = m_x->windows.find(wnd);
    if (it != m_x->windows.end()) { it->x = x; it->y = y; }
    xcb_flush(m_x->conn);
    flushModel();
}

void Xwm::resizeWindow(quint32 wnd, int w, int h)
{
    if (!m_x || w <= 0 || h <= 0) return;
    const uint32_t vals[2] = { uint32_t(w), uint32_t(h) };
    xcb_configure_window(m_x->conn, wnd, XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, vals);
    auto it = m_x->windows.find(wnd);
    if (it != m_x->windows.end()) { it->w = w; it->h = h; }
    xcb_flush(m_x->conn);
    flushModel();
    pullFrames();   // refresh at the new size immediately
}

void Xwm::raiseWindow(quint32 wnd)
{
    if (!m_x) return;
    const uint32_t stack[] = { XCB_STACK_MODE_ABOVE };
    xcb_configure_window(m_x->conn, wnd, XCB_CONFIG_WINDOW_STACK_MODE, stack);
    xcb_flush(m_x->conn);
}

// ---- input forwarding (window-local coordinates) ----
// `button`: >0 = press of that button (1/2/3), <0 = release of -button, 0 = motion.
void Xwm::sendPointer(quint32 wnd, int x, int y, int state, int button)
{
    if (!m_x || wnd == 0 || !m_x->windows.contains(wnd)) return;
    const XWindow &w = m_x->windows[wnd];
    const int rx = w.x + x, ry = w.y + y;
    if (button > 0) {
        xcb_button_press_event_t ev{};
        ev.response_type = XCB_BUTTON_PRESS;
        ev.detail = uint8_t(button);
        ev.event = wnd; ev.root = m_x->root; ev.child = XCB_NONE;
        ev.root_x = int16_t(rx); ev.root_y = int16_t(ry);
        ev.event_x = int16_t(x); ev.event_y = int16_t(y);
        ev.state = uint16_t(state); ev.same_screen = 1;
        xcb_send_event(m_x->conn, 0, wnd, XCB_EVENT_MASK_BUTTON_PRESS,
                       reinterpret_cast<const char *>(&ev));
    } else if (button < 0) {
        xcb_button_press_event_t ev{};   // release has identical layout, different type
        ev.response_type = XCB_BUTTON_RELEASE;
        ev.detail = uint8_t(-button);
        ev.event = wnd; ev.root = m_x->root; ev.child = XCB_NONE;
        ev.root_x = int16_t(rx); ev.root_y = int16_t(ry);
        ev.event_x = int16_t(x); ev.event_y = int16_t(y);
        ev.state = uint16_t(state); ev.same_screen = 1;
        xcb_send_event(m_x->conn, 0, wnd, XCB_EVENT_MASK_BUTTON_RELEASE,
                       reinterpret_cast<const char *>(&ev));
    } else {
        xcb_motion_notify_event_t ev{};
        ev.response_type = XCB_MOTION_NOTIFY;
        ev.detail = 0;
        ev.event = wnd; ev.root = m_x->root; ev.child = XCB_NONE;
        ev.root_x = int16_t(rx); ev.root_y = int16_t(ry);
        ev.event_x = int16_t(x); ev.event_y = int16_t(y);
        ev.state = uint16_t(state); ev.same_screen = 1;
        xcb_send_event(m_x->conn, 0, wnd, XCB_EVENT_MASK_POINTER_MOTION,
                       reinterpret_cast<const char *>(&ev));
    }
    xcb_flush(m_x->conn);
}

void Xwm::sendKey(quint32 wnd, int qtKey, bool pressed)
{
    if (!m_x || wnd == 0) return;
    const uint32_t sym = qtKeyToKeysym(qtKey);
    if (!sym) return;
    const xcb_keycode_t kc = m_x->keymap.value(sym, 0);
    if (!kc) return;
    xcb_key_press_event_t ev{};
    ev.response_type = pressed ? XCB_KEY_PRESS : XCB_KEY_RELEASE;
    ev.detail = kc;
    ev.event = wnd; ev.root = m_x->root; ev.child = XCB_NONE;
    ev.root_x = 0; ev.root_y = 0; ev.event_x = 0; ev.event_y = 0;
    ev.state = 0; ev.same_screen = 1;
    xcb_send_event(m_x->conn, 0, wnd,
                   pressed ? XCB_EVENT_MASK_KEY_PRESS : XCB_EVENT_MASK_KEY_RELEASE,
                   reinterpret_cast<const char *>(&ev));
    xcb_flush(m_x->conn);
}

#endif // CASPIAN_HAVE_XCB

// ---------------------------------------------------------------------------
// XIconProvider  (always compiled; model-only, no xcb)
// ---------------------------------------------------------------------------
XIconProvider::XIconProvider(XWindowListModel *model)
    : QQuickImageProvider(QQuickImageProvider::Image), m_model(model) {}

QImage XIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    if (!m_model) return {};
    bool ok = false;
    const quint32 wnd = id.toUInt(&ok);
    if (!ok) return {};
    for (const XWindow &w : m_model->windows()) {
        if (w.id == wnd) {
            QImage img = w.icon;
            if (img.isNull()) return {};
            const int px = requestedSize.width() > 0 ? requestedSize.width()
                          : (requestedSize.height() > 0 ? requestedSize.height() : 48);
            if (img.width() != px && img.height() != px)
                img = img.scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if (size) *size = img.size();
            return img;
        }
    }
    return {};
}


