// main.cpp - entry point for the CASPIAN shell
//
// Two run modes:
//   caspian-shell          -> compositor mode: this process IS the Wayland
//                          display server (loads src/qml/Main.qml)
//   caspian-shell --demo   -> demo mode: the shell UI runs inside an ordinary
//                          window (loads src/qml/Demo.qml). Used for
//                          development on a desktop and in headless CI.
//
// Environment knobs:
//   QT_QPA_PLATFORM=wayland|offscreen|...   normal Qt platform selection
//   QT_QUICK_BACKEND=software               CPU rasterizer (fallback for
//                                           devices without a usable GPU)
//   QT_QUICK_CONTROLS_STYLE=...             override the Controls style

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QDirIterator>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickItem>
#include <QQuickWindow>
#include "core/AppLifecycle.h"
#include "core/AppRegistrar.h"
#include "core/IconProvider.h"
#include "core/ThumbStore.h"
#include "core/NotificationServer.h"
#include "core/LiveTileService.h"
#include "core/XWaylandManager.h"
#include "core/Xwm.h"          // XIconProvider (image://xicon/<winId>)
#include "core/XSurfaceItem.h" // XSurfaceItem QML type (runtime-registered)
#include "core/lifecycle/LifecycleCore.h"
#include <QQmlEngine>          // qmlRegisterType
#include <QFontDatabase>       // bundled Selawik faces
#include <QTimer>
#include <QImage>
#include <QUrl>

// ---------------------------------------------------------------------------
// Device profile: how much RAM this box really has. The shell is tuned for a
// 2 GB phone/board; above that the same build simply uses more effects.
// Published to QML as startupMemTotalMb / startupLowRam (Theme.lowRam), so the
// UI can drop the expensive parts instead of guessing from a screen size.
static int totalRamMb()
{
    const caspian::lifecycle::ProcFs::MemInfo m = caspian::lifecycle::ProcFs::readMemInfo();
    if (!m.valid)
        return 0;
    return int(caspian::lifecycle::ProcFs::totalKb(m) / 1024);
}

// ---------------------------------------------------------------------------
// qt_add_qml_module / qt_add_resources decide the resource prefix themselves
// (it moves between Qt versions and follows PREFIX/BASE), so hardcoding
// ":/fonts/x.ttf" or "qrc:/qt/qml/..." is how a release build ends up with
// missing fonts and a blank window. Look the file up in the compiled-in
// resource tree by its trailing path instead.
static QString findInQrc(const QString &suffix)
{
    QDirIterator it(QStringLiteral(":/"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (path.endsWith(suffix, Qt::CaseInsensitive))
            return path;
    }
    return QString();
}

static void dumpQrcRoot()
{
    QDirIterator it(QStringLiteral(":/"), QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::NoIteratorFlags);
    QStringList dirs;
    while (it.hasNext())
        dirs << it.next();
    qWarning("caspian-shell: qrc roots: %s", qPrintable(dirs.join(QStringLiteral(", "))));
}

// ---------------------------------------------------------------------------
// The Windows Phone face: Selawik (SIL OFL 1.1), bundled as a Qt resource.
// It is metric-compatible with Segoe UI, so headings, tiles and the lock clock
// keep Segoe's proportions on devices that ship neither Segoe nor Open Sans.
// Missing glyphs (Persian, CJK) fall back per character to the system font;
// nothing breaks, the shell text just stays Segoe-shaped.
static void registerBundledFonts()
{
    static const char *const faces[] = {
        "Selawik-Light.ttf", "Selawik-Regular.ttf",
        "Selawik-Semibold.ttf", "Selawik-Bold.ttf",
    };
    int loaded = 0;
    for (const char *f : faces) {
        const QString path = findInQrc(QStringLiteral("/") + QLatin1String(f));
        if (path.isEmpty()) {
            qWarning("caspian-shell: bundled font not in the resource tree: %s", f);
            continue;
        }
        if (QFontDatabase::addApplicationFont(path) >= 0) {
            ++loaded;
        } else {
            qWarning("caspian-shell: Qt refused the bundled font %s", qPrintable(path));
        }
    }
    if (loaded == 0)
        dumpQrcRoot();
    else
        qInfo("caspian-shell: %d bundled Selawik faces registered", loaded);
}

// ---------------------------------------------------------------------------
// The shell's QML entry point, wherever the module actually put it.
static QUrl shellQmlUrl(const QString &name)
{
    const QString exact = findInQrc(QStringLiteral("/src/qml/") + name);
    if (!exact.isEmpty())
        return QUrl(QStringLiteral("qrc") + exact);
    const QString any = findInQrc(QStringLiteral("/") + name);
    if (!any.isEmpty())
        return QUrl(QStringLiteral("qrc") + any);
    dumpQrcRoot();
    return QUrl(QStringLiteral("qrc:/qt/qml/caspian/shell/src/qml/") + name);
}

// Decide render-loop / backend tuning BEFORE QGuiApplication is constructed
// (these env vars are read during platform plugin init). On a <= 768 MB device
// the threaded render loop's extra GL context and the default OpenGL backend
// cost real RAM and stutter; the "basic" software-friendly loop is lighter.
static void tuneForLowRam()
{
    caspian::lifecycle::ProcFs::MemInfo m = caspian::lifecycle::ProcFs::readMemInfo();
    const qint64 totalKb = m.valid ? caspian::lifecycle::ProcFs::totalKb(m) : 0;
    // 768 MB threshold: a 512 MB Pi plus its firmware/VC leaves < 768 MB usable.
    if (totalKb > 0 && totalKb <= 768 * 1024) {
        // "basic" = single-threaded scene graph; one GL context, no raster thread.
        if (qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP"))
            qputenv("QSG_RENDER_LOOP", "basic");
    }
}


// One launcher per app, written to ~/.local/share/applications at every start
// (with the absolute path of the binaries next to the shell, so the apps show
// up in Start without running `cmake --install`), plus removal of every
// CASPIAN-owned launcher that is not canonical - old names and the per-theme
// dark/light pairs that made each app appear twice. See AppRegistrar.h.
static void registerSystemApps()
{
    const QString removed = caspian::AppRegistrar::sync(
        QCoreApplication::applicationDirPath()).join(QStringLiteral(", "));
    if (!removed.isEmpty())
        qInfo("caspian-shell: removed %lld obsolete launcher(s): %s",
              static_cast<long long>(removed.count(QStringLiteral(", ")) + 1),
              qUtf8Printable(removed));
}

int main(int argc, char *argv[])
{
    // Low-RAM render tuning must happen before QGuiApplication is constructed.
    tuneForLowRam();

    // No raster threads beyond what we have cores for; keep memory low.
    QGuiApplication app(argc, argv);

    // TopBar.qml reads /sys/class/power_supply/BAT0/capacity via XHR.
    // Qt 6 blocks file:// XHR by default; we own the whole QML surface in
    // this process, so enabling reads here is safe.
    qputenv("QML_XHR_ALLOW_FILE_READ", "1");
    app.setOrganizationName(QStringLiteral("caspian"));
    app.setApplicationName(QStringLiteral("caspian-shell"));
    app.setApplicationVersion(QStringLiteral("2.0.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("tile-based mobile shell for Wayland"));
    parser.addHelpOption();
    parser.addVersionOption();
    // Demo mode: run the UI without creating a Wayland display server.
    QCommandLineOption demoOption(QStringLiteral("demo"),
        QStringLiteral("Run the shell UI in a plain window (no compositor)"));
    parser.addOption(demoOption);
    // In demo mode, render a fake fullscreen phone screen inside the window.
    QCommandLineOption sizeOption(QStringLiteral("demo-size"),
        QStringLiteral("Demo window size, e.g. 720x1280"),
        QStringLiteral("size"), QStringLiteral("480x854"));
    parser.addOption(sizeOption);
    // CI helper: grab the window to a PNG after the UI settled, then quit.
    QCommandLineOption shotOption(QStringLiteral("screenshot"),
        QStringLiteral("Save a screenshot to <file> and exit (demo/CI)"),
        QStringLiteral("file"));
    parser.addOption(shotOption);
    // CI/screenshot helper: open a named surface on start (start, apps, settings,
    // lock, actioncenter, widgets). Screenshots of every screen, reproducibly.
    QCommandLineOption demoViewOption(QStringLiteral("demo-view"),
        QStringLiteral("Open <view> on start (start|apps|settings|lock|actioncenter|widgets|folder)"),
        QStringLiteral("view"));
    parser.addOption(demoViewOption);
    QCommandLineOption wpOption(QStringLiteral("wallpaper"),
        QStringLiteral("Set the Start screen wallpaper to <file> (saved)"),
        QStringLiteral("file"));
    parser.addOption(wpOption);
    QCommandLineOption socketOption(QStringLiteral("socket"),
        QStringLiteral("Wayland socket name to create (default wayland-0)"),
        QStringLiteral("name"), QStringLiteral("wayland-0"));
    parser.addOption(socketOption);
    // Skip the (visual-only) lock screen at startup.
    QCommandLineOption noLockOption(QStringLiteral("no-lock"),
        QStringLiteral("Do not show the lock screen at startup"));
    parser.addOption(noLockOption);
    parser.process(app);

    // Qt Quick Controls style. qqc2-desktop-style (the KDE one) is the
    // lightest choice on a Kirigami device; Material is the fallback that
    // ships inside Qt itself.
    const QString style = qEnvironmentVariable("QT_QUICK_CONTROLS_STYLE");
    if (style.isEmpty())
        QQuickStyle::setStyle(QStringLiteral("Material"));

    registerSystemApps();
    registerBundledFonts();

    // RAM profile published to QML (Theme.lowRam / Theme.memTotalMb).
    const int memMb = totalRamMb();
    const bool lowRam = memMb > 0 && memMb <= 2560;

    QQmlApplicationEngine engine;
    // Register XSurfaceItem into caspian.shell at runtime. It is NOT declared with
    // QML_ELEMENT because a QQuickItem subclass marked QML_ELEMENT was breaking
    // Qt6's AUTOMOC JSON-extraction step (shell syntax error). Runtime
    // registration into the same URI is robust and avoids that step; Main.qml
    // (which does `import caspian.shell`) resolves the type at instantiation.
    // Qt >= 6.5 no longer searches "qrc:/" for modules, but this project's
    // QML module lives at :/caspian/shell (old resource-prefix policy). Without
    // this its qmldir is not found: Theme (a singleton) and Shell resolve to
    // nothing and Main.qml fails with "CASPIAN.Shell is not a type".
    engine.addImportPath(QStringLiteral("qrc:/"));
    auto *liveTileService = new LiveTileService(&app);
    engine.rootContext()->setContextProperty(QStringLiteral("LiveTiles"),
                                             liveTileService);
    // Smart memory manager / Caspian app lifecycle. Exposed to QML as
    // AppLifecycle; Main.qml wires it into the AppLauncher singleton
    // (AppLauncher.setLifecycle(AppLifecycle)) and calls AppLifecycle.init().
    auto *appLifecycle = new AppLifecycle(&app);
    // Sample immediately (not only on the compositor path): the Settings >
    // Memory section must show real figures in demo/screenshot runs too.
    appLifecycle->init();
    engine.rootContext()->setContextProperty(QStringLiteral("AppLifecycle"),
                                             appLifecycle);
    // Compositor-managed Xwayland supervisor (Phase 5). Opt-in via
    // CASPIAN_XWAYLAND=1; Main.qml starts it and publishes its display to
    // AppLauncher so X11 clients get DISPLAY=:N instead of failing.
    auto *xwayland = new XWaylandManager(&app);
    engine.rootContext()->setContextProperty(QStringLiteral("XWaylandManager"),
                                             xwayland);
    // In standalone shell mode, provide the freedesktop notification service
    // when QtDBus is available. Demo mode must not replace the host daemon.
    if (!parser.isSet(demoOption)) {
        auto *notificationServer = new NotificationServer(&app);
        engine.rootContext()->setContextProperty(QStringLiteral("NotificationServer"),
                                                 notificationServer);
    }
    // image://appicon/<Icon= value>[?mono]  (the engine owns the provider)
    engine.addImageProvider(QStringLiteral("appicon"), new IconProvider);
    engine.addImageProvider(QStringLiteral("thumb"), new ThumbProvider);
    // image://xicon/<winId> — serves each tracked X11 window's _NET_WM_ICON
    // to the task switcher (model role iconUrl). Needs the XWM's window model.
    engine.addImageProvider(QStringLiteral("xicon"),
                            new XIconProvider(xwayland->windows()));

    // Fail loudly on QML errors instead of showing a blank screen.
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    const QString demoSize = parser.value(sizeOption);
    engine.rootContext()->setContextProperty(QStringLiteral("demoSizeStr"), demoSize);
    // --socket <name>: needed when nested inside another compositor that
    // already owns wayland-0
    // CASPIAN_NO_HW_INTEGRATION=1 turns off the compositor's GPU buffer sharing
    // (wl_drm/dmabuf); clients then fall back to shared memory.
    engine.rootContext()->setContextProperty(QStringLiteral("startupHwIntegration"),
                                             qEnvironmentVariableIntValue("CASPIAN_NO_HW_INTEGRATION") != 1);
    // CASPIAN_ANIM_SCALE=0 disables non-essential animations (turnstile, tile flip)
    // on weak GPUs that stutter. Theme.animationScale reads this.
    {
        bool ok = false;
        const qreal animScale = qEnvironmentVariable("CASPIAN_ANIM_SCALE").toDouble(&ok);
        // On a 2 GB device full-length motion competes with the compositor for
        // frames; 0.75 keeps every transition recognisable but shorter. An
        // explicit CASPIAN_ANIM_SCALE always wins (0 = instant, 1 = full).
        const qreal def = lowRam ? 0.75 : 1.0;
        engine.rootContext()->setContextProperty(QStringLiteral("startupAnimScale"),
                                                 ok ? QVariant(animScale) : QVariant(def));
    }
    engine.rootContext()->setContextProperty(QStringLiteral("startupMemTotalMb"), memMb);
    engine.rootContext()->setContextProperty(QStringLiteral("startupLowRam"), lowRam);
    engine.rootContext()->setContextProperty(QStringLiteral("startupSocket"),
                                             parser.value(socketOption));
    // --no-lock: Shell.qml skips the lock screen when this is true
    engine.rootContext()->setContextProperty(QStringLiteral("startupDemoView"),
                                             parser.isSet(demoViewOption)
                                                 ? parser.value(demoViewOption) : QString());
    engine.rootContext()->setContextProperty(QStringLiteral("startupNoLock"),
                                             parser.isSet(noLockOption));
    // --wallpaper <file>: applied (and saved) by Shell.qml at startup
    engine.rootContext()->setContextProperty(QStringLiteral("startupWallpaper"),
                                             parser.value(wpOption));

    if (parser.isSet(demoOption)) {
        engine.load(shellQmlUrl(QStringLiteral("Demo.qml")));
    } else {
        // Compositor mode. QtWayland.Compositor is loaded lazily by Main.qml
        // so that demo builds of the same binary never pull it in.
        engine.load(shellQmlUrl(QStringLiteral("Main.qml")));
    }
    if (engine.rootObjects().isEmpty())
        return 1;


    // Compositor mode: shell + clients share one GL context; keep the window
    // always fullscreen on device. setPersistentSceneGraph(true) keeps each
    // app item's scene-graph subtree alive across hide/show (app switching),
    // so toggling visible does not rebuild GL subtrees (visible stutter on
    // weak hardware without this).
    for (QObject *obj : engine.rootObjects()) {
        if (auto *wnd = qobject_cast<QQuickWindow *>(obj)) {
            wnd->setPersistentGraphics(true);
            wnd->setPersistentSceneGraph(true);
        }
    }

    if (parser.isSet(shotOption)) {
        const QString shotPath = parser.value(shotOption);
        QTimer::singleShot(1500, &app, [&engine, shotPath]() {
            for (QObject *obj : engine.rootObjects()) {
                if (auto *wnd = qobject_cast<QQuickWindow *>(obj)) {
                    wnd->grabWindow().save(shotPath);
                    break;
                }
            }
            QCoreApplication::quit();
        });
    }

    const int rc = app.exec();

    // Shutdown order: Qt's compositor destroys the WaylandOutput before the
    // client WaylandQuickItems that are still registered on it, which
    // crashes in ~QWaylandView (QWaylandOutputPrivate::removeView). Delete
    // the client items first, while the output is still alive.
    for (QObject *obj : engine.rootObjects()) {
        const auto items = obj->findChildren<QQuickItem *>();
        for (QQuickItem *item : items) {
            if (item->inherits("QWaylandQuickItem"))
                delete item;
        }
    }
    return rc;
}
