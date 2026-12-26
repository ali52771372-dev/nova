// XWaylandManager.cpp - see header.
#include "XWaylandManager.h"
#include "Xwm.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QLoggingCategory>
#include <QProcessEnvironment>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTimer>
#include <fcntl.h>
#include <unistd.h>

XWaylandManager::XWaylandManager(QObject *parent)
    : QObject(parent)
{
    // X11 support is on by default whenever Xwayland is installed, so X11 apps
    // "just work" without an opt-in flag. CASPIAN_XWAYLAND=0 forces it off;
    // CASPIAN_XWAYLAND=1 forces it on (even if the binary isn't on PATH yet, so
    // the spawn-failure message is shown).
    const bool hasXwayland =
        !QStandardPaths::findExecutable(QStringLiteral("Xwayland")).isEmpty();
    const QByteArray env = qgetenv("CASPIAN_XWAYLAND");
    if (env.isEmpty())
        m_enabled = hasXwayland;
    else
        m_enabled = (env == "1" || env == "true");

    // The window model lives here (GUI thread); the XWM feeds it via a
    // direct connection (both on the GUI thread).
    m_model = new XWindowListModel(this);
    m_xwm = new Xwm(this);
    QObject::connect(m_xwm, &Xwm::windowsChanged, m_model, &XWindowListModel::setList);
    QObject::connect(m_xwm, &Xwm::runningChanged, this, &XWaylandManager::xwmRunningChanged);
}

bool XWaylandManager::xwmRunning() const
{
    return m_xwm ? m_xwm->running() : false;
}

void XWaylandManager::startXwm(const QString &display)
{
    if (!m_xwm || display.isEmpty())
        return;
    if (m_xwm->running())
        return;
    if (!m_xwm->start(display))
        qWarning("XWaylandManager: XWM failed to start on %s — X11 windows will "
                 "not be embedded (need libxcb and no other WM on that display)",
                 qPrintable(display));
}

XWaylandManager::~XWaylandManager()
{
    if (m_process) {
        m_process->terminate();
        m_process->waitForFinished(1000);
    }
}

void XWaylandManager::setEnabled(bool on)
{
    if (on == m_enabled) return;
    m_enabled = on;
    emit enabledChanged();
}

void XWaylandManager::start()
{
    if (!m_enabled || m_process)
        return;

    const QString exe = QStandardPaths::findExecutable(QStringLiteral("Xwayland"));
    if (exe.isEmpty()) {
        qWarning("XWaylandManager: Xwayland not found in PATH; X11 clients "
                 "will not start. Install xwayland, or leave CASPIAN_XWAYLAND unset.");
        return;
    }

    // displayfd: Xwayland writes the chosen display number (e.g. "0\n") to this
    // fd once it is ready, so we don't race on a fixed :0.
    int pipefd[2] = {-1, -1};
    if (::pipe2(pipefd, O_CLOEXEC) < 0) {
        qWarning("XWaylandManager: pipe2 failed: %s", qPrintable(qt_error_string(errno)));
        return;
    }

    m_process = new QProcess(this);
    m_process->setProgram(exe);
    // -rootless: no root window (compositor owns the screen).
    // -terminate: exit when the last client disconnects (no lingering server).
    // -displayfd <fd>: write the ready display number to the fd.
    m_process->setArguments({QStringLiteral("-rootless"),
                             QStringLiteral("-terminate"),
                             QStringLiteral("-displayfd"),
                             QString::number(pipefd[1])});

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!m_socketName.isEmpty())
        env.insert(QStringLiteral("WAYLAND_DISPLAY"), m_socketName);
    env.insert(QStringLiteral("XDG_SESSION_TYPE"), QStringLiteral("wayland"));
    m_process->setProcessEnvironment(env);

    // pipe2(O_CLOEXEC) closes the write end on exec, so Xwayland would see an
    // invalid -displayfd and exit with code 1. Clear FD_CLOEXEC for that one fd
    // in the child (between fork and exec) only.
    const int childFd = pipefd[1];
    m_process->setChildProcessModifier([childFd]() {
        ::fcntl(childFd, F_SETFD, 0);
    });

    connect(m_process, &QProcess::finished, this, &XWaylandManager::onFinished);
    connect(m_process, &QProcess::errorOccurred, this,
            [](QProcess::ProcessError e) { qWarning("XWaylandManager: error %d", int(e)); });

    m_process->start();
    // Parent closes the write end so EOF is delivered when Xwayland exits.
    ::close(pipefd[1]);
    pipefd[1] = -1;

    // Watch the read end for the display number (one-shot).
    auto *notif = new QSocketNotifier(pipefd[0], QSocketNotifier::Read, this);
    connect(notif, &QSocketNotifier::activated, this, [this, pipefd, notif](int) {
        notif->setEnabled(false);   // one-shot: avoid re-firing on EOF before cleanup
        char buf[16] = {0};
        ssize_t n = ::read(pipefd[0], buf, sizeof(buf) - 1);
        if (n > 0) {
            bool ok = false;
            const int d = QByteArray(buf, int(n)).trimmed().toInt(&ok);
            if (ok) {
                m_display = QStringLiteral(":%1").arg(d);
                qInfo("XWaylandManager: ready, DISPLAY=%s", qPrintable(m_display));
                emit displayChanged(m_display);
                // Now that Xwayland is accepting connections, start the X
                // window manager so X11 top-levels get tracked + embedded.
                startXwm(m_display);
            }
        }
        // One read is enough; clean up the notifier + fd.
        notif->deleteLater();
        ::close(pipefd[0]);
    });
}

void XWaylandManager::stop()
{
    if (m_xwm)
        m_xwm->stop();
    if (!m_process) return;
    m_enabled = false;   // prevent the auto-restart in onFinished
    m_process->terminate();
}

void XWaylandManager::onFinished(int exitCode, QProcess::ExitStatus status)
{
    qInfo("XWaylandManager: exited code=%d status=%d", exitCode, int(status));
    // The X display is gone; tear the XWM down so it doesn't touch a dead
    // connection.
    if (m_xwm)
        m_xwm->stop();
    const QString had = m_display;
    m_display.clear();
    if (!had.isEmpty())
        emit displayChanged(QString());
    m_process->deleteLater();
    m_process = nullptr;
    // Restart once after an unexpected exit (some GL clients crash Xwayland);
    // give up after the first retry to avoid a tight restart loop.
    if (m_enabled && !m_retried && (status != QProcess::NormalExit || exitCode != 0)) {
        m_retried = true;
        QTimer::singleShot(800, this, [this]() { if (m_enabled && !m_process) start(); });
    } else if (status == QProcess::NormalExit) {
        m_retried = false;   // clean exit resets the retry budget
    }
}
