#include "TerminalView.h"

#include <QGuiApplication>
#include <QFileInfo>
#include <QClipboard>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QProcessEnvironment>
#include <QDebug>

#include <pty.h>
#include <unistd.h>
#include <pwd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <errno.h>
#include <cstdlib>
#include <cstring>

namespace {
void ptyOutput(const char *bytes, size_t len, void *user)
{
    auto *self = static_cast<TerminalView *>(user);
    if (self && bytes && len)
        self->writeVTermReply(QByteArray(bytes, qsizetype(len)));
}
}

TerminalView::TerminalView(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setOpaquePainting(true);
    setAntialiasing(false);
    setAcceptedMouseButtons(Qt::LeftButton);
    setFlag(ItemAcceptsInputMethod, true);
    setFocus(true);

    m_font = QFont(QStringLiteral("DejaVu Sans Mono"));
    m_font.setStyleHint(QFont::Monospace);
    m_font.setFixedPitch(true);
    m_font.setPixelSize(14);

    QFontMetricsF fm(m_font);
    m_cellWidth = qMax<qreal>(1.0, fm.horizontalAdvance(QLatin1Char('M')));
    m_cellHeight = qMax<qreal>(1.0, fm.height());

    m_vterm = vterm_new(m_rows, m_columns);
    if (m_vterm) {
        vterm_set_utf8(m_vterm, 1);
        m_screen = vterm_obtain_screen(m_vterm);
        vterm_screen_reset(m_screen, 1);
        vterm_output_set_callback(m_vterm, ptyOutput, this);
    }

    connect(&m_reaper, &QTimer::timeout, this, [this]() {
        if (m_pid <= 0)
            return;
        int status = 0;
        const pid_t result = waitpid(m_pid, &status, WNOHANG);
        if (result == m_pid) {
            m_pid = -1;
            m_exited = true;
            if (m_notifier) {
                m_notifier->setEnabled(false);
                m_notifier->deleteLater();
                m_notifier = nullptr;
            }
            emit runningChanged();
            emit terminalExited(WIFEXITED(status) ? WEXITSTATUS(status) : 128);
            update();
        }
    });
    m_reaper.start(500);
    QTimer::singleShot(0, this, &TerminalView::restart);
}

TerminalView::~TerminalView()
{
    stopPty();
    if (m_vterm)
        vterm_free(m_vterm);
}

void TerminalView::restart()
{
    stopPty();
    if (m_vterm) {
        vterm_screen_reset(m_screen, 1);
        update();
    }
    startPty();
}

bool TerminalView::startPty()
{
    if (!m_vterm)
        return false;

    // Detect the user's real login shell, independent of Linux distribution.
    QByteArray shell;

    auto isUsableShell = [](const QByteArray &path) {
        return !path.isEmpty() &&
               QFileInfo(QString::fromLocal8Bit(path)).isFile() &&
               QFileInfo(QString::fromLocal8Bit(path)).isExecutable();
    };

    // 1. Environment-provided shell.
    const QByteArray envShell = qEnvironmentVariable("SHELL").toLocal8Bit();
    if (isUsableShell(envShell))
        shell = envShell;

    // 2. Shell configured for the current system user.
    if (shell.isEmpty()) {
        struct passwd *pw = getpwuid(getuid());
        if (pw && pw->pw_shell) {
            QByteArray accountShell(pw->pw_shell);
            if (isUsableShell(accountShell))
                shell = accountShell;
        }
    }

    // 3. Search common shells across Alpine, Debian, Ubuntu, Arch and others.
    static const char *candidates[] = {
        "/bin/ash", "/usr/bin/ash",
        "/bin/bash", "/usr/bin/bash",
        "/bin/dash", "/usr/bin/dash",
        "/bin/zsh", "/usr/bin/zsh",
        "/bin/sh", "/usr/bin/sh"
    };

    for (const char *candidate : candidates) {
        if (!shell.isEmpty())
            break;

        QByteArray path(candidate);
        if (isUsableShell(path))
            shell = path;
    }

    if (shell.isEmpty()) {
        qWarning() << "caspian-terminal: No usable shell found.";
        return false;
    }

    const QByteArray loginArg0 =
        "-" + QFileInfo(QString::fromLocal8Bit(shell)).fileName().toLocal8Bit();

    m_shellName = QFileInfo(QString::fromLocal8Bit(shell)).fileName();

    struct winsize ws {};
    ws.ws_row = static_cast<unsigned short>(m_rows);
    ws.ws_col = static_cast<unsigned short>(m_columns);

    const pid_t child = forkpty(&m_masterFd, nullptr, nullptr, &ws);
    if (child < 0) {
        qWarning() << "caspian-terminal: forkpty failed:" << strerror(errno);
        m_masterFd = -1;
        return false;
    }

    if (child == 0) {
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        setenv("TERM_PROGRAM", "caspian-terminal", 1);
        // argv[0] beginning with '-' starts the shell as a login shell.
        execl(shell.constData(), loginArg0.constData(),
              static_cast<char *>(nullptr));
        _exit(127);
    }

    m_pid = child;
    m_exited = false;
    const int flags = fcntl(m_masterFd, F_GETFL, 0);
    if (flags >= 0)
        fcntl(m_masterFd, F_SETFL, flags | O_NONBLOCK);

    m_notifier = new QSocketNotifier(m_masterFd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this]() { readPty(); });

    emit runningChanged();
    updatePtySize();
    forceActiveFocus();
    return true;
}

void TerminalView::stopPty()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
        delete m_notifier;
        m_notifier = nullptr;
    }

    if (m_masterFd >= 0) {
        close(m_masterFd);
        m_masterFd = -1;
    }

    if (m_pid > 0) {
        kill(-m_pid, SIGHUP);
        int status = 0;
        if (waitpid(m_pid, &status, WNOHANG) == 0) {
            kill(-m_pid, SIGTERM);
            usleep(30000);
            if (waitpid(m_pid, &status, WNOHANG) == 0) {
                kill(-m_pid, SIGKILL);
                waitpid(m_pid, &status, 0);
            }
        }
        m_pid = -1;
    }
    m_exited = true;
}

void TerminalView::readPty()
{
    if (m_masterFd < 0 || !m_vterm)
        return;

    char buffer[16384];
    bool changed = false;
    for (;;) {
        const ssize_t n = ::read(m_masterFd, buffer, sizeof(buffer));
        if (n > 0) {
            vterm_input_write(m_vterm, buffer, static_cast<size_t>(n));
            changed = true;
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        if ((n == 0 || (n < 0 && errno == EIO)) && m_notifier)
            m_notifier->setEnabled(false);
        break;
    }

    if (changed) {
        vterm_screen_flush_damage(m_screen);
        update();
    }
}

void TerminalView::writePty(const QByteArray &data)
{
    if (m_masterFd < 0 || data.isEmpty())
        return;

    qsizetype offset = 0;
    while (offset < data.size()) {
        const ssize_t n = ::write(m_masterFd, data.constData() + offset,
                                  static_cast<size_t>(data.size() - offset));
        if (n > 0) {
            offset += n;
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        break;
    }
}

void TerminalView::sendKeySequence(const QByteArray &sequence)
{
    writePty(sequence);
}

void TerminalView::pasteFromClipboard()
{
    if (QGuiApplication::clipboard())
        writePty(QGuiApplication::clipboard()->text().toUtf8());
    forceActiveFocus();
}

void TerminalView::clearScreen()
{
    sendKeySequence(QByteArray(1, char(0x0c)));
    forceActiveFocus();
}

void TerminalView::writeVTermReply(const QByteArray &data)
{
    writePty(data);
}

void TerminalView::updatePtySize()
{
    if (width() <= 0 || height() <= 0)
        return;

    QFontMetricsF fm(m_font);
    m_cellWidth = qMax<qreal>(1.0, fm.horizontalAdvance(QLatin1Char('M')));
    m_cellHeight = qMax<qreal>(1.0, fm.height());

    const int cols = qBound(20, int(width() / m_cellWidth), 500);
    const int rows = qBound(5, int(height() / m_cellHeight), 300);
    if (cols == m_columns && rows == m_rows)
        return;

    m_columns = cols;
    m_rows = rows;
    if (m_vterm)
        vterm_set_size(m_vterm, m_rows, m_columns);

    if (m_masterFd >= 0) {
        struct winsize ws {};
        ws.ws_row = static_cast<unsigned short>(m_rows);
        ws.ws_col = static_cast<unsigned short>(m_columns);
        ioctl(m_masterFd, TIOCSWINSZ, &ws);
        if (m_pid > 0)
            kill(m_pid, SIGWINCH);
    }
    update();
}

void TerminalView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    updatePtySize();
}

QColor TerminalView::terminalColor(const VTermColor &c, const QColor &fallback) const
{
    if (VTERM_COLOR_IS_DEFAULT_FG(&c) || VTERM_COLOR_IS_DEFAULT_BG(&c))
        return fallback;

    if (VTERM_COLOR_IS_RGB(&c))
        return QColor(c.rgb.red, c.rgb.green, c.rgb.blue);

    const int idx = c.indexed.idx;
    static const QRgb basic[16] = {
        qRgb(0,0,0), qRgb(205,49,49), qRgb(13,188,121), qRgb(229,229,16),
        qRgb(36,114,200), qRgb(188,63,188), qRgb(17,168,205), qRgb(229,229,229),
        qRgb(102,102,102), qRgb(241,76,76), qRgb(35,209,139), qRgb(245,245,67),
        qRgb(59,142,234), qRgb(214,112,214), qRgb(41,184,219), qRgb(255,255,255)
    };
    if (idx < 16)
        return QColor::fromRgb(basic[idx]);
    if (idx >= 232) {
        const int v = 8 + (idx - 232) * 10;
        return QColor(v, v, v);
    }
    const int n = idx - 16;
    const int levels[] = {0, 95, 135, 175, 215, 255};
    return QColor(levels[(n / 36) % 6], levels[(n / 6) % 6], levels[n % 6]);
}

QString TerminalView::cellText(const VTermScreenCell &cell) const
{
    char32_t chars[6] = {};
    int count = 0;
    for (int i = 0; i < 6 && cell.chars[i]; ++i)
        chars[count++] = static_cast<char32_t>(cell.chars[i]);
    if (count == 0)
        return QStringLiteral(" ");
    return QString::fromUcs4(chars, count);
}

void TerminalView::paint(QPainter *p)
{
    p->fillRect(boundingRect(), m_defaultBackground);
    if (!m_screen)
        return;

    p->setFont(m_font);
    p->setRenderHint(QPainter::TextAntialiasing, true);

    VTermPos cursor {};
    vterm_state_get_cursorpos(vterm_obtain_state(m_vterm), &cursor);

    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_columns; ++col) {
            VTermScreenCell cell {};
            if (!vterm_screen_get_cell(m_screen, VTermPos{row, col}, &cell))
                continue;

            const qreal x = col * m_cellWidth;
            const qreal y = row * m_cellHeight;
            QColor fg = terminalColor(cell.fg, m_defaultForeground);
            QColor bg = terminalColor(cell.bg, m_defaultBackground);

            if (cell.attrs.reverse)
                qSwap(fg, bg);

            const QRectF cellRect(x, y, m_cellWidth * qMax(1, int(cell.width)), m_cellHeight);
            if (bg != m_defaultBackground)
                p->fillRect(cellRect, bg);

            if (row == cursor.row && col == cursor.col && cell.width > 0) {
                p->setPen(QPen(QColor("#ffffff"), 1));
                p->drawRect(QRectF(x + 0.5, y + 0.5, m_cellWidth - 1, m_cellHeight - 1));
            }

            if (cell.width == 0)
                continue;

            if (cell.attrs.bold)
                fg = fg.lighter(125);
            p->setPen(fg);
            p->drawText(QPointF(x, y + p->fontMetrics().ascent()), cellText(cell));
        }
    }
}

void TerminalView::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Paste)) {
        pasteFromClipboard();
        e->accept();
        return;
    }
    if (e->matches(QKeySequence::Copy)) {
        // Copy is intentionally left to the desktop clipboard shortcut handler
        // until selection support is added; Ctrl+Shift+C remains available to apps.
        e->accept();
        return;
    }

    QByteArray seq;
    const int key = e->key();

    if (e->modifiers() & Qt::ControlModifier) {
        if (key >= Qt::Key_A && key <= Qt::Key_Z)
            seq.append(char((key - Qt::Key_A) + 1));
        else if (key == Qt::Key_Space)
            seq.append(char(0));
    } else {
        switch (key) {
        case Qt::Key_Return:
        case Qt::Key_Enter: seq = "\r"; break;
        case Qt::Key_Backspace: seq = QByteArray(1, char(0x7f)); break;
        case Qt::Key_Tab: seq = "\t"; break;
        case Qt::Key_Escape: seq = QByteArray(1, char(0x1b)); break;
        case Qt::Key_Up: seq = "\x1b[A"; break;
        case Qt::Key_Down: seq = "\x1b[B"; break;
        case Qt::Key_Right: seq = "\x1b[C"; break;
        case Qt::Key_Left: seq = "\x1b[D"; break;
        case Qt::Key_Home: seq = "\x1b[H"; break;
        case Qt::Key_End: seq = "\x1b[F"; break;
        case Qt::Key_Delete: seq = "\x1b[3~"; break;
        case Qt::Key_PageUp: seq = "\x1b[5~"; break;
        case Qt::Key_PageDown: seq = "\x1b[6~"; break;
        default:
            if (!e->text().isEmpty() && !(e->modifiers() & (Qt::AltModifier | Qt::MetaModifier)))
                seq = e->text().toUtf8();
            break;
        }
    }

    if (!seq.isEmpty())
        sendKeySequence(seq);
    e->accept();
}

void TerminalView::mousePressEvent(QMouseEvent *e)
{
    forceActiveFocus();
    QQuickPaintedItem::mousePressEvent(e);
}
