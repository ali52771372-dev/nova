// Main.qml - compositor mode root. This process IS the Wayland server.
//
// Structure:
//   Window
//    +-- WaylandCompositor (socket, seat, outputs, xdg-shell)
//    +-- appArea (client surfaces live here, between status bar and nav bar)
//    +-- Shell (top bar, start menu, action center - overlays on top)
//
// Clients speak xdg-shell (every modern toolkit). Apps are always
// maximized to appArea (phone style); only xdg popups are positioned
// transiently. The Shell never paints an opaque layer over appArea while a
// client is visible (compositorMode: true).
import QtQuick
import caspian.shell as CASPIAN
import caspian.shell
import QtWayland.Compositor
import QtWayland.Compositor.XdgShell


Window {
    id: root

    width: 720
    height: 1280
    visible: true
    color: Theme.background

    // The topmost client surface item, or null.
    property var currentApp: null
    // Number of live toplevel clients; drives Start <-> app switching.
    property int appCount: 0

    // All open windows, most recently used first. Background apps are hidden
    // (so their clients stop getting frame callbacks) but stay alive in RAM
    // until closed from the task switcher (long-press Back).
    property var appItems: []
    property int nextTaskId: 1
    property int zTop: 1

    // ---- X11 (XWayland) windows: tracked by the standalone XWM ----
    // X11 toplevels run side-by-side with Wayland apps: they render in appArea
    // via XSurfaceItem, appear in the task switcher, and their pids are
    // registered with the RAM manager so freeze/kill applies to them too.
    property var xWindows: []          // task descriptors for X11 toplevels
    property var xRegistered: ({})     // winId -> appId, for unregister on close
    property int currentXWin: 0        // focused X window id, 0 if none
    readonly property int xTaskBase: 1000000   // X task ids offset from Wayland

    function itemById(id) {
        for (const it of appItems)
            if (it.taskId === id)
                return it
        return null
    }
    // Resolve the xdg app_id for an item; fall back to a synthetic id keyed by
    // pid so even clients that never set app_id are tracked by the registry.
    function appIdOf(it) {
        if (it && it.toplevel && it.toplevel.appId && it.toplevel.appId.length)
            return it.toplevel.appId
        return it && it.pid > 0 ? ("pid:" + it.pid) : ""
    }
    // Register the running surface's pid with the smart memory manager. Called
    // on toplevel creation and again if app_id arrives later. Honors the
    // CASPIAN_NOFREEZE / CASPIAN_NOKILL exemption lists.
    function registerSurface(it) {
        if (!it || it.pid <= 1)
            return
        const appId = appIdOf(it)
        if (!appId.length)
            return
        const nf = AppLauncher.freezeExempt(appId)
        const nk = AppLauncher.killExempt(appId) || nf
        AppLifecycle.registerApp(appId, it.pid, nf, nk)
    }
    function findRunning(desktopId) {
        const base = desktopId.replace(/\.desktop$/i, "").toLowerCase()
        for (const it of appItems)
            if (!it.closing && it.toplevel && it.toplevel.appId
                && it.toplevel.appId.toLowerCase() === base)
                return it
        return null
    }
    function refreshTasks() {
        const t = []
        for (const it of appItems) {
            if (it.closing)
                continue
            t.push({ id: it.taskId,
                     title: (it.toplevel && it.toplevel.title) ? it.toplevel.title
                            : ((it.toplevel && it.toplevel.appId) ? it.toplevel.appId : qsTr("App")),
                     appId: it.toplevel ? it.toplevel.appId : "",
                     thumb: it.thumbVersion > 0 ? "image://thumb/" + it.taskId + "?" + it.thumbVersion : "",
                     current: it === currentApp })
        }
        for (const x of xWindows)
            t.push(x)
        shell.tasks = t
    }

    // Rebuild the X11 window list from the XWM's model. Called whenever the
    // XWM emits windowsChanged (model reset). Registers each X app's pid with
    // the RAM manager (so X11 apps are subject to freeze/kill like Wayland
    // ones) and unregisters ones that have gone away.
    function refreshXWindows() {
        const list = XWaylandManager.windows.toVariantList()
        const seen = ({})
        const t = []
        let focused = 0
        for (let i = 0; i < list.length; ++i) {
            const w = list[i]
            seen[w.winId] = true
            const synthetic = ("pid:" + w.pid)
            const appId = (w.appId && w.appId.length) ? w.appId : synthetic
            if (w.pid > 1)
                AppLifecycle.registerApp(appId, w.pid, false, false)
            xRegistered[w.winId] = appId
            if (w.focused)
                focused = w.winId
            t.push({ id: w.winId + xTaskBase,
                     winId: w.winId,
                     title: (w.title && w.title.length) ? w.title
                            : (appId !== synthetic ? appId : qsTr("App")),
                     appId: appId,
                     pid: w.pid,
                     thumb: "",
                     current: w.winId === currentXWin,
                     isX: true })
        }
        // unregister X apps that have closed
        for (const wid in xRegistered) {
            if (!seen[wid]) {
                AppLifecycle.unregisterApp(xRegistered[wid])
                delete xRegistered[wid]
            }
        }
        if (t.length > xWindows.length)
            endLaunch()
        xWindows = t
        if (focused)
            currentXWin = focused
        else if (currentXWin && !seen[currentXWin])
            currentXWin = 0
        refreshTasks()
    }
    // Bring an X11 window to the foreground (from the task switcher or when
    // the XWM focuses a newly-mapped window).
    function activateX(winId) {
        if (!winId)
            return
        endLaunch()
        currentXWin = winId
        // hide Wayland apps while an X window is front
        for (const it of appItems)
            it.visible = false
        currentApp = null
        XWaylandManager.xwm.focusWindow(winId)
        shell.startVisible = false
        shell.closeActionCenter()
        refreshTasks()
    }
    function closeX(winId) {
        XWaylandManager.xwm.closeWindow(winId)
        if (currentXWin === winId) {
            currentXWin = 0
            shell.startVisible = true
        }
        // refreshXWindows fires from the model reset (DestroyNotify) and
        // unregisters the pid; refreshTasks updates the switcher.
    }
    // Remember what an app looked like when the user left it.
    function captureThumb(item, done) {
        if (!item || !item.visible || item.width < 1 || item.height < 1) {
            if (done) done()
            return
        }
        const started = item.grabToImage(function (res) {
            if (res && res.image) {
                ThumbStore.put(item.taskId, res.image)
                item.thumbVersion += 1
                root.refreshTasks()
            }
            if (done) done()
        }, Qt.size(Math.max(1, Math.round(item.width / 3)),
                   Math.max(1, Math.round(item.height / 3))))
        if (!started && done)
            done()
    }
    // Home is a real background transition. Keep clients alive for Task View,
    // but detach them from the visible app stack. The active surface gets a
    // short capture window for its thumbnail; a newly activated app hides all
    // other surfaces immediately, so the old app can never resurface over it.
    function suspendAppsForStart() {
        const active = currentApp
        if (active && active.visible) {
            hideLater.target = active
            hideLater.needsThumb = true
            hideLater.restart()
        } else {
            hideLater.stop()
            hideLater.target = null
        }

        for (const it of appItems) {
            if (it && it !== active)
                it.visible = false
        }

        currentApp = null
        refreshTasks()
    }
    // Bring one window to the front, hide the others, give it the keyboard.
    Timer {
        id: hideLater
        // after Start's entrance has finished: reading the picture of the app
        // back from the GPU stalls a small machine, so never during motion
        interval: 600
        property var target: null
        property bool needsThumb: false
        onTriggered: {
            const item = target
            target = null
            if (!item || item === root.currentApp)
                return
            if (!needsThumb) {
                item.visible = false
                return
            }
            root.captureThumb(item, function () {
                if (item !== root.currentApp)
                    item.visible = false
            })
        }
    }
    function activate(item) {
        if (!item)
            return
        // picture of the app we are leaving (skipped when Start already took it);
        // keep it visible for a moment so the grab can render it
        const prev = currentApp
        const grabPrev = prev && prev !== item && prev.visible && !shell.startVisible
        if (grabPrev)
            captureThumb(prev)
        for (const it of appItems) {
            if (it === item)
                continue
            if (it === prev && grabPrev) {
                hideLater.target = it
                hideLater.needsThumb = false
                hideLater.restart()
            } else {
                it.visible = false
            }
        }
        if (item.ready)
            endLaunch()
        thaw(item)
        item.lastActive = Date.now()
        item.visible = true
        item.z = ++zTop
        appItems = [item].concat(appItems.filter(function (i) { return i !== item }))
        currentApp = item
        // Tell the memory manager this app is foreground (never freeze/kill).
        AppLifecycle.setForeground(appIdOf(item))
        shell.startVisible = false
        shell.closeActionCenter()
        item.takeFocus()
        refreshTasks()
    }
    // force=false (Back button): just ask politely; an app that refuses
    // (unsaved-changes dialog) stays open and reachable in the switcher.
    // force=true (switcher X): hide at once, cut the connection after 4 s.
    function closeTask(id, force) {
        const it = itemById(id)
        if (!it)
            return
        if (!force) {
            if (it.toplevel)
                it.toplevel.sendClose()
            return
        }
        thaw(it)
        it.closing = true
        it.visible = false
        const wasCurrent = currentApp === it
        if (wasCurrent) {
            currentApp = null
            shell.startVisible = true
        }
        if (it.toplevel)
            it.toplevel.sendClose()
        it.forceTimer.restart()          // stubborn client: cut the connection
        refreshTasks()
    }

    // ---------------------------------- app lifecycle
    // Caspian model: one app runs, the rest are suspended; when memory
    // gets low the least valuable suspended app is terminated. The heavy
    // lifting (RSS sampling, two-band hysteresis, batch-kill until the safe
    // band, never-kill, SIGCHLD reap, leak detection) lives in AppLifecycle;
    // this QML only owns the per-app freeze timer and the foreground switch.
    //  * background apps are frozen after freezeDelayMs (no CPU at all)
    //  * under Critical memory pressure AppLifecycle.manage() batch-kills the
    //    most disposable / least-recently-used apps until the safe band
    // Apps in $CASPIAN_NOFREEZE are never frozen; in $CASPIAN_NOKILL never killed.
    readonly property int freezeDelayMs: 4000
    // later than the freeze, so quick back-and-forth switching stays instant
    readonly property int compressDelayMs: 10000

    function thaw(it) {
        if (it)
            it.compressed = false
        if (it && it.frozen) {
            const appId = appIdOf(it)
            if (appId.length && AppLifecycle.thaw(appId)) {
                it.frozen = false
            } else {
                AppLauncher.freezeProcess(it.pid, false)
                it.frozen = false
            }
        }
    }
    function sendBackToApp() {
        const item = currentApp
        const appId = item && item.toplevel ? item.toplevel.appId : ""
        // the video player: Back closes it
        if (appId === "mpv") {
            item.toplevel.sendClose()
            return
        }
        // Only Caspian's own apps answer Escape as "back". For anything else
        // (and the terminal, where Escape is a real key) Back goes to Start.
        const understandsBack = appId === "org.caspian.browser"
            || appId.indexOf("capp.") === 0
            || (appId.indexOf("caspian-") === 0 && appId !== "caspian-terminal")
        if (!understandsBack) {
            shell.startVisible = true
            return
        }
        if (!comp.defaultSeat)
            return
        item.takeFocus()
        comp.defaultSeat.sendKeyEvent(Qt.Key_Escape, true)
        comp.defaultSeat.sendKeyEvent(Qt.Key_Escape, false)
    }
    function killApp(it) {
        const appId = it.toplevel ? it.toplevel.appId : ""
        console.log("appmgr: ending", appId, "pid", it.pid,
                    "available KB", AppLifecycle.availableMemoryKb)
        // Prefer the registry (correct pid even when the Wayland connection is
        // owned by a different process than the one launched); fall back to the
        // QML surface pid if the app was never registered (e.g. app_id empty).
        if (appId.length && AppLifecycle.kill(appId, false)) {
            // registry handled terminateTree (children-first) + SIGCHLD reap
        } else if (it.pid > 1) {
            AppLauncher.killProcess(it.pid)
        }
        closeTask(it.taskId, true)
    }
    function manageApps() {
        const now = Date.now()
        const foreground = shell.startVisible ? null : currentApp
        for (const it of appItems) {
            if (!it || it.closing)
                continue
            if (it === foreground) {
                it.lastActive = now
                continue
            }
            // Mark background so the policy engine can rank it for killing.
            const appId = appIdOf(it)
            if (appId.length)
                AppLifecycle.setBackground(appId)
            // Freeze background apps past the delay. The old code required
            // surface.hasContent, which meant slow-starting (not-yet-drawn)
            // apps kept burning CPU/RAM in the background — exactly the apps
            // that most need freezing. Drop that precondition.
            if (!it.frozen && it.pid > 1 && now - it.lastActive > freezeDelayMs
                    && !(appId.length && AppLauncher.freezeExempt(appId))) {
                if (appId.length && AppLifecycle.freeze(appId)) {
                    it.frozen = true
                } else {
                    AppLauncher.freezeProcess(it.pid, true)
                    it.frozen = true
                }
            }
            if (it.frozen && !it.compressed && now - it.lastActive > compressDelayMs) {
                it.compressed = true
                AppLauncher.compressProcess(it.pid)
            }
        }
        // Delegate pressure-driven actions (drop caches -> freeze -> batch-kill
        // until the safe band) to AppLifecycle.manage(). This replaces the old
        // "one kill per 1.5s tick" that lost the race against the kernel OOM
        // killer under real pressure.
        AppLifecycle.manage()
    }
    // The manage pass is the shell's only periodic CPU work. It runs fast while
    // an app is open in the background (freeze delay matters), slowly when the
    // device is only showing Start, and rarely while the screen is off - that
    // is where the idle-CPU saving on a 2 GB phone comes from.
    Timer {
        id: manageTimer
        interval: IdleMonitor.screenOff ? 10000 : (root.appCount === 0 ? 4000 : 1500)
        repeat: true
        running: true
        onTriggered: root.manageApps()
    }

    // ---------------------------------- launch splash
    // A static cover from the tap until the app has drawn its first full-size
    // frame. The process is started only after the Start transition finished:
    // forking blocks this thread, which froze the animation half way.
    property string launchingId: ""
    property string launchingName: ""
    property string launchingIcon: ""

    function beginLaunch(desktopId) {
        launchingName = ""
        launchingIcon = ""
        for (const a of AppLauncher.apps)
            if (a.appId === desktopId) {
                launchingName = a.name
                launchingIcon = a.icon
                break
            }
        launchingId = desktopId
        launchDelay.restart()
        launchTimeout.restart()
    }
    function endLaunch() {
        launchDelay.stop()
        launchTimeout.stop()
        launchingId = ""
    }
    Timer {
        id: launchDelay
        interval: Math.round(260 * Theme.animationScale) + 50
        onTriggered: {
            if (!AppLauncher.launch(root.launchingId)) {
                root.endLaunch()
                shell.startVisible = true
            }
        }
    }
    // nothing appeared (crash, or the app opened no window): go home
    Timer {
        id: launchTimeout
        interval: 20000
        onTriggered: {
            root.endLaunch()
            if (!root.currentApp && !root.currentXWin)
                shell.startVisible = true
        }
    }

    function configureApp(item) {
        if (item && item.toplevel)
            item.toplevel.sendMaximized(Qt.size(appArea.width, appArea.height))
    }

    Component {
        id: appItemComponent

        // One WaylandQuickItem per client surface. Mouse + touch input is
        // forwarded automatically while inputEventsEnabled/touchEventsEnabled
        // are true (defaults). takeFocus() hands the keyboard to the client.
        WaylandQuickItem {
            id: appItem

            // The xdg toplevel that owns this window, set at creation.
            property var toplevel: null
            property int taskId: 0
            property int thumbVersion: 0      // >0: ThumbStore holds a picture
            property bool closing: false
            property alias forceTimer: forceTimer
            // app lifecycle (see manageApps)
            property bool frozen: false
            property bool compressed: false
            property double lastActive: Date.now()
            readonly property int pid: (surface && surface.client) ? surface.client.processId : 0

            // Black-window rescue: a toplevel that has still not drawn
            // anything after 15 s is closed and relaunched in safe-graphics
            // mode (software rendering). Once per app and session.
            Timer {
                interval: 15000
                running: appItem.surface !== null && !appItem.closing
                onTriggered: {
                    if (appItem.surface && !appItem.surface.hasContent)
                        root.retrySafe(appItem)
                }
            }

            // A client that ignores xdg close (unsaved-changes dialog, hung):
            // after 4 s drop its Wayland connection, which ends Qt/GTK apps.
            Timer {
                id: forceTimer
                interval: 4000
                onTriggered: {
                    if (appItem.surface && appItem.surface.client)
                        appItem.surface.client.close()
                }
            }

            // anchors.fill stretches whatever buffer the client has sent. The
            // first one still has the app's own small default size, which on a
            // TV showed up huge for a moment and then snapped back. Keep the
            // item transparent until the client redrew at the maximized size.
            // (opacity, not visible: an invisible client gets no frame
            // callbacks and would never redraw.)
            property bool ready: false
            opacity: ready ? 1 : 0
            function checkReady() {
                if (ready || !surface || !surface.hasContent)
                    return
                const s = surface.destinationSize
                if (Math.abs(s.width - appArea.width) <= 2
                        && Math.abs(s.height - appArea.height) <= 2)
                    ready = true
                else
                    readyFallback.start()
            }
            onReadyChanged: if (ready) root.endLaunch()
            Connections {
                target: appItem.surface
                function onHasContentChanged() { appItem.checkReady() }
                function onDestinationSizeChanged() { appItem.checkReady() }
            }
            // fixed-size windows never match: show them anyway
            Timer {
                id: readyFallback
                interval: 2500
                onTriggered: appItem.ready = true
            }

            anchors.fill: parent
            touchEventsEnabled: true
            focusOnClick: true
            // never let a hung client stall the shell's own rendering
            allowDiscardFrontBuffer: true

            onSurfaceDestroyed: {
                const wasCurrent = root.currentApp === appItem
                if (hideLater.target === appItem) {
                    hideLater.stop()
                    hideLater.target = null
                }
                ThumbStore.remove(appItem.taskId)
                // Drop the registry entry (the SIGCHLD reaper also clears it on
                // exit, but the surface may vanish before the process does).
                const aid = root.appIdOf(appItem)
                if (aid.length)
                    AppLifecycle.unregisterApp(aid)
                root.appItems = root.appItems.filter(function (i) { return i !== appItem })
                root.appCount = root.appItems.length
                if (wasCurrent)
                    root.currentApp = null
                // Caspian: closing an app lands on Start; the other open
                // apps stay available in the task switcher.
                if (wasCurrent || root.appCount === 0)
                    shell.startVisible = true
                root.refreshTasks()
                appItem.destroy()
            }
        }
    }

    // xdg popup (context menus, combo boxes): transient item positioned by
    // the geometry the client's positioner requested.
    Component {
        id: popupItemComponent

        WaylandQuickItem {
            id: popupItem

            touchEventsEnabled: true
            focusOnClick: true

            onSurfaceDestroyed: popupItem.destroy()
        }
    }

    property var safeTried: ({})
    function retrySafe(item) {
        const appId = item.toplevel ? item.toplevel.appId : ""
        if (appId === "" || root.safeTried[appId]) return
        root.safeTried[appId] = true
        // Black-window rescue: SIGKILL the hung process tree BEFORE relaunching
        // in safe-graphics mode. The old code only sent an advisory Wayland
        // close (which a hung/black client ignores), so the original process
        // kept allocating RAM alongside its replacement — on 512 MB that
        // doubled a heavy app's footprint.
        if (appId.length)
            AppLifecycle.kill(appId, false)   // polite=false -> immediate SIGKILL
        else if (item.pid > 1)
            AppLauncher.killProcess(item.pid)
        if (item.surface && item.surface.client)
            item.surface.client.close()
        Qt.callLater(function () { AppLauncher.launchSafe(appId + ".desktop") })
    }

    WaylandCompositor {
        id: comp

        // Keep the name fixed so session scripts and AppLauncher can rely
        // on it. The compositor sets WAYLAND_DISPLAY for child processes;
        // AppLauncher additionally passes it explicitly per-launch.
        socketName: (typeof startupSocket === "string" && startupSocket.length > 0)
                    ? startupSocket : "wayland-0"
        useHardwareIntegrationExtension: typeof startupHwIntegration === "boolean" ? startupHwIntegration : true

        defaultOutput: WaylandOutput {
            compositor: comp
            window: root
            sizeFollowsWindow: true
            transform: WaylandOutput.TransformNormal
        }

        // Phone shell: the shell draws no window frames, so tell clients
        // (via xdg-decoration) to skip their own title bars too.
        XdgDecorationManagerV1 {
            preferredMode: XdgToplevel.ServerSideDecoration
        }

        // Clipboard / selections:
        //   The Qt-internal data-device bridge (`QtDataDeviceManager`) and the
        //   PRIMARY-selection manager are NOT exposed as QML types in this
        //   QtWayland.Compositor build, so they are not instantiated here.
        //   The default seat still advertises wl_seat and the compositor core
        //   provides basic wl_data_device handling. Full Qt<->Wayland clipboard
        //   bridging (syncing client selections to QGuiApplication::clipboard)
        //   and the X11<->Wayland selection bridge (via the XWM, Phase 5) are
        //   deferred: register QWaylandQtDataDeviceManager / a
        //   wp_primary_selection extension from C++ in a later phase.

        XdgShell {
            // xdgSurfaceCreated fires BEFORE the client picks a role, so
            // xdgSurface.toplevel / .popup are still null there. The role
            // specific signals are the correct hooks.
            onToplevelCreated: (toplevel, xdgSurface) => {
                const item = appItemComponent.createObject(appArea, {
                    surface: xdgSurface.surface,
                    toplevel: toplevel,
                    taskId: root.nextTaskId++
                })
                if (!item)
                    return
                // sendFullscreen/sendMaximized take a QSize, not an output.
                root.configureApp(item)
                root.appItems = [item].concat(root.appItems)
                root.appCount = root.appItems.length
                // keep the switcher's titles fresh
                // an app with nowhere to go back to asks to be minimised
                toplevel.setMinimized.connect(function () {
                    if (item === root.currentApp)
                        shell.startVisible = true
                })
                toplevel.titleChanged.connect(root.refreshTasks)
                toplevel.appIdChanged.connect(root.refreshTasks)
                // Register the REAL running pid (the Wayland client's process)
                // with the smart memory manager. This is the correct pid for
                // freeze/kill/leak tracking — not the launch wrapper pid, which
                // may have already exited (D-Bus activation, portal proxies).
                root.registerSurface(item)
                // If the appId arrives later (some clients set it after the
                // first configure), re-register under the real id.
                toplevel.appIdChanged.connect(function () { root.registerSurface(item) })
                root.activate(item)
            }

            onPopupCreated: (popup, xdgSurface) => {
                const parentItem = root.currentApp || appArea
                const item = popupItemComponent.createObject(parentItem, {
                    surface: xdgSurface.surface
                })
                if (!item)
                    return
                const geo = popup.configuredGeometry
                item.x = geo.x
                item.y = geo.y
                item.z = 1000
            }
        }

        // On-screen keyboard layout switch: the OSK sends physical scancodes,
        // so the seat keymap decides which characters clients receive
        // ("us" for English/symbols, "ir" for Persian). If your Qt version
        // does not re-send the keymap at runtime, see UPGRADE-0.8-FA.md.
        Binding {
            target: comp.defaultSeat ? comp.defaultSeat.keymap : null
            property: "layout"
            value: shell.keymapCode
            when: comp.defaultSeat !== null && comp.defaultSeat !== undefined
        }

        // Text input method manager: `QtTextInputMethodManager` is not exposed
        // as a QML type in this QtWayland.Compositor build, so it is not
        // instantiated here. The on-screen keyboard already injects physical
        // scancodes through the seat (see the keymap Binding above), so text
        // entry works without the text-input protocol. If a client needs the
        // text-input protocol later, register QWaylandQtTextInputMethodManager
        // from C++.
    }

    // ---------------------------------- client area
    // Sits between the status bar and the navigation bar so apps are never
    // drawn underneath them.
    Item {
        id: appArea
        anchors.fill: parent
        anchors.topMargin: shell.topInset
        // the on-screen keyboard pushes the app up instead of covering it
        anchors.bottomMargin: shell.bottomInset + shell.keyboardHeight

        // rotation / output resize: tell every client its new size
        onWidthChanged: resizeTimer.restart()
        onHeightChanged: resizeTimer.restart()
        Timer {
            id: resizeTimer
            interval: 50
            onTriggered: {
                for (let i = 0; i < appArea.children.length; ++i)
                    root.configureApp(appArea.children[i])
            }
        }
        // The focused X11 window (pixels pulled by the standalone XWM via
        // xcb_get_image). Visible only when an X window is front and no
        // Wayland app is current; XSurfaceItem forwards pointer + keyboard to
        // the X client itself.
        XSurfaceItem {
            id: xSurface
            anchors.fill: parent
            windowId: root.currentXWin
            xwm: XWaylandManager.xwm
            visible: root.currentXWin !== 0 && root.currentApp === null
            z: 50
        }
    }

    Rectangle {
        anchors.fill: appArea
        z: 400
        visible: root.launchingId !== ""
        color: visible ? shell.appTileColor(root.launchingId) : "transparent"

        Column {
            anchors.centerIn: parent
            spacing: Theme.largeSpacing
            AppIcon {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Theme.touchTarget * 2
                height: width
                iconName: root.launchingIcon
                fallbackText: root.launchingName
                mono: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.launchingName
                color: "#ffffff"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLarge
            }
        }
        MouseArea { anchors.fill: parent }
    }

    // ---------------------------------- shell UI
    // "Shell" clashes with QtWayland.Compositor's own wl_shell type;
    // qualify our module.
    CASPIAN.Shell {
        id: shell
        anchors.fill: parent
        compositorMode: true
        hasApps: root.appCount > 0
        z: 500

        onBackButtonClicked: {
            if (root.launchingId !== "") {
                root.endLaunch()
                shell.startVisible = true
            } else if (root.currentApp) {
                // Back is one step back *inside* the app (close a menu or
                // dialog, leave a sub-page). The app gets an Escape key, which
                // Qt and GTK apps use for exactly that. Start is what leaves.
                root.sendBackToApp()
            } else if (root.currentXWin) {
                root.closeX(root.currentXWin)
            }
        }
        onStartButtonClicked: {
            // startVisibleChanged performs the actual suspend transition.
            // Do not give keyboard focus back to the previous client here.
        }
        onLaunchRequested: (desktopId) => {
            // Already running? Resume it instead of starting a second copy
            // (Caspian behaviour). Needs the app's xdg app_id to match
            // its .desktop name, which is true for nearly every app.
            const running = root.findRunning(desktopId)
            if (running) {
                root.activate(running)
                return
            }
            // Shell already hid the Start screen; bring it back if the
            // process could not be started so the user is not left on an
            // empty screen.
            root.beginLaunch(desktopId)
        }
        onTaskViewOpened: {
            // refresh the picture of the app being left
            if (root.currentApp && !shell.startVisible)
                root.captureThumb(root.currentApp)
            root.refreshTasks()
        }
        onTaskActivated: (taskId) => {
            if (taskId >= root.xTaskBase)
                root.activateX(taskId - root.xTaskBase)
            else
                root.activate(root.itemById(taskId))
        }
        onTaskClosed: (taskId) => {
            if (taskId >= root.xTaskBase)
                root.closeX(taskId - root.xTaskBase)
            else
                root.closeTask(taskId, true)
        }
        onCloseAllTasks: {
            for (const it of root.appItems.slice())
                root.closeTask(it.taskId, true)
            for (const x of root.xWindows.slice())
                root.closeX(x.winId)
        }
        onStartVisibleChanged: {
            if (startVisible) {
                root.endLaunch()
                root.suspendAppsForStart()
            }
        }
    }

    Component.onCompleted: {
        AppLauncher.socketName = comp.socketName
        AppLauncher.compositorActive = true
        AppLauncher.rescan()
        // Wire the smart memory manager into the launcher so every launched app
        // is registered (pid<->appId) and SIGCHLD is reaped. Then start the
        // manage timer (1.5 s) that runs the two-band hysteresis policy.
        AppLauncher.setLifecycle(AppLifecycle)
        AppLifecycle.init()
        // Phase 5: start the compositor-managed Xwayland supervisor (opt-in via
        // CASPIAN_XWAYLAND=1) and publish its display to AppLauncher so launched
        // X11 clients get DISPLAY=:N. No-op when disabled (DISPLAY stripped).
        XWaylandManager.setSocketName(comp.socketName)
        XWaylandManager.start()
        // Publish WAYLAND_DISPLAY (and DISPLAY once XWayland is up) for the
        // systemd session wrapper; it imports them into systemd + dbus
        // activation environments.
        AppLauncher.publishSessionEnv()
    }

    // XWayland readiness: forward the chosen display to AppLauncher so children
    // inherit DISPLAY. When Xwayland stops, clear it (back to stripped).
    Connections {
        target: XWaylandManager
        function onDisplayChanged(display) {
            AppLauncher.setXwaylandDisplay(display)
        }
    }
    // X11 window set changed (window mapped/destroyed, title/icon/state/geom
    // changed): rebuild the X task list, register/unregister pids with the RAM
    // manager, and refresh the task switcher — all live, no restart needed.
    Connections {
        target: XWaylandManager.windows
        function onModelReset() { root.refreshXWindows() }
    }
}
