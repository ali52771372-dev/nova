// Shell.qml - the shell surface: status bar, Start, action center,
// settings, lock screen, navigation bar.
//
// Signals are consumed by Main.qml (compositor mode) or Demo.qml; the
// shell itself never touches Wayland directly, which is what makes the
// same UI testable in a plain window.
import QtQuick
import QtQuick.Controls
import caspian.shell


Item {
    id: shellRoot

    signal startButtonClicked()
    signal backButtonClicked()
    signal launchRequested(string desktopId)
    // task switcher: Main.qml owns the real windows, the shell only draws
    signal taskViewOpened()
    signal taskActivated(int taskId)
    signal taskClosed(int taskId)
    signal closeAllTasks()
    // [{ id, title, appId, thumb, current }] set by Main.qml
    property var tasks: []
    property bool taskViewVisible: false

    property bool actionCenterVisible: false
    property bool startVisible: true
    // true when a real compositor renders client surfaces underneath the
    // shell (no opaque backdrop then)
    property bool compositorMode: false
    // true while at least one app window exists (compositor mode); lets the
    // Start button return to the app instead of hiding Start for nothing
    property bool hasApps: false
    readonly property real topInset: topBar.height
    readonly property real bottomInset: navBar.height

    property bool settingsVisible: false
    property bool wifiVisible: false
    property bool dialerVisible: false

    // ---- on-screen keyboard: shown when a shell text field has focus or
    // when the keyboard button was pressed (needed for Wayland clients,
    // whose text fields the shell cannot see).
    property bool manualKeyboard: false
    readonly property var focusedItem: Window.window ? Window.window.activeFocusItem : null
    readonly property bool fieldFocused: focusedItem !== null && focusedItem !== undefined
                                         && focusedItem.inputMethodHints !== undefined
    readonly property bool keyboardWanted: (fieldFocused || manualKeyboard)
                                           && !lockScreen.visible
    // pixels the keyboard takes above the navigation bar (apps shrink by it)
    readonly property real keyboardHeight: osk.visible ? osk.height : 0
    // XKB layout the compositor seat must use: "us" or "ir"
    readonly property string keymapCode: osk.keymapCode

    // When the shell owns keyboard focus, handle the physical Super/Meta
    // key as Home. In compositor mode the compositor's keyboard focus may be
    // owned by a client; the Start navigation button remains the guaranteed
    // fallback until a compositor-level global shortcut hook is installed.
    focus: true
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Meta || event.key === Qt.Key_Super_L
                || event.key === Qt.Key_Super_R) {
            shellRoot.closeOverlays()
            shellRoot.startVisible = true
            shellRoot.startButtonClicked()
            event.accepted = true
        }
    }
    // --no-lock on the command line (see main.cpp) disables the lock screen
    readonly property bool noLock: typeof startupNoLock !== "undefined" && startupNoLock

    // Caspian-style brand colours for the built-in applications.
    // Third-party applications use the current system accent as a fallback.
    function appTileColor(appId) {
        const palette = {
            "caspian-clock.desktop": "#0078D7",
            "caspian-contacts.desktop": "#00A6A6",
            "caspian-files.desktop": "#D6A500",
            "caspian-gallery.desktop": "#8755B5",
            "caspian-messages.desktop": "#107C10",
            "caspian-monitor.desktop": "#52677D",
            "caspian-notes.desktop": "#498A45",
            "caspian-music.desktop": "#D80073",
            "caspian-video.desktop": "#6A00FF",
            "caspian-calendar.desktop": "#FA6800",
            "caspian-terminal.desktop": "#1F1F1F",
            "caspian:phone": "#0078D7",
            "caspian:settings": "#52677D",
            "caspian:wifi": "#00ABA9"
        }
        return palette[appId] || Theme.accent
    }

    function openActionCenter()  { actionCenterVisible = true }
    function closeActionCenter() { actionCenterVisible = false }
    function toggleActionCenter() { actionCenterVisible = !actionCenterVisible }
    function lock() { closeActionCenter(); lockScreen.lockNow() }
    // Hook a notification daemon (D-Bus org.freedesktop.Notifications) to this.
    function notify(app, title, body) {
        actionCenter.addNotification(app, title, body)
        if (!lockScreen.visible && !actionCenterVisible)
            toast.show(app, title, body)
    }
    function expandActionCenter() { actionCenter.expanded = !actionCenter.expanded }
    function openTaskView() {
        closeActionCenter()
        taskViewOpened()
        taskViewVisible = true
    }
    function closeTaskView() { taskViewVisible = false }
    function openSettings() { closeActionCenter(); settingsVisible = true }
    function openWifi() { closeActionCenter(); wifiVisible = true }
    function openDialer() { closeActionCenter(); dialerVisible = true }
    // close every page that floats above Start / the running app
    function closeOverlays() {
        taskViewVisible = false
        closeActionCenter()
        settingsVisible = false
        wifiVisible = false
        dialerVisible = false
        wallpaperPicker.visible = false
        manualKeyboard = false
    }
    // Start-screen entries that are not .desktop files
    function builtinApps() {
        return [ { appId: "caspian:phone", name: qsTr("Phone"), icon: "caspian-phone" },
                 { appId: "caspian:settings", name: qsTr("Settings"), icon: "caspian-settings" },
                 { appId: "caspian:wifi", name: qsTr("Wi-Fi"), icon: "caspian-wifi" } ]
    }
    function openBuiltin(id) {
        if (id === "caspian:phone") openDialer()
        else if (id === "caspian:settings") openSettings()
        else if (id === "caspian:wifi") openWifi()
    }
    function takeScreenshot() {
        closeActionCenter()
        shotTimer.start()       // let the shade finish sliding away first
    }
    // helpers used by the preview/screenshot tooling
    function showApps() { startVisible = true; startMenu.openAllApps() }
    function showJumpList() { startVisible = true; startMenu.openJumpList() }
    function showWallpaperPicker() { settingsVisible = true; wallpaperPicker.visible = true }

    // ---- shared models
    AppListModel { id: allApps }
    Connections {
        target: SystemControl
        function onOperationFailed(message) { toast.show("System", qsTr("Action unavailable"), message) }
    }

    Connections {
        target: AppLauncher
        function onAppsChanged() {
            allApps.setApps(shellRoot.builtinApps().concat(AppLauncher.apps))
            if (tiles.maxBottomUnits === 0 && allApps.count > 0)
                shellRoot.seedDefaultTiles()
            shellRoot.offerSystemApps()
        }
    }

    // ---- adaptive layout -------------------------------------------------
    // Desktop / tablet: the screen is split into two halves. Tiles live in
    // the left half, the widget panel (clock, CPU/RAM, calendar, ...) in the
    // right half. Phones (and ShellSettings.layoutMode === "phone") keep the
    // classic single-column Start screen.
    readonly property bool wideLayout: ShellSettings.layoutMode === "desktop" ? true
        : ShellSettings.layoutMode === "phone" ? false
        : (width >= Theme.wideMinWidth && height >= Theme.wideMinHeight)
    // Start uses the full width on every layout (the widget column is gone).
    readonly property real tileAreaWidth: width
    // Icon size reference: the half-width grid the icons always had on wide
    // screens, so tiles keep exactly the same size and the grid just holds
    // more of them across the full width.
    readonly property real iconRefWidth: wideLayout ? Math.round(width / 2) : width
    // width of the side panels (settings, Wi-Fi, dialer, action centre):
    // full width on phones, a right-hand flyout on wide screens
    readonly property real flyoutWidth: wideLayout
        ? Math.min(width, Math.max(Math.round(Theme.touchTarget * 11), Math.round(width * 0.38)))
        : width

    // "Show more tiles" (Settings > Start): 8 instead of 6 unit columns on a
    // portrait screen = four medium tiles per row instead of three. In the
    // wide layout the column count follows the width of the tile half.
    readonly property int wideColumns: {
        const target = Math.max(48, Theme.unit * 1.5)
        const c = Math.floor((iconRefWidth - Theme.largeSpacing * 2) / target)
        return Math.max(6, Math.min(12, c - (c % 2)))
    }
    readonly property int baseColumns: (wideLayout ? wideColumns : (width >= height ? 8 : 6))
                                       + (ShellSettings.moreTiles ? 2 : 0)
    readonly property int tileUnitTarget: Math.max(24,
        Math.floor((iconRefWidth - Theme.largeSpacing * 2) / baseColumns))
    // Columns fill the whole tile width (no empty strip on the right). The
    // count is even so medium (2-unit) tiles always fit, and the unit is then
    // sized so the columns span exactly the width between the side margins.
    readonly property int gridColumns: {
        const c = Math.max(4, Math.floor((tileAreaWidth - Theme.largeSpacing * 2) / tileUnitTarget))
        return c - (c % 2)
    }
    readonly property int tileUnit: Math.max(24,
        Math.floor((tileAreaWidth - Theme.largeSpacing * 2) / gridColumns))

    TileModel {
        id: tiles
        columnUnits: shellRoot.gridColumns
        unitSize: shellRoot.tileUnit
    }

    // ---- Start "turnstile": the page swings away around its left edge when
    // an app opens and swings back in when Start returns (Caspian).
    property real startProgress: startVisible ? 1 : 0
    // Scaled by Theme.animationScale so weak GPUs can reduce motion to instant.
    Behavior on startProgress { NumberAnimation { duration: Math.round(260 * Theme.animationScale); easing.type: Easing.OutCubic } }

    // bumped whenever the tiles should play their entrance animation
    property int entranceSerial: 0
    // Coming back from an app plays only the swing of the whole screen (the
    // mirror image of leaving). The tile-by-tile cascade on top of it was too
    // much for a small GPU; it still plays at start-up and after unlocking.

    Component.onCompleted: {
        if (typeof startupWallpaper === "string" && startupWallpaper.length > 0)
            ShellSettings.wallpaper = startupWallpaper
        tiles.load(ShellSettings.layoutPath)
        allApps.setApps(shellRoot.builtinApps().concat(AppLauncher.apps))
        AppLauncher.rescan()
        if (shellRoot.noLock) lockScreen.locked = false
        else lockScreen.forceActiveFocus()
        Qt.callLater(function () { shellRoot.entranceSerial++ })
        // --demo-view: headless screenshot/CI entry into a named surface
        if (typeof startupDemoView === "string" && startupDemoView.length > 0) {
            const v = startupDemoView
            if (v === "apps") { startVisible = true; startMenu.openAllApps() }
            else if (v === "settings") { startVisible = false; settingsVisible = true }
            else if (v.indexOf("settings:") === 0) {
                startVisible = false
                settingsVisible = true
                settingsPage.currentCategory = v.substring(9)
            }
            else if (v === "lock") { lockScreen.lockNow() }
            else if (v === "actioncenter") { actionCenterVisible = true }
            else if (v === "widgets") { startVisible = true }
            else if (v === "folder") { startVisible = true; startMenu.openFolder(0) }
        }
    }
    Component.onDestruction: tiles.save(ShellSettings.layoutPath)

    Timer {
        id: saveTimer
        interval: 800
        onTriggered: tiles.save(ShellSettings.layoutPath)
    }
    Connections {
        target: tiles
        function onModified() { saveTimer.restart() }
    }

    // Existing Start layouts predate the system apps: pin them once.
    function offerSystemApps() {
        if (ShellSettings.appsOffered >= 1 || allApps.count === 0) return
        const ids = ["caspian:phone", "caspian-messages.desktop", "caspian-contacts.desktop",
                     "caspian-gallery.desktop", "caspian-music.desktop", "caspian-video.desktop",
                     "caspian-notes.desktop", "caspian-files.desktop",
                     "caspian-clock.desktop", "caspian-calendar.desktop", "caspian-monitor.desktop"]
        const found = {}
        for (let i = 0; i < allApps.count; ++i) found[allApps.get(i).appId] = allApps.get(i)
        let sawApps = false
        for (const id of ids) {
            const a = found[id]
            if (!a) continue
            sawApps = sawApps || id.indexOf("caspian-") === 0
            if (!tiles.isPinned(a.appId))
                tiles.addTile(a.appId, a.name, a.icon, TileModel.Medium, appTileColor(a.appId), "Pinned")
        }
        if (sawApps) ShellSettings.appsOffered = 1     // retry next start if the apps were not found
    }

    function seedDefaultTiles() {
        const wanted = ["caspian:phone", "caspian:settings", "caspian-messages.desktop", "caspian-contacts.desktop", "caspian-gallery.desktop", "caspian-music.desktop", "caspian-video.desktop", "caspian-notes.desktop", "caspian-files.desktop", "caspian-clock.desktop", "caspian-calendar.desktop", "caspian-monitor.desktop", "foot.desktop", "konsole.desktop", "gnome-calculator.desktop",
                        "firefox.desktop", "kwrite.desktop", "io.elementary.files.desktop"]
        const found = {}
        for (let i = 0; i < allApps.count; ++i) {
            const a = allApps.get(i)
            found[a.appId] = a
        }
        let size = TileModel.Medium
        for (const id of wanted) {
            if (found[id])
                tiles.addTile(found[id].appId, found[id].name, found[id].icon,
                              (size = size === TileModel.Medium ? TileModel.Wide : TileModel.Medium),
                              appTileColor(found[id].appId), "Pinned")
        }
        if (tiles.maxBottomUnits === 0) {
            const n = Math.min(allApps.count, 6)
            let t = TileModel.Medium
            for (let i = 0; i < n; ++i) {
                const a = allApps.get(i)
                tiles.addTile(a.appId, a.name, a.icon,
                              (t = t === TileModel.Medium ? TileModel.Wide : TileModel.Medium),
                              appTileColor(a.appId), "Pinned")
            }
        }
    }

    // ---------------------------------- backdrop behind Start (demo mode)
    Rectangle {
        id: appBackdrop
        anchors.fill: parent
        color: Theme.background
        visible: !shellRoot.startVisible && !shellRoot.compositorMode && shellRoot.startProgress < 1

        Text {
            anchors.centerIn: parent
            text: qsTr("Your apps run here.\nTap Back or Start to return home.")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            horizontalAlignment: Text.AlignHCenter
            visible: !shellRoot.actionCenterVisible
        }
    }

    // ---------------------------------- Start
    StartMenu {
        id: startMenu
        anchors.fill: parent
        topPadding: topBar.height
        bottomPadding: navBar.height + shellRoot.keyboardHeight
        visible: shellRoot.startProgress > 0.001
        opacity: shellRoot.startProgress
        // While Start swings in or away, draw it once and animate that single
        // picture instead of re-drawing every tile in every frame.
        layer.enabled: shellRoot.startProgress > 0.001 && shellRoot.startProgress < 0.999
        layer.smooth: true
        tilesModel: tiles
        tileUnit: shellRoot.tileUnit
        wide: shellRoot.wideLayout
        tileAreaWidth: shellRoot.tileAreaWidth
        onSettingsRequested: shellRoot.openSettings()
        onLockRequested: shellRoot.lock()
        onNetworkRequested: shellRoot.openWifi()
        onPhoneRequested: shellRoot.openDialer()
        appsModel: allApps
        entranceSerial: shellRoot.entranceSerial
        z: 10

        transform: Rotation {
            origin.x: 0
            origin.y: startMenu.height / 2
            axis { x: 0; y: 1; z: 0 }
            angle: (1 - shellRoot.startProgress) * -65
        }

        onLaunchRequested: (desktopId) => {
            if (desktopId.indexOf("caspian:") === 0) {
                shellRoot.openBuiltin(desktopId)
                return
            }
            shellRoot.startVisible = false
            shellRoot.launchRequested(desktopId)
        }
        onPinRequested: (appId, name, icon) => {
            tiles.addTile(appId, name, icon, TileModel.Medium, appTileColor(appId), "Pinned")
        }
        onUnpinRequested: (appId) => tiles.removeTile(appId)
    }

    // ---------------------------------- settings + wallpaper picker
    SettingsPage {
        id: settingsPage
        appWidgets: AppLauncher.apps.filter(function (a) { return a.widget && a.widget.length > 0 })
        addToStart: function (appId, name, icon, tileType) {
            return tiles.addTile(appId, name, icon, tileType, shellRoot.appTileColor(appId))
        }
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: shellRoot.flyoutWidth
        anchors.topMargin: topBar.height
        anchors.bottomMargin: navBar.height + shellRoot.keyboardHeight
        visible: shellRoot.settingsVisible
        z: 14
        onToastRequested: (text) => toast.show(qsTr("Settings"), "", text)
        onWallpaperRequested: wallpaperPicker.visible = true
        onLockRequested: shellRoot.lock()
        onWifiRequested: shellRoot.openWifi()
    }
    WifiPage {
        id: wifiPage
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: shellRoot.flyoutWidth
        anchors.topMargin: topBar.height
        anchors.bottomMargin: navBar.height + shellRoot.keyboardHeight
        visible: shellRoot.wifiVisible
        z: 16
    }
    DialerPage {
        id: dialerPage
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: shellRoot.flyoutWidth
        anchors.topMargin: topBar.height
        anchors.bottomMargin: navBar.height
        visible: shellRoot.dialerVisible
        z: 16
    }
    WallpaperPicker {
        id: wallpaperPicker
        anchors.fill: parent
        anchors.topMargin: topBar.height
        anchors.bottomMargin: navBar.height
        visible: false
        z: 15
        onCloseRequested: visible = false
    }

    TaskView {
        id: taskView
        anchors.fill: parent
        anchors.topMargin: topBar.height
        anchors.bottomMargin: navBar.height
        visible: shellRoot.taskViewVisible
        tasks: shellRoot.tasks
        z: 18
        onActivated: (id) => {
            shellRoot.taskViewVisible = false
            shellRoot.settingsVisible = false
            shellRoot.taskActivated(id)
        }
        onClosed: (id) => shellRoot.taskClosed(id)
        onCloseAll: shellRoot.closeAllTasks()
        onDismissed: shellRoot.taskViewVisible = false
    }

    // ---------------------------------- bars (above everything but the lock)
    TopBar {
        id: topBar
        onActionCenterRequested: shellRoot.toggleActionCenter()
        translucent: shellRoot.startVisible && ShellSettings.hasWallpaper
                     && !shellRoot.settingsVisible
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        z: 35
    }

    NavBar {
        id: navBar
        translucent: shellRoot.startVisible && ShellSettings.hasWallpaper
                     && !shellRoot.settingsVisible
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        z: 35

        onBackLongPressed: {
            if (shellRoot.taskViewVisible) shellRoot.closeTaskView()
            else shellRoot.openTaskView()
        }
        keyboardActive: osk.visible
        onKeyboardButtonClicked: {
            if (osk.visible) {
                shellRoot.manualKeyboard = false
                shellRoot.forceActiveFocus()
            } else {
                shellRoot.manualKeyboard = true
            }
        }
        onStartButtonClicked: {
            shellRoot.closeOverlays()
            // Start is a Home action, never a visibility toggle. Toggling it
            // off while no client surface is visible produced a black screen.
            if (shellRoot.startVisible) {
                startMenu.goHome()
                return
            }
            shellRoot.startVisible = true
            shellRoot.startButtonClicked()
        }
        onBackButtonClicked: {
            if (osk.visible) {
                shellRoot.manualKeyboard = false
                shellRoot.forceActiveFocus()
                return
            }
            if (shellRoot.taskViewVisible) { shellRoot.closeTaskView(); return }
            if (shellRoot.wifiVisible) { shellRoot.wifiVisible = false; return }
            if (shellRoot.dialerVisible) { shellRoot.dialerVisible = false; return }
            if (wallpaperPicker.visible) { wallpaperPicker.visible = false; return }
            if (shellRoot.settingsVisible) { shellRoot.settingsVisible = false; return }
            if (shellRoot.actionCenterVisible) { shellRoot.closeActionCenter(); return }
            if (startMenu.jumpVisible) { startMenu.closeJumpList(); return }
            if (startMenu.editMode) { startMenu.editMode = false; return }
            if (!shellRoot.startVisible) {
                // Back is an application action, not Home. Ask the focused
                // client to close first; its surface-destroyed callback will
                // return to Start. If it refuses (for example, unsaved work),
                // keep that app visible instead of hiding it prematurely.
                shellRoot.backButtonClicked()
                return
            }
            startMenu.goHome()
        }
        onSearchButtonClicked: {
            shellRoot.closeOverlays()
            shellRoot.startVisible = true
            startMenu.openSearch()
        }
    }

    // ---------------------------------- action center (follows the finger)
    property bool acDragging: false
    property real acDragValue: 0
    property real acDragBase: 0
    property real acShown: acDragging ? acDragValue
                                      : (actionCenterVisible ? 1 : 0)
    Behavior on acShown {
        enabled: !shellRoot.acDragging
        NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
    }
    function acDragBegin() {
        acDragBase = acShown
        acDragValue = acDragBase
        acDragging = true
    }
    function acDragMove(dy) {
        acDragValue = Math.max(0, Math.min(1, acDragBase + dy / (height * 0.45)))
    }
    function acDragEnd() {
        actionCenterVisible = acDragValue > (acDragBase < 0.5 ? 0.3 : 0.7)
        acDragging = false
    }

    // dim layer: tapping it closes the shade and swallows the touch
    Rectangle {
        anchors.fill: parent
        color: "#000000"
        opacity: shellRoot.acShown * 0.5
        visible: opacity > 0.001
        z: 25
        MouseArea { anchors.fill: parent; onClicked: shellRoot.closeActionCenter() }
    }

    ActionCenter {
        id: actionCenter
        // No top anchor: it would pin y and ignore the slide. On wide screens
        // the shade is a right-hand flyout instead of full width.
        x: parent.width - width
        width: shellRoot.flyoutWidth
        height: parent.height - topBar.height - navBar.height
        y: topBar.height + (shellRoot.acShown - 1) * height
        visible: shellRoot.acShown > 0.001
        z: 30
        onSettingsRequested: shellRoot.openSettings()
        onLockRequested: shellRoot.lock()
        onNetworkRequested: shellRoot.openWifi()
        onPhoneRequested: shellRoot.openDialer()
        onScreenshotRequested: shellRoot.takeScreenshot()
        onNotificationCountChanged: (count) => {
            topBar.notificationCount = count
            lockScreen.notifications = count
        }

        MouseArea { anchors.fill: parent; z: -1 }       // swallow touches

        // drag the grabber (bottom strip) up, or tap it, to close
        Item {
            anchors.bottom: parent.bottom
            width: parent.width
            // must stay below the Expand / All Settings buttons: a taller strip
            // covered them, so every tap also closed the whole panel
            height: Theme.touchTarget * 0.5
            z: 5
            DragHandler {
                target: null
                xAxis.enabled: false
                onActiveChanged: active ? shellRoot.acDragBegin() : shellRoot.acDragEnd()
                onTranslationChanged: if (active) shellRoot.acDragMove(translation.y)
            }
            TapHandler { onTapped: shellRoot.closeActionCenter() }
        }
    }

    // ---------------------------------- edge gesture: swipe down from the top
    Item {
        id: topEdge
        width: parent.width
        height: Math.round(Theme.touchTarget * 0.6)
        z: 40
        DragHandler {
            target: null
            xAxis.enabled: false
            onActiveChanged: active ? shellRoot.acDragBegin() : shellRoot.acDragEnd()
            onTranslationChanged: if (active) shellRoot.acDragMove(translation.y)
        }
    }

    Toast {
        id: toast
        width: parent.width
        z: 150
        onTapped: shellRoot.openActionCenter()
    }

    // ---------------------------------- on-screen keyboard
    OnScreenKeyboard {
        id: osk
        width: parent.width
        anchors.bottom: navBar.top
        visible: shellRoot.keyboardWanted
        z: 34
    }

    // ---------------------------------- lock screen
    LockScreen {
        id: lockScreen
        anchors.fill: parent
        z: 200
        onUnlocked: shellRoot.entranceSerial++
    }

    // ---------------------------------- phone calls (above the lock screen)
    CallOverlay {
        id: callOverlay
        anchors.fill: parent
        z: 250
    }

    // ---------------------------------- screen off: black cover, wakes on touch
    Rectangle {
        anchors.fill: parent
        color: "#000000"
        z: 400
        visible: IdleMonitor.screenOff
        MouseArea { anchors.fill: parent }
    }

    // ---------------------------------- idle -> screen off -> lock
    Binding { target: IdleMonitor; property: "enabled"; value: !shellRoot.noLock }
    Binding { target: IdleMonitor; property: "screenOffAfter"; value: ShellSettings.screenOffSeconds }
    Binding { target: IdleMonitor; property: "lockDelay"; value: ShellSettings.lockDelaySeconds }
    Connections {
        target: IdleMonitor
        function onScreenOffChanged() { if (IdleMonitor.screenOff) SystemControl.screenPower(false) }
        function onWoke() { SystemControl.screenPower(true) }
        function onLockDue() {
            if (!shellRoot.noLock && Telephony.callState === "idle")
                shellRoot.lock()
        }
    }

    // keep the screen on while a call is in progress, wake it when one arrives
    Timer {
        interval: 5000
        repeat: true
        running: Telephony.callState !== "idle"
        onTriggered: IdleMonitor.poke()
    }
    Connections {
        target: Telephony
        function onIncomingCall(number) { IdleMonitor.wake() }
        function onSmsReceived(number, text) {
            IdleMonitor.wake()
            if (!ShellSettings.dnd) toast.show(qsTr("Messages"), number, text)
        }
        function onOperationFailed(message) { toast.show(qsTr("Phone"), qsTr("Action unavailable"), message) }
    }

    // ---------------------------------- notifications from Linux apps
    Connections {
        target: typeof NotificationServer !== "undefined" ? NotificationServer : null
        function onNotificationReceived(notificationId, appName, summary, body) {
            if (ShellSettings.dnd || lockScreen.visible || shellRoot.actionCenterVisible)
                return
            toast.show(appName, summary, body)
        }
    }

    // ---------------------------------- screenshot
    Timer {
        id: shotTimer
        interval: 350
        onTriggered: {
            const wnd = shellRoot.Window.window
            if (!wnd) return
            const path = SystemControl.screenshotPath()
            wnd.contentItem.grabToImage(function (result) {
                const ok = result && result.saveToFile(path)
                toast.show(qsTr("Screenshot"),
                           ok ? qsTr("Saved to Pictures/Screenshots") : qsTr("Could not save the screenshot"),
                           ok ? path : "")
            })
        }
    }
}
