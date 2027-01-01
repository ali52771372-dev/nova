// AppLauncher.cpp - see AppLauncher.h
#include "AppLauncher.h"

#include "AppLifecycle.h"
#include "lifecycle/LifecycleCore.h"

#include "AppRegistrar.h"
#include "DesktopEntry.h"
#include "IconProvider.h"
#include <QIcon>

#include <QDir>
#include "AppUpdates.h"
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QProcess>
#include <QRegularExpression>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

AppLauncher::AppLauncher(QObject *parent)
    : QObject(parent)
{
    QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    if (dataHome.isEmpty())
        dataHome = QDir::homePath() + QStringLiteral("/.local/share");
    const QString userApps = dataHome + QStringLiteral("/applications");
    QDir().mkpath(userApps);
    m_appsWatcher.addPath(userApps);
    m_rescanTimer.setSingleShot(true);
    m_rescanTimer.setInterval(500);
    connect(&m_appsWatcher, &QFileSystemWatcher::directoryChanged,
            &m_rescanTimer, qOverload<>(&QTimer::start));
    connect(&m_rescanTimer, &QTimer::timeout, this, &AppLauncher::rescan);
}

void AppLauncher::removeSdkApp(const QString &desktopId)
{
    static const QRegularExpression re(
        QStringLiteral("^capp\\.([a-z0-9][a-z0-9._-]{1,63})\\.desktop$"));
    const auto m = re.match(desktopId);
    if (m.hasMatch())
        QProcess::startDetached(QStringLiteral("caspian"),
                                { QStringLiteral("remove"), m.captured(1) });
}

void AppLauncher::setSocketName(const QString &name)
{
    if (name == m_socketName)
        return;
    m_socketName = name;
    emit socketNameChanged();
}

void AppLauncher::setCompositorActive(bool on)
{
    if (on == m_compositorActive)
        return;
    m_compositorActive = on;
    emit compositorActiveChanged();
}

void AppLauncher::setLifecycle(AppLifecycle *lc)
{
    m_lifecycle = lc;
}

void AppLauncher::setXwaylandDisplay(const QString &d)
{
    m_xwaylandDisplay = d;
    // Re-publish session env so X11 clients spawned by the systemd wrapper also
    // see the new DISPLAY (the wrapper imports it on startup).
    if (m_compositorActive && !d.isEmpty())
        publishSessionEnv();
}

void AppLauncher::rescan()
{
    // XDG_DATA_HOME first, then XDG_DATA_DIRS in order (spec: first match
    // wins, so never overwrite an id we already have).
    QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    if (dataHome.isEmpty())
        dataHome = QDir::homePath() + QStringLiteral("/.local/share");
    const QString dirsValue = qEnvironmentVariableIsSet("XDG_DATA_DIRS")
        ? qEnvironmentVariable("XDG_DATA_DIRS")
        : QStringLiteral("/usr/local/share:/usr/share");

    QStringList searchDirs;
    searchDirs << dataHome;
    for (const QString &d : dirsValue.split(QLatin1Char(':'), Qt::SkipEmptyParts))
        searchDirs << d;

    QVariantList apps;
    // Two sets, on purpose:
    //   seenIds  - one row per desktop *file id* (spec: first match wins);
    //   seenKeys - one row per *program* (StartupWMClass, else the Exec command,
    //              else the display name). This is what guarantees that a user
    //              never sees the same app twice, whatever leftover launchers a
    //              previous version, a theme variant or a package left behind:
    //              the second and later entries for the same program are folded
    //              into the first one.
    QSet<QString> seenIds;
    QSet<QString> seenKeys;
    for (const QString &base : searchDirs) {
        const QDir dir(base + QStringLiteral("/applications"));
        if (!dir.exists())
            continue;
        // Desktop file id mirrors the relative path inside applications/
        // (subdirectories become dashes, e.g. "kde/foo.desktop" -> "kde-foo.desktop").
        QDirIterator it(dir, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            if (!path.endsWith(QLatin1String(".desktop")))
                continue;
            DesktopEntry entry;
            if (!entry.parse(path) || !entry.isApplication() || !entry.isDisplayable())
                continue;
            const QString rel = dir.relativeFilePath(path);
            const QString id = rel.split(QLatin1Char('/')).join(QLatin1Char('-'));
            if (seenIds.contains(id))
                continue;
            const QString name = entry.name();
            const QStringList keys = caspian::AppRegistrar::identityKeys(
                entry.startupWMClass(), entry.exec(), name);
            bool duplicate = false;
            for (const QString &k : keys)
                duplicate = duplicate || seenKeys.contains(k);
            if (duplicate)
                continue;
            seenIds.insert(id);
            for (const QString &k : keys)
                seenKeys.insert(k);
            apps.append(QVariantMap{
                { QStringLiteral("appId"), id },
                { QStringLiteral("desktopId"), id },
                { QStringLiteral("name"), name },
                { QStringLiteral("icon"), entry.icon() },
                { QStringLiteral("widget"), entry.widgetFile() },
                { QStringLiteral("widgetSize"), entry.widgetSize() },
                { QStringLiteral("live"), entry.liveFile() },
                { QStringLiteral("version"), entry.caspianVersion() },
                // remember where it came from: launch() must not guess
                { QStringLiteral("path"), path },
            });
        }
    }
    applyUpdates(apps);
    m_apps = apps;
    emit appsChanged();
}

// Update detection (see AppUpdates.h): a newer "<id>-<version>.capp" in a
// package folder is offered in All Apps. Installing it still happens in Files,
// with the usual confirmation.
QString AppLauncher::liveFileFor(const QString &desktopId) const
{
    for (const QVariant &v : m_apps) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("appId")).toString() == desktopId)
            return m.value(QStringLiteral("live")).toString();
    }
    return QString();
}

void AppLauncher::applyUpdates(QVariantList &apps) const
{
    const QStringList dirs = packageSearchDirs();
    for (int i = 0; i < apps.size(); ++i) {
        QVariantMap app = apps.at(i).toMap();
        const QString appId = app.value(QStringLiteral("appId")).toString();
        if (!appId.startsWith(QLatin1String("capp.")) || !appId.endsWith(QLatin1String(".desktop")))
            continue;
        const QString ident = appId.mid(5, appId.size() - 5 - 8);
        const AppUpdate u = findUpdate(ident, app.value(QStringLiteral("version")).toString(), dirs);
        app.insert(QStringLiteral("updateVersion"), u.version);
        app.insert(QStringLiteral("updatePath"), u.path);
        apps[i] = app;
    }
}

void AppLauncher::publishSessionEnv()
{
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (runtime.isEmpty())
        return;
    QSaveFile f(runtime + QStringLiteral("/caspian.env"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    QString body = QStringLiteral("WAYLAND_DISPLAY=%1\n"
                                  "XDG_CURRENT_DESKTOP=caspian-shell\n")
                       .arg(m_socketName);
    // Phase 5: once XWayland is up, publish DISPLAY so the systemd session
    // wrapper and D-Bus-activated X11 clients find it.
    if (!m_xwaylandDisplay.isEmpty())
        body += QStringLiteral("DISPLAY=%1\n").arg(m_xwaylandDisplay);
    f.write(body.toUtf8());
    f.commit();
    QFile::setPermissions(f.fileName(),
        QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}

QVariantMap AppLauncher::appMap(int row) const
{
    if (row < 0 || row >= m_apps.size())
        return {};
    return m_apps.at(row).toMap();
}


// ---------------------------------------------------------------- safe graphics
// Apps that showed a black window are remembered in safe-apps.txt (one desktop
// id per line) and started with software rendering from then on.
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

namespace {

QString safeAppsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
           + QStringLiteral("/caspian/safe-apps.txt");
}

// In-memory cache of safe-apps.txt, invalidated when the file's mtime changes.
// The old code re-opened and re-read the file on every launch/isSafeApp call;
// on slow eMMC that is a syscall pair per launch.
struct SafeAppsCache {
    QStringList ids;
    QDateTime mtime;
    bool valid = false;
};
SafeAppsCache &safeAppsCache()
{
    static SafeAppsCache c;
    return c;
}

QStringList readSafeApps()
{
    const QString path = safeAppsPath();
    QFileInfo info(path);
    SafeAppsCache &c = safeAppsCache();
    if (c.valid && info.lastModified() == c.mtime)
        return c.ids;                       // cache hit
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        c.ids.clear(); c.mtime = info.lastModified(); c.valid = true;
        return {};
    }
    c.ids = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    c.mtime = info.lastModified();
    c.valid = true;
    return c.ids;
}

void writeSafeApps(const QStringList &ids)
{
    QDir().mkpath(QFileInfo(safeAppsPath()).absolutePath());
    QFile f(safeAppsPath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        f.write(ids.join(QLatin1Char('\n')).toUtf8() + '\n');
    // Invalidate cache so the next read picks up the new contents/mtime.
    safeAppsCache().valid = false;
}

// Chromium based apps (Chrome, Electron, VS Code, Discord...) pick X11 unless
// told otherwise.
bool isChromiumLike(const QString &program)
{
    static const QRegularExpression re(QStringLiteral(
        "(chrom|electron|brave|vivaldi|opera|^code|codium|signal|discord|slack|teams|element|obsidian)"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(QFileInfo(program).fileName()).hasMatch();
}

} // namespace

bool AppLauncher::launch(const QString &desktopId)
{
    return launchImpl(desktopId, readSafeApps().contains(desktopId));
}

bool AppLauncher::launchSafe(const QString &desktopId)
{
    QStringList ids = readSafeApps();
    if (!ids.contains(desktopId)) {
        ids << desktopId;
        writeSafeApps(ids);
    }
    return launchImpl(desktopId, true);
}

bool AppLauncher::isSafeApp(const QString &desktopId) const
{
    return readSafeApps().contains(desktopId);
}

void AppLauncher::forgetSafeApp(const QString &desktopId)
{
    QStringList ids = readSafeApps();
    if (ids.removeAll(desktopId) > 0)
        writeSafeApps(ids);
}

bool AppLauncher::launchImpl(const QString &desktopId, bool forceSafe)
{
    for (int i = 0; i < m_apps.size(); ++i) {
        if (appMap(i).value(QStringLiteral("appId")).toString() == desktopId)
            return launchRow(i, forceSafe);
    }
    return false;
}

bool AppLauncher::hasIcon(const QString &name) const
{
    if (name.isEmpty())
        return false;
    // Only claim an icon we can actually load. QIcon::hasThemeIcon() reports
    // true for names the platform theme knows but cannot deliver a pixmap for,
    // which made QML request an unloadable image and log a warning per tile.
    return !IconProvider::findIconFile(name).isEmpty();
}

// ---- app lifecycle ----------------------------------------------------
// All heavy lifting now delegates to the Qt-free, unit-tested core in
// lifecycle/LifecycleCore.h: ProcessTree (children-first, O(descendants) on
// kernels with CONFIG_PROC_CHILDREN, single-scan fallback otherwise),
// ProcFs::readMemInfo (cached MemTotal), and the AppRegistry SIGCHLD reaper.
#include <QHash>
#include <csignal>
#include <unistd.h>

using namespace caspian::lifecycle;

// MemTotal never changes at runtime -> cache it once.
qint64 AppLauncher::totalMemoryKb() const
{
    static qint64 cached = -1;
    if (cached >= 0)
        return cached;
    ProcFs::MemInfo m = ProcFs::readMemInfo();
    cached = m.valid ? ProcFs::totalKb(m) : 0;
    return cached;
}

qint64 AppLauncher::availableMemoryKb() const
{
    ProcFs::MemInfo m = ProcFs::readMemInfo();
    return m.valid ? ProcFs::availableKb(m) : 0;
}

// Children-first ordering (descendants before root) so killing the list in
// order never orphans grandchildren. Replaces the old parent-first BFS that
// reparented survivors to init and left them un-reaped.
QList<qint64> AppLauncher::processTree(qint64 pid) const
{
    QList<qint64> out;
    if (pid <= 1 || pid == qint64(::getpid()))
        return out;
    auto desc = ProcessTree::descendants(static_cast<pid_t>(pid));   // children-first
    out.reserve(int(desc.size()) + 1);
    for (pid_t p : desc) out.append(p);
    out.append(pid);   // root last
    return out;
}

void AppLauncher::freezeProcess(qint64 pid, bool freeze)
{
    if (pid <= 1)
        return;
    // SIGSTOP/SIGCONT the whole tree in one pass (core handles ordering).
    ProcessTree::signalTree(static_cast<pid_t>(pid), freeze ? SIGSTOP : SIGCONT);
}

void AppLauncher::compressProcess(qint64 pid)
{
    if (pid <= 1 || qEnvironmentVariableIntValue("CASPIAN_NOCOMPRESS") == 1)
        return;
    const QString doas = QStandardPaths::findExecutable(QStringLiteral("doas"));
    const QString tool = QStandardPaths::findExecutable(QStringLiteral("caspian-compress"));
    if (doas.isEmpty() || tool.isEmpty())
        return;
    auto *p = new QProcess(this);
    p->setProcessChannelMode(QProcess::ForwardedChannels);   // result goes to the log
    connect(p, &QProcess::finished, p, &QObject::deleteLater);
    p->start(doas, { QStringLiteral("-n"), tool, QString::number(pid) });
}

void AppLauncher::killProcess(qint64 pid)
{
    if (pid <= 1)
        return;
    // Polite SIGTERM (1.5s grace) then SIGKILL, children first. The core's
    // AppRegistry (when wired via setLifecycle) reaps the resulting zombie via
    // the SIGCHLD self-pipe; if no registry is set, the OS still reaps because
    // terminateTree polls /proc/<pid> until exit (no lingering process).
    ProcessTree::terminateTree(static_cast<pid_t>(pid), 1500);
}

// Cached comma-separated env lists, split once instead of per call.
static const QStringList &nofreezeList()
{
    static QStringList list = qEnvironmentVariable("CASPIAN_NOFREEZE")
        .split(QLatin1Char(','), Qt::SkipEmptyParts);
    return list;
}
static const QStringList &nokillList()
{
    static QStringList list = qEnvironmentVariable("CASPIAN_NOKILL")
        .split(QLatin1Char(','), Qt::SkipEmptyParts);
    return list;
}

bool AppLauncher::freezeExempt(const QString &appId) const
{
    for (const QString &x : nofreezeList())
        if (x.trimmed().compare(appId, Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

bool AppLauncher::killExempt(const QString &appId) const
{
    for (const QString &x : nokillList())
        if (x.trimmed().compare(appId, Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

namespace {

QString findExecutable(const QString &name)
{
    if (name.isEmpty())
        return {};
    const QFileInfo info(name);
    if (info.isAbsolute() || name.contains(QLatin1Char('/')))
        return (info.exists() && info.isExecutable()) ? info.absoluteFilePath() : QString();
    return QStandardPaths::findExecutable(name);
}

void writeLaunchLog(const QString &message)
{
    QString state = qEnvironmentVariable("XDG_STATE_HOME");
    if (state.isEmpty())
        state = QDir::homePath() + QStringLiteral("/.local/state");
    const QString dirPath = state + QStringLiteral("/caspian-shell");
    if (!QDir().mkpath(dirPath))
        return;
    QFile file(dirPath + QStringLiteral("/launcher.log"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
    const QString line = QStringLiteral("%1 %2\n")
        .arg(QDateTime::currentDateTime().toString(Qt::ISODate), message);
    file.write(line.toUtf8());
}

struct TerminalCommand {
    QString program;
    QStringList arguments;
};

TerminalCommand terminalCommand(const QStringList &command)
{
    struct Candidate { const char *name; QStringList prefix; };
    const QList<Candidate> candidates = {
        {"kgx", {"--"}},
        {"gnome-terminal", {"--"}},
        {"mate-terminal", {"--"}},
        {"xfce4-terminal", {"--execute"}},
        {"konsole", {"-e"}},
        {"x-terminal-emulator", {"-e"}},
        {"foot", {"-e"}},
        {"kitty", {"-e"}},
        {"alacritty", {"-e"}},
        {"wezterm", {"start", "--"}},
        {"xterm", {"-e"}}
    };

    for (const Candidate &candidate : candidates) {
        const QString executable = QStandardPaths::findExecutable(
            QString::fromLatin1(candidate.name));
        if (executable.isEmpty())
            continue;
        TerminalCommand result;
        result.program = executable;
        result.arguments = candidate.prefix;
        result.arguments.append(command);
        return result;
    }
    return {};
}

} // namespace

bool AppLauncher::launchAt(int row)
{
    const QString id = appMap(row).value(QStringLiteral("appId")).toString();
    return launchRow(row, readSafeApps().contains(id));
}

bool AppLauncher::launchRow(int row, bool forceSafe)
{
    const QVariantMap app = appMap(row);
    if (app.isEmpty())
        return false;

    const QString id = app.value(QStringLiteral("appId")).toString();
    DesktopEntry entry;
    if (!entry.parse(app.value(QStringLiteral("path")).toString())) {
        writeLaunchLog(QStringLiteral("ERROR %1: cannot parse desktop entry").arg(id));
        return false;
    }

    // Honour TryExec: desktop launchers must not appear to launch when their
    // required executable is not installed.
    if (!entry.tryExec().isEmpty() && findExecutable(entry.tryExec()).isEmpty()) {
        writeLaunchLog(QStringLiteral("ERROR %1: TryExec not found: %2")
                       .arg(id, entry.tryExec()));
        return false;
    }

    QStringList command = entry.execArgv();
    if (command.isEmpty()) {
        writeLaunchLog(QStringLiteral("ERROR %1: empty Exec command").arg(id));
        return false;
    }

    const QString executable = findExecutable(command.first());
    if (executable.isEmpty()) {
        writeLaunchLog(QStringLiteral("ERROR %1: executable not found: %2")
                       .arg(id, command.first()));
        return false;
    }
    command[0] = executable;

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("XDG_CURRENT_DESKTOP"), QStringLiteral("caspian-shell"));
    if (m_compositorActive) {
        // Prefer this compositor's Wayland socket. GTK can fall back to X11
        // only when an external XWayland DISPLAY is explicitly configured.
        env.insert(QStringLiteral("WAYLAND_DISPLAY"), m_socketName);
        env.insert(QStringLiteral("XDG_SESSION_TYPE"), QStringLiteral("wayland"));
        env.insert(QStringLiteral("XDG_CURRENT_DESKTOP"), QStringLiteral("caspian-shell"));
        env.insert(QStringLiteral("XDG_SESSION_DESKTOP"), QStringLiteral("caspian-shell"));
        env.insert(QStringLiteral("GDK_BACKEND"), QStringLiteral("wayland,x11"));
        // Let Qt select its Wayland platform plugin from WAYLAND_DISPLAY.
        // An inherited QT_QPA_PLATFORM=xcb from the login desktop would
        // otherwise send the client to the wrong display server.
        env.remove(QStringLiteral("QT_QPA_PLATFORM"));
        env.insert(QStringLiteral("MOZ_ENABLE_WAYLAND"), QStringLiteral("1"));
        // More toolkits that otherwise guess X11, plus a stall that GTK apps
        // suffer when no accessibility bus exists.
        env.insert(QStringLiteral("ELECTRON_OZONE_PLATFORM_HINT"), QStringLiteral("wayland"));
        env.insert(QStringLiteral("CLUTTER_BACKEND"), QStringLiteral("wayland"));
        env.insert(QStringLiteral("ELM_DISPLAY"), QStringLiteral("wl"));
        env.insert(QStringLiteral("NO_AT_BRIDGE"), QStringLiteral("1"));
        env.insert(QStringLiteral("QT_WAYLAND_DISABLE_WINDOWDECORATION"), QStringLiteral("1"));
        env.insert(QStringLiteral("_JAVA_AWT_WM_NONREPARENTING"), QStringLiteral("1"));
        if (forceSafe || qEnvironmentVariableIntValue("CASPIAN_SAFE_GRAPHICS") == 1) {
            // No GPU buffer sharing: every toolkit draws into shared memory.
            env.insert(QStringLiteral("GSK_RENDERER"), QStringLiteral("cairo"));
            env.insert(QStringLiteral("LIBGL_ALWAYS_SOFTWARE"), QStringLiteral("1"));
            env.insert(QStringLiteral("QT_QUICK_BACKEND"), QStringLiteral("software"));
            env.insert(QStringLiteral("WEBKIT_DISABLE_COMPOSITING_MODE"), QStringLiteral("1"));
            env.insert(QStringLiteral("WEBKIT_DISABLE_DMABUF_RENDERER"), QStringLiteral("1"));
            env.insert(QStringLiteral("MOZ_WEBRENDER"), QStringLiteral("0"));
            env.insert(QStringLiteral("MOZ_DISABLE_RDD_SANDBOX"), QStringLiteral("1"));
        }

        // Never leak the host desktop's X11 display into a standalone shell.
        // Phase 5: when the compositor-managed XWayland is up, m_xwaylandDisplay
        // holds its ":N" and X11 clients connect to it; otherwise DISPLAY is
        // stripped so X11 clients fail loudly instead of opening on the host.
        if (m_xwaylandDisplay.isEmpty())
            env.remove(QStringLiteral("DISPLAY"));
        else
            env.insert(QStringLiteral("DISPLAY"), m_xwaylandDisplay);
    }

    QString program = command.takeFirst();
    QStringList arguments = command;
    if (m_compositorActive && isChromiumLike(program)) {
        bool hasOzone = false;
        for (const QString &a : std::as_const(arguments))
            if (a.startsWith(QStringLiteral("--ozone-platform"))) hasOzone = true;
        if (!hasOzone)
            arguments.prepend(QStringLiteral("--ozone-platform=wayland"));
        if (forceSafe && !arguments.contains(QStringLiteral("--disable-gpu")))
            arguments.prepend(QStringLiteral("--disable-gpu"));
    }
    if (entry.runsInTerminal()) {
        const TerminalCommand terminal = terminalCommand(QStringList{program} + arguments);
        if (terminal.program.isEmpty()) {
            writeLaunchLog(QStringLiteral("ERROR %1: Terminal=true but no terminal emulator was found")
                           .arg(id));
            return false;
        }
        program = terminal.program;
        arguments = terminal.arguments;
    }

    const QString workingDir = entry.workingDir().isEmpty()
        ? QDir::homePath() : entry.workingDir();
    // Use the instance API: unlike the static startDetached overload, this
    // carries the per-application environment assembled above. This was the
    // key 0.6 bug: env was prepared and logged, but never passed to the child.
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    process.setWorkingDirectory(workingDir);
    process.setProcessEnvironment(env);

    qint64 pid = 0;
    const bool started = process.startDetached(&pid);
    if (!started) {
        writeLaunchLog(QStringLiteral("ERROR %1: failed to start %2 %3 error=%4")
                       .arg(id, program, arguments.join(QLatin1Char(' ')),
                            process.errorString()));
        return false;
    }

    // The pid is NOT registered here: the Wayland surface (created moments
    // later) may be owned by a different process than this launch pid (D-Bus
    // activation, wrapper scripts, portal proxies). Main.qml registers the
    // REAL running pid (surface.client.processId) with AppLifecycle in
    // onToplevelCreated, which is the correct pid for freeze/kill/leak
    // tracking. The SIGCHLD reaper still collects this launch pid (and every
    // other child) via waitpid(-1), so no zombie is left either way.
    writeLaunchLog(QStringLiteral("STARTED%8 %1 pid=%2 command=%3 %4 DISPLAY=%5 WAYLAND_DISPLAY=%6 XDG_SESSION_TYPE=%7")
                   .arg(id).arg(pid).arg(program, arguments.join(QLatin1Char(' ')),
                        env.value(QStringLiteral("DISPLAY")),
                        env.value(QStringLiteral("WAYLAND_DISPLAY")),
                        env.value(QStringLiteral("XDG_SESSION_TYPE")),
                        forceSafe ? QStringLiteral("(safe-graphics)") : QString()));
    emit launched(id, app.value(QStringLiteral("name")).toString());
    return true;
}
