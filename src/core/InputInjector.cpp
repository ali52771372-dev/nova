#include "InputInjector.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQuickWindow>
#include <QWindow>

namespace {

// xkb keycode = evdev code + 8 (QWaylandKeyboard subtracts 8 again).
constexpr quint32 kXkbOffset = 8;
constexpr int kEvdevShift = 42;

QQuickWindow *targetWindow()
{
    if (auto *w = qobject_cast<QQuickWindow *>(QGuiApplication::focusWindow()))
        return w;
    const auto windows = QGuiApplication::topLevelWindows();
    for (QWindow *w : windows) {
        if (auto *q = qobject_cast<QQuickWindow *>(w))
            return q;
    }
    return nullptr;
}

void deliver(QQuickWindow *win, QEvent::Type type, int key,
             Qt::KeyboardModifiers mods, int evdevCode, const QString &text)
{
    QKeyEvent ev(type, key, mods, quint32(evdevCode) + kXkbOffset, 0, 0,
                 text, false, 1);
    QCoreApplication::sendEvent(win, &ev);
}

} // namespace

InputInjector::InputInjector(QObject *parent) : QObject(parent) {}

bool InputInjector::tap(int evdevCode, int qtKey, const QString &text, bool shift)
{
    QQuickWindow *win = targetWindow();
    if (!win || evdevCode <= 0)
        return false;

    if (qtKey == 0 && !text.isEmpty()) {
        const QChar c = text.at(0);
        if (c.unicode() < 128)
            qtKey = int(c.toUpper().unicode());   // Qt::Key_A == 'A', etc.
    }

    const Qt::KeyboardModifiers mods = shift ? Qt::ShiftModifier : Qt::NoModifier;
    if (shift)
        deliver(win, QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier, kEvdevShift, QString());
    deliver(win, QEvent::KeyPress, qtKey, mods, evdevCode, text);
    deliver(win, QEvent::KeyRelease, qtKey, mods, evdevCode, QString());
    if (shift)
        deliver(win, QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier, kEvdevShift, QString());
    return true;
}
