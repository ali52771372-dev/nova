#include "IdleMonitor.h"

#include <QCoreApplication>
#include <QEvent>

IdleMonitor::IdleMonitor(QObject *parent) : QObject(parent)
{
    m_clock.start();
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &IdleMonitor::tick);
    m_tick.start();
    if (QCoreApplication::instance())
        QCoreApplication::instance()->installEventFilter(this);
}

void IdleMonitor::setEnabled(bool on)
{
    if (on == m_enabled)
        return;
    m_enabled = on;
    if (!on && m_screenOff)
        wake();
    m_clock.restart();
    m_lockFired = false;
    emit configChanged();
}

void IdleMonitor::setScreenOffAfter(int seconds)
{
    seconds = qMax(0, seconds);
    if (seconds == m_screenOffAfter)
        return;
    m_screenOffAfter = seconds;
    emit configChanged();
}

void IdleMonitor::setLockDelay(int seconds)
{
    seconds = qMax(-1, seconds);
    if (seconds == m_lockDelay)
        return;
    m_lockDelay = seconds;
    emit configChanged();
}

void IdleMonitor::poke()
{
    m_clock.restart();
    m_lockFired = false;
}

void IdleMonitor::wake()
{
    m_clock.restart();
    m_lockFired = false;
    if (!m_screenOff)
        return;
    m_screenOff = false;
    m_wakePending = false;
    emit woke();
    emit screenOffChanged();
}

void IdleMonitor::screenOffNow()
{
    if (m_screenOff)
        return;
    m_screenOff = true;
    emit screenOffChanged();
    if (m_lockDelay >= 0 && !m_lockFired) {
        m_lockFired = true;
        emit lockDue();
    }
}

void IdleMonitor::tick()
{
    if (!m_enabled || m_screenOffAfter <= 0)
        return;
    const int idle = int(m_clock.elapsed() / 1000);

    if (!m_screenOff && !m_wakePending && idle >= m_screenOffAfter) {
        m_screenOff = true;
        emit screenOffChanged();
    }
    if (m_lockDelay >= 0 && !m_lockFired
            && idle >= m_screenOffAfter + m_lockDelay) {
        m_lockFired = true;
        emit lockDue();
    }
}

bool IdleMonitor::eventFilter(QObject *, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseMove:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::KeyPress:
    case QEvent::Wheel:
        noteActivity();
        break;
    default:
        break;
    }
    return false;   // never swallow input here
}

void IdleMonitor::noteActivity()
{
    m_clock.restart();
    m_lockFired = false;
    if (m_screenOff && !m_wakePending) {
        m_wakePending = true;
        emit woke();
        QTimer::singleShot(250, this, &IdleMonitor::finishWake);
    }
}

void IdleMonitor::finishWake()
{
    if (!m_wakePending)
        return;
    m_wakePending = false;
    if (m_screenOff) {
        m_screenOff = false;
        emit screenOffChanged();
    }
}
