// InputInjector.h - lets the on-screen keyboard type.
//
// The OSK is plain QML, so it has no way to talk to Wayland clients by
// itself. It builds QKeyEvents (with the *evdev* scancode of the physical
// key) and delivers them to the shell's QQuickWindow. The window forwards
// them to whatever item owns the keyboard focus:
//   - a shell text field (Start search, Wi-Fi password): uses event->text()
//   - a Wayland client: QWaylandQuickItem calls seat->sendFullKeyEvent(),
//     which sends nativeScanCode() (= evdev code + 8) over wl_keyboard.
// The client turns the scancode into a character with the compositor's XKB
// keymap, which is why the keyboard layout switch also changes that keymap.
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/QQmlEngine>

class InputInjector : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit InputInjector(QObject *parent = nullptr);

    // evdevCode: linux/input-event-codes.h value (KEY_A = 30, ...).
    // qtKey:     Qt::Key value, or 0 to derive it from `text` (ASCII only).
    // text:      character for shell-local fields (may be non-Latin).
    // shift:     wrap the key in a Shift press/release (for clients).
    Q_INVOKABLE bool tap(int evdevCode, int qtKey, const QString &text,
                         bool shift = false);
};
