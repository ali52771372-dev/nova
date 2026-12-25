// IdleMonitor.h - inactivity tracking for screen-off and auto-lock.
//
// An application-wide event filter notes touch/mouse/key activity (this also
// sees input that is about to be forwarded to Wayland clients, because all
// input arrives at the shell window first). A 1 s tick compares the idle
// time with the configured limits.
//
//   screenOffAfter  seconds of inactivity before the screen is turned off
//                   (0 = never)
//   lockDelay       seconds AFTER the screen turned off before the lock
//                   screen is shown (0 = immediately, -1 = never)
//
// The first touch on a dark screen only wakes it: screenOff stays true for
// 250 ms after the wake so the black overlay still swallows that tap.
#pragma once

#include <QObject>
#include <QElapsedTimer>
#include <QTimer>
#include <QtQml/QQmlEngine>

class IdleMonitor : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY configChanged)
    Q_PROPERTY(int screenOffAfter READ screenOffAfter WRITE setScreenOffAfter NOTIFY configChanged)
    Q_PROPERTY(int lockDelay READ lockDelay WRITE setLockDelay NOTIFY configChanged)
    Q_PROPERTY(bool screenOff READ screenOff NOTIFY screenOffChanged)

public:
    explicit IdleMonitor(QObject *parent = nullptr);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    int screenOffAfter() const { return m_screenOffAfter; }
    void setScreenOffAfter(int seconds);
    int lockDelay() const { return m_lockDelay; }
    void setLockDelay(int seconds);
    bool screenOff() const { return m_screenOff; }

    // Pretend the user did something (keeps the screen on during a call).
    Q_INVOKABLE void poke();
    // Turn the screen on right now (incoming call, notification).
    Q_INVOKABLE void wake();
    // Turn the screen off right now (power button style).
    Q_INVOKABLE void screenOffNow();

signals:
    void configChanged();
    void screenOffChanged();
    void lockDue();     // show the lock screen
    void woke();        // user activity while the screen was off

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void tick();
    void noteActivity();
    void finishWake();

    bool m_enabled = true;
    int m_screenOffAfter = 60;
    int m_lockDelay = 0;
    bool m_screenOff = false;
    bool m_wakePending = false;
    bool m_lockFired = false;
    QElapsedTimer m_clock;
    QTimer m_tick;
};
