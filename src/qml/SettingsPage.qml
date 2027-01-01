// SettingsPage.qml - Caspian style categorized settings hub & subpages
import QtQuick
import QtQuick.Controls
import caspian.shell

Rectangle {
    id: page

    signal closeRequested()
    signal wallpaperRequested()
    signal lockRequested()
    signal wifiRequested()
    // (appId, name, icon, tileType) -> bool; Shell sets it to add a tile to Start
    property var addToStart: function (appId, name, icon, tileType) { return false }
    // installed apps that ship a widget: [{ name, widget, widgetSize, desktopId }]
    property var appWidgets: []
    signal toastRequested(string text)

    color: Theme.background

    // Active subpage id: "" means main categories hub
    property string currentCategory: ""
    property string searchQuery: ""

    // ---- About: real system info read from the filesystem (no hard-coded
    // strings) — distro+version from /etc/os-release, kernel from
    // /proc/version, CPU model + core count from /proc/cpuinfo, total RAM
    // from /proc/meminfo. Loaded once, the first time the page is shown.
    property string osName: ""
    property string osVersion: ""
    property string kernel: ""
    property string cpuModel: ""
    property string memTotal: ""
    property int cpuCores: 0
    property bool aboutLoaded: false

    function aboutReadFile(path, cb) {
        const x = new XMLHttpRequest()
        x.onreadystatechange = function () {
            if (x.readyState === XMLHttpRequest.DONE)
                cb(x.status === 200 || x.status === 0 ? x.responseText : "")
        }
        x.open("GET", "file://" + path)
        x.send()
    }
    function loadAbout() {
        aboutReadFile("/etc/os-release", function (txt) {
            let name = "", ver = ""
            for (const ln of txt.split("\n")) {
                if (ln.startsWith("PRETTY_NAME="))
                    name = ln.slice(12).replace(/^"|"$/g, "")
                else if (ln.startsWith("VERSION="))
                    ver = ln.slice(8).replace(/^"|"$/g, "")
            }
            // PRETTY_NAME already ends with the release ("Ubuntu 24.04.5 LTS"),
            // so appending VERSION printed it twice. Keep VERSION only when it
            // really adds something (a codename, a build id).
            const shortNum = ver.split(" ")[0]
            page.osName = name
            page.osVersion = (ver.length > 0 && name.indexOf(shortNum) < 0) ? ver : ""
        })
        aboutReadFile("/proc/version", function (txt) {
            const m = txt.match(/Linux version (\S+)/)
            page.kernel = m ? m[1] : txt.trim().split("\n")[0]
        })
        aboutReadFile("/proc/meminfo", function (txt) {
            const m = txt.match(/MemTotal:\s+(\d+)/)
            if (m) {
                const kb = parseInt(m[1])
                page.memTotal = kb >= 1048576
                    ? (kb / 1048576).toFixed(1) + " GB"
                    : Math.round(kb / 1024) + " MB"
            }
        })
        aboutReadFile("/proc/cpuinfo", function (txt) {
            let model = "", cores = 0
            for (const ln of txt.split("\n")) {
                if (ln.startsWith("model name") && !model)
                    model = ln.split(":")[1].trim()
                if (ln.startsWith("processor"))
                    cores++
            }
            page.cpuModel = model
            page.cpuCores = cores
        })
    }

    onVisibleChanged: {
        if (visible) {
            currentCategory = ""
            searchQuery = ""
            SystemControl.refresh()
            if (!aboutLoaded) { aboutLoaded = true; loadAbout() }
        }
    }

    // Swallow touches so nothing underneath reacts
    MouseArea { anchors.fill: parent }

    // ------------------------------------------------------------------
    // Reusable Caspian Flat UI components
    // ------------------------------------------------------------------
    component Segmented: Row {
        id: seg
        property var options: []
        property var current
        signal picked(var value)
        spacing: 4
        Repeater {
            model: seg.options
            delegate: Rectangle {
                readonly property bool sel: seg.current === modelData.value
                width: (seg.width - seg.spacing * (seg.options.length - 1)) / seg.options.length
                height: Math.round(Theme.touchTarget * 1.0)
                color: sel ? Theme.accent : Theme.tileOff
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 4
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.label
                    color: sel ? Theme.textOnAccent : Theme.text
                    wrapMode: Text.WordWrap
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                }
                TapHandler { onTapped: seg.picked(modelData.value) }
            }
        }
    }

    component FlatSlider: Column {
        id: mSlider
        property string label: ""
        property int value: 50
        property string suffix: "%"
        signal moved(int newValue)
        spacing: Theme.smallSpacing

        Row {
            width: parent.width
            Text {
                text: mSlider.label
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
            Item { width: parent.width - lblVal.width - prevText.width; height: 1
                Text { id: prevText; visible: false; text: mSlider.label; font.family: Theme.fontFamily; font.pixelSize: Theme.fontMedium }
            }
            Text {
                id: lblVal
                text: mSlider.value + mSlider.suffix
                color: Theme.accent
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
        }

        Slider {
            id: ctrl
            width: parent.width
            height: Theme.touchTarget
            from: 0
            to: 100
            stepSize: 5
            value: mSlider.value
            onMoved: mSlider.moved(Math.round(value))

            background: Rectangle {
                x: ctrl.leftPadding
                y: ctrl.topPadding + ctrl.availableHeight / 2 - height / 2
                width: ctrl.availableWidth
                height: 4
                color: Theme.tileOff
                Rectangle {
                    width: ctrl.visualPosition * parent.width
                    height: parent.height
                    color: Theme.accent
                }
            }
            handle: Rectangle {
                x: ctrl.leftPadding + ctrl.visualPosition * (ctrl.availableWidth - width)
                y: ctrl.topPadding + ctrl.availableHeight / 2 - height / 2
                width: 12
                height: 26
                color: Theme.text
            }
        }
    }

    component NavRow: Rectangle {
        id: navItem
        property string title: ""
        property string detail: ""
        signal clicked()
        height: Math.round(Theme.touchTarget * 1.18)
        color: navTap.pressed ? Theme.tileOff : Theme.panel

        Column {
            anchors.left: parent.left
            anchors.leftMargin: Theme.largeSpacing
            anchors.right: chevron.left
            anchors.rightMargin: Theme.smallSpacing
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: navItem.title
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                visible: navItem.detail !== ""
                text: navItem.detail
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }
        }
        Text {
            id: chevron
            anchors.right: parent.right
            anchors.rightMargin: Theme.largeSpacing
            anchors.verticalCenter: parent.verticalCenter
            text: "›"
            color: Theme.textMuted
            font.pixelSize: Theme.fontLarge
        }
        TapHandler { id: navTap; onTapped: navItem.clicked() }
    }

    component CategoryTileRow: Rectangle {
        id: catRow
        property string glyph: ""
        property string title: ""
        property string subtitle: ""
        signal clicked()

        width: parent ? parent.width : 0
        height: Math.round(Theme.touchTarget * 1.45)
        color: rowTap.pressed ? Theme.panel : "transparent"

        Rectangle {
            id: iconBox
            width: Math.round(Theme.touchTarget * 0.92)
            height: width
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            color: "transparent"
            border.width: 1
            border.color: Theme.accent
            Text {
                anchors.centerIn: parent
                text: catRow.glyph
                color: Theme.accent
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
        }

        Column {
            anchors.left: iconBox.right
            anchors.leftMargin: Theme.largeSpacing
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Text {
                width: parent.width
                elide: Text.ElideRight
                text: catRow.title
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Normal
                font.pixelSize: Math.round(Theme.fontMedium * 1.15)
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: catRow.subtitle
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }
        }

        TapHandler { id: rowTap; onTapped: catRow.clicked() }
    }

    component SectionHeader: Text {
        color: Theme.accent
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        font.letterSpacing: 0.8
    }

    // ------------------------------------------------------------------
    // PIN setup flow overlay
    // ------------------------------------------------------------------
    property string pinStep: ""        // "", "verify", "new", "confirm", "remove"
    property string pinOld: ""
    property string pinFirst: ""

    function startPinSetup() {
        pinOld = ""; pinFirst = ""
        pinStep = ShellSettings.hasPin ? "verify" : "new"
        pinPad.reset()
    }
    function startPinRemove() { pinStep = "remove"; pinPad.reset() }
    function lockoutMessage() {
        const left = ShellSettings.pinLockoutRemaining()
        return left > 0 ? qsTr("Too many attempts. Try again in %1 s").arg(left) : qsTr("Wrong PIN")
    }

    Rectangle {
        id: pinOverlay
        anchors.fill: parent
        visible: page.pinStep !== ""
        color: Theme.background
        z: 30
        PinPad {
            id: pinPad
            anchors.fill: parent
            prompt: page.pinStep === "verify" ? qsTr("Enter current PIN")
                  : page.pinStep === "remove" ? qsTr("Enter PIN to remove it")
                  : page.pinStep === "confirm" ? qsTr("Confirm new PIN")
                  : qsTr("Choose a PIN (4-8 digits)")
            onCancelled: page.pinStep = ""
            onSubmitted: (pin) => {
                if (page.pinStep === "verify") {
                    if (ShellSettings.checkPin(pin)) { page.pinOld = pin; page.pinStep = "new"; pinPad.reset() }
                    else pinPad.fail(page.lockoutMessage())
                } else if (page.pinStep === "remove") {
                    if (ShellSettings.clearPin(pin)) page.pinStep = ""
                    else pinPad.fail(page.lockoutMessage())
                } else if (page.pinStep === "new") {
                    page.pinFirst = pin; page.pinStep = "confirm"; pinPad.reset()
                } else if (page.pinStep === "confirm") {
                    if (pin === page.pinFirst && ShellSettings.setPin(page.pinOld, pin)) {
                        page.pinStep = ""
                    } else {
                        page.pinStep = "new"
                        pinPad.fail(qsTr("The PINs did not match. Try again."))
                    }
                }
            }
        }
    }

    Dialog {
        id: powerConfirm
        property string action: ""
        modal: true
        anchors.centerIn: parent
        title: qsTr("Confirm power action")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: SystemControl.powerAction(action)
    }

    function askPowerAction(action, label) {
        powerConfirm.action = action
        powerConfirm.title = qsTr("Are you sure you want to %1?").arg(label)
        powerConfirm.open()
    }

    // Helper for main category list & search filtering
    readonly property var categories: [
        {
            id: "system",
            glyph: "⊞",
            title: qsTr("System"),
            subtitle: qsTr("Display, sound, notifications, power"),
            keywords: "display brightness sound volume notifications quiet hours power battery about"
        },
        {
            id: "devices",
            glyph: "⇄",
            title: qsTr("Devices"),
            subtitle: SystemControl.bluetoothEnabled ? qsTr("Bluetooth is on") : qsTr("Bluetooth, external displays"),
            keywords: "bluetooth pair devices mouse keyboard screen"
        },
        {
            id: "network",
            glyph: "◔",
            title: qsTr("Network & wireless"),
            subtitle: SystemControl.airplaneMode
                      ? qsTr("Airplane mode is on")
                      : (SystemControl.wifiEnabled ? qsTr("Wi-Fi on, airplane mode") : qsTr("Wi-Fi off, airplane mode")),
            keywords: "wifi wi-fi wireless network airplane mode internet"
        },
        {
            id: "personalization",
            glyph: "◫",
            title: qsTr("Personalization"),
            subtitle: qsTr("Background, accent color, Start, lock screen"),
            keywords: "theme dark light accent color start tiles wallpaper lock screen"
        },
        {
            id: "accounts",
            glyph: "◉",
            title: qsTr("Accounts & sign-in"),
            subtitle: ShellSettings.hasPin ? qsTr("PIN lock active") : qsTr("Sign-in options, PIN, lock delay"),
            keywords: "pin security password lock sign out"
        },
        {
            id: "language",
            glyph: "⌨",
            title: qsTr("Time & language"),
            subtitle: qsTr("Keyboard layouts (%1)").arg(ShellSettings.keyboardLayouts.join(", ").toUpperCase()),
            keywords: "keyboard language persian english farsi layout"
        },
        {
            id: "widgets",
            glyph: "▦",
            title: qsTr("Widgets"),
            subtitle: qsTr("Add live widgets to Start"),
            keywords: "widget widgets start clock calendar system monitor note stopwatch quick actions"
        },
        {
            id: "power",
            glyph: "⏻",
            title: qsTr("Power & session"),
            subtitle: qsTr("Lock, sleep, restart, shut down"),
            keywords: "shutdown restart reboot suspend lock logout"
        }
    ]

    function matchesSearch(cat) {
        const q = page.searchQuery.trim().toLowerCase()
        if (q === "") return true
        return cat.title.toLowerCase().indexOf(q) >= 0
            || cat.subtitle.toLowerCase().indexOf(q) >= 0
            || cat.keywords.indexOf(q) >= 0
    }

    // ------------------------------------------------------------------
    // VIEW 1: Main Caspian Settings Hub
    // ------------------------------------------------------------------
    Flickable {
        id: hubView
        anchors.fill: parent
        visible: opacity > 0.01
        opacity: page.currentCategory === "" ? 1.0 : 0.0
        x: page.currentCategory === "" ? 0 : -40
        contentWidth: width
        contentHeight: hubCol.height + Theme.largeSpacing * 3
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Behavior on x { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

        Column {
            id: hubCol
            x: Theme.largeSpacing
            width: parent.width - Theme.largeSpacing * 2
            spacing: Theme.smallSpacing * 1.5

            Item { width: 1; height: Theme.smallSpacing }

            Text {
                text: qsTr("SETTINGS")
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Math.round(Theme.fontLarge * 1.45)
            }

            // Caspian style "Find a setting" search box
            Rectangle {
                width: parent.width
                height: Math.round(Theme.touchTarget * 0.95)
                color: Theme.dark ? "#111111" : "#ffffff"
                border.width: 2
                border.color: searchInput.activeFocus ? Theme.accent : Theme.border

                TextInput {
                    id: searchInput
                    anchors.left: parent.left
                    anchors.right: clearBtn.left
                    anchors.leftMargin: Theme.largeSpacing * 0.7
                    anchors.rightMargin: Theme.smallSpacing
                    anchors.verticalCenter: parent.verticalCenter
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMedium
                    clip: true
                    onTextChanged: page.searchQuery = text

                    Text {
                        anchors.fill: parent
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("Find a setting")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontMedium
                        visible: searchInput.text === "" && !searchInput.activeFocus
                    }
                }

                Text {
                    id: clearBtn
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.largeSpacing * 0.7
                    anchors.verticalCenter: parent.verticalCenter
                    text: searchInput.text !== "" ? "✕" : "⌕"
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontMedium
                    TapHandler {
                        onTapped: {
                            if (searchInput.text !== "") searchInput.text = ""
                            else searchInput.forceActiveFocus()
                        }
                    }
                }
            }

            Item { width: 1; height: Theme.smallSpacing }

            Repeater {
                model: page.categories
                delegate: CategoryTileRow {
                    visible: page.matchesSearch(modelData)
                    glyph: modelData.glyph
                    title: modelData.title
                    subtitle: modelData.subtitle
                    onClicked: page.currentCategory = modelData.id
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // VIEW 2: Category Subpage (Slide-in Flat Detail Page)
    // ------------------------------------------------------------------
    Item {
        id: subView
        anchors.fill: parent
        visible: opacity > 0.01
        opacity: page.currentCategory !== "" ? 1.0 : 0.0
        x: page.currentCategory !== "" ? 0 : 48

        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Behavior on x { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

        // Sticky Caspian Subpage Header
        Column {
            id: subHeader
            x: Theme.largeSpacing
            y: Theme.smallSpacing
            width: parent.width - Theme.largeSpacing * 2
            spacing: 2

            Row {
                spacing: Theme.smallSpacing
                Text {
                    text: "←"
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMedium
                    anchors.verticalCenter: parent.verticalCenter
                }
                Text {
                    text: qsTr("SETTINGS")
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    font.letterSpacing: 1
                    anchors.verticalCenter: parent.verticalCenter
                }
                TapHandler { onTapped: page.currentCategory = "" }
            }

            Text {
                width: parent.width
                elide: Text.ElideRight
                text: {
                    switch (page.currentCategory) {
                    case "system": return qsTr("system")
                    case "devices": return qsTr("devices")
                    case "network": return qsTr("network & wireless")
                    case "personalization": return qsTr("personalization")
                    case "accounts": return qsTr("accounts & sign-in")
                    case "language": return qsTr("time & language")
                    case "power": return qsTr("power & session")
                    default: return ""
                    }
                }
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Math.round(Theme.fontLarge * 1.55)
            }
        }

        Flickable {
            anchors.top: subHeader.bottom
            anchors.topMargin: Theme.largeSpacing
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            contentWidth: width
            contentHeight: subCol.height + Theme.largeSpacing * 3
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: subCol
                x: Theme.largeSpacing
                width: parent.width - Theme.largeSpacing * 2
                spacing: Theme.largeSpacing

                // ======================================================
                // 1. SYSTEM (Display, Sound, Notifications, Screen off, About)
                // ======================================================
                Column {
                    visible: page.currentCategory === "system"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("DISPLAY") }

                    FlatSlider {
                        width: parent.width
                        visible: SystemControl.brightnessAvailable
                        label: qsTr("Brightness level")
                        value: SystemControl.brightness
                        onMoved: (v) => SystemControl.setBrightness(v)
                    }

                    Text {
                        text: qsTr("Screen turns off after")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }
                    Segmented {
                        width: parent.width
                        current: ShellSettings.screenOffSeconds
                        options: [
                            { label: qsTr("30 s"), value: 30 },
                            { label: qsTr("1 min"), value: 60 },
                            { label: qsTr("2 min"), value: 120 },
                            { label: qsTr("5 min"), value: 300 },
                            { label: qsTr("Never"), value: 0 }
                        ]
                        onPicked: (v) => ShellSettings.screenOffSeconds = v
                    }

                    NavRow {
                        width: parent.width
                        title: qsTr("Advanced display settings")
                        detail: qsTr("Screen resolution and layout")
                        onClicked: SystemControl.openDisplaySettings()
                    }

                    SectionHeader { text: qsTr("SOUND & NOTIFICATIONS") }

                    FlatSlider {
                        width: parent.width
                        visible: SystemControl.volumeAvailable
                        label: qsTr("Media & system volume")
                        value: SystemControl.volume
                        onMoved: (v) => SystemControl.setVolume(v)
                    }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Quiet hours (no pop-up banners)")
                        checked: ShellSettings.dnd
                        onToggled: (v) => ShellSettings.dnd = v
                    }

                    NavRow {
                        width: parent.width
                        title: qsTr("Sound devices")
                        detail: qsTr("Output and input audio settings")
                        onClicked: SystemControl.openSoundSettings()
                    }

                    // ---- memory: the 2 GB budget the shell is built for.
                    // Everything here is on demand: nothing is killed unless the
                    // user taps, or the pressure policy has to.
                    SectionHeader { text: qsTr("MEMORY") }

                    Column {
                        width: parent.width
                        spacing: Theme.smallSpacing

                        Text {
                            width: parent.width
                            text: qsTr("%1% free · profile %2")
                                  .arg(AppLifecycle.availablePct)
                                  .arg(AppLifecycle.deviceProfile)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                        }
                        Rectangle {
                            width: parent.width
                            height: 8
                            color: Theme.tileOff
                            Rectangle {
                                width: parent.width * Math.max(0, Math.min(100,
                                      100 - AppLifecycle.availablePct)) / 100
                                height: parent.height
                                color: AppLifecycle.pressure === "critical" ? "#e51400"
                                     : AppLifecycle.pressure === "warn" ? "#f0a30a"
                                     : Theme.accent
                            }
                        }
                        Text {
                            width: parent.width
                            text: qsTr("%1 MB free of %2 MB · %3 background app(s)")
                                  .arg(Math.round(AppLifecycle.availableMemoryKb / 1024))
                                  .arg(Math.round(AppLifecycle.totalMemoryKb / 1024))
                                  .arg(AppLifecycle.backgroundApps)
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.WordWrap
                        }
                    }

                    Row {
                        width: parent.width
                        spacing: Theme.smallSpacing
                        Rectangle {
                            width: (parent.width - Theme.smallSpacing) / 2
                            height: Math.round(Theme.touchTarget * 1.2)
                            color: memTap.pressed ? Theme.accent : Theme.panel
                            Text {
                                anchors.centerIn: parent
                                width: parent.width - Theme.largeSpacing
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                                text: qsTr("Free background apps")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                            }
                            TapHandler {
                                id: memTap
                                onTapped: {
                                    const n = AppLifecycle.freeBackgroundApps()
                                    page.toastRequested(qsTr("Closed %n background app(s)", "", n))
                                }
                            }
                        }
                        Rectangle {
                            width: (parent.width - Theme.smallSpacing) / 2
                            height: Math.round(Theme.touchTarget * 1.2)
                            color: cacheTap.pressed ? Theme.accent : Theme.panel
                            Text {
                                anchors.centerIn: parent
                                width: parent.width - Theme.largeSpacing
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                                text: qsTr("Clear caches")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                            }
                            TapHandler {
                                id: cacheTap
                                onTapped: {
                                    const ok = AppLifecycle.trimCaches()
                                    page.toastRequested(ok ? qsTr("Caches released")
                                                   : qsTr("Needs root to clear the page cache"))
                                }
                            }
                        }
                    }

                    SectionHeader { text: qsTr("ABOUT") }

                    Rectangle {
                        width: parent.width
                        height: aboutCol.height + Theme.largeSpacing * 1.4
                        color: Theme.panel
                        Column {
                            id: aboutCol
                            x: Theme.largeSpacing
                            y: Theme.largeSpacing * 0.7
                            width: parent.width - Theme.largeSpacing * 2
                            spacing: 4
                            Text {
                                text: qsTr("Caspian Shell")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontMedium
                            }
                            Text {
                                // Real distro + version from /etc/os-release
                                // (falls back to the build string while loading).
                                text: page.osName.length
                                      ? page.osName + (page.osVersion.length ? " " + page.osVersion : "")
                                      : qsTr("Caspian 2.0 • Qt 6 / QML Wayland shell")
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.WordWrap
                                width: parent.width
                            }
                            Text {
                                text: qsTr("Kernel: ") + (page.kernel.length ? page.kernel : "—")
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                visible: page.kernel.length > 0
                            }
                            Text {
                                text: page.cpuModel
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                wrapMode: Text.WordWrap
                                width: parent.width
                                visible: page.cpuModel.length > 0
                            }
                            Text {
                                text: (page.cpuCores > 0 ? page.cpuCores + " " + qsTr("cores") + " · " : "")
                                      + (page.memTotal.length ? page.memTotal + " " + qsTr("RAM") : "")
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall
                                visible: page.cpuCores > 0 || page.memTotal.length > 0
                            }
                        }
                    }
                }

                // ======================================================
                // 2. DEVICES (Bluetooth & Peripherals)
                // ======================================================
                Column {
                    visible: page.currentCategory === "devices"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("BLUETOOTH") }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Bluetooth")
                        checked: SystemControl.bluetoothEnabled
                        onToggled: SystemControl.toggleBluetooth()
                    }

                    NavRow {
                        width: parent.width
                        title: qsTr("Manage Bluetooth devices")
                        detail: SystemControl.bluetoothEnabled
                                ? qsTr("Pair headphones, keyboards, and mice")
                                : qsTr("Turn on Bluetooth to discover devices")
                        onClicked: SystemControl.openBluetoothSettings()
                    }
                }

                // ======================================================
                // 3. NETWORK & WIRELESS (Wi-Fi & Airplane Mode)
                // ======================================================
                Column {
                    visible: page.currentCategory === "network"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("WI-FI") }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Wi-Fi networking")
                        checked: SystemControl.wifiEnabled
                        onToggled: SystemControl.toggleWifi()
                    }

                    NavRow {
                        width: parent.width
                        title: qsTr("Wi-Fi networks")
                        detail: NetworkService.available
                                ? qsTr("View and connect to nearby access points")
                                : qsTr("Open system network manager")
                        onClicked: {
                            if (NetworkService.available) page.wifiRequested()
                            else SystemControl.openNetworkSettings()
                        }
                    }

                    SectionHeader { text: qsTr("AIRPLANE MODE") }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Airplane mode")
                        checked: SystemControl.airplaneMode
                        onToggled: SystemControl.toggleAirplaneMode()
                    }
                }

                // ======================================================
                // 4. PERSONALIZATION (Theme, Accent, Start, Lock Screen)
                // ======================================================
                Column {
                    visible: page.currentCategory === "personalization"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("COLORS") }

                    Text {
                        text: qsTr("Choose your mode")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }
                    Row {
                        spacing: 6
                        Repeater {
                            model: [
                                { label: qsTr("Dark"), dark: true },
                                { label: qsTr("Light"), dark: false }
                            ]
                            delegate: Rectangle {
                                readonly property bool sel: ShellSettings.dark === modelData.dark
                                width: (subCol.width - 6) / 2
                                height: Math.round(Theme.touchTarget * 1.1)
                                color: modelData.dark ? "#000000" : "#ffffff"
                                border.width: sel ? 3 : 1
                                border.color: sel ? Theme.accent : Theme.border
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: modelData.dark ? "#ffffff" : "#000000"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMedium
                                }
                                TapHandler { onTapped: ShellSettings.dark = modelData.dark }
                            }
                        }
                    }

                    Text {
                        text: qsTr("Choose your accent color")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }
                    Grid {
                        id: swatches
                        columns: 5
                        spacing: 6
                        readonly property real cell: Math.floor((subCol.width - spacing * 4) / 5)
                        Repeater {
                            model: Theme.accentPalette
                            delegate: Rectangle {
                                readonly property bool sel: Qt.colorEqual(ShellSettings.accentColor, modelData)
                                width: swatches.cell
                                height: swatches.cell
                                color: modelData
                                border.width: sel ? 3 : 0
                                border.color: Theme.text
                                Text {
                                    anchors.centerIn: parent
                                    visible: parent.sel
                                    text: "✓"
                                    color: "#ffffff"
                                    font.pixelSize: Math.round(parent.height * 0.5)
                                }
                                TapHandler { onTapped: ShellSettings.accentColor = modelData }
                            }
                        }
                    }

                    SectionHeader { text: qsTr("START") }

                    NavRow {
                        width: parent.width
                        title: qsTr("Start & lock screen background")
                        detail: ShellSettings.hasWallpaper ? qsTr("Custom wallpaper active") : qsTr("None (solid background)")
                        onClicked: page.wallpaperRequested()
                    }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Show more tiles")
                        checked: ShellSettings.moreTiles
                        onToggled: (v) => ShellSettings.moreTiles = v
                    }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Make tiles transparent")
                        checked: ShellSettings.transparentTiles
                        onToggled: (v) => ShellSettings.transparentTiles = v
                    }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Square corners")
                        checked: ShellSettings.cornerStyle === "square"
                        onToggled: (v) => ShellSettings.cornerStyle = v ? "square" : "rounded"
                    }
                }

                // ======================================================
                // 5. ACCOUNTS & SIGN-IN (PIN & Lock Timing)
                // ======================================================
                Column {
                    visible: page.currentCategory === "accounts"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("SIGN-IN OPTIONS") }

                    NavRow {
                        width: parent.width
                        title: ShellSettings.hasPin ? qsTr("Change PIN") : qsTr("Add a PIN")
                        detail: ShellSettings.hasPin ? qsTr("PIN is required to unlock") : qsTr("Protect the lock screen with 4-8 digits")
                        onClicked: page.startPinSetup()
                    }

                    NavRow {
                        visible: ShellSettings.hasPin
                        width: parent.width
                        title: qsTr("Remove PIN")
                        detail: qsTr("Anyone can unlock the device")
                        onClicked: page.startPinRemove()
                    }

                    SectionHeader { text: qsTr("REQUIRE SIGN-IN") }

                    Text {
                        text: qsTr("If you've been away, when should the device require you to sign in again?")
                        width: parent.width
                        wrapMode: Text.WordWrap
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }
                    Segmented {
                        width: parent.width
                        current: ShellSettings.lockDelaySeconds
                        options: [
                            { label: qsTr("Every time"), value: 0 },
                            { label: qsTr("1 min"), value: 60 },
                            { label: qsTr("5 min"), value: 300 },
                            { label: qsTr("Never"), value: -1 }
                        ]
                        onPicked: (v) => ShellSettings.lockDelaySeconds = v
                    }
                }

                // ======================================================
                // 6. TIME & LANGUAGE (Keyboard Layouts)
                // ======================================================
                Column {
                    visible: page.currentCategory === "widgets"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("WIDGETS") }

                    Text {
                        text: qsTr("Widgets appear in Start next to app icons. Press and hold one in Start to move or remove it.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WordWrap
                        width: parent.width
                    }

                    SectionHeader { text: qsTr("APP WIDGETS") }

                    Text {
                        visible: page.appWidgets.length === 0
                        text: qsTr("Installed apps that have a widget will appear here.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        wrapMode: Text.WordWrap
                        width: parent.width
                    }

                    Repeater {
                        model: page.appWidgets

                        delegate: NavRow {
                            required property var modelData
                            width: parent ? parent.width : 0
                            title: modelData.name
                            detail: qsTr("App widget, %1").arg(modelData.widgetSize)
                            onClicked: {
                                const size = modelData.widgetSize === "small" ? 0
                                           : (modelData.widgetSize === "wide" ? 2 : 1)
                                const ok = page.addToStart("appwidget:" + modelData.desktopId,
                                                           modelData.name, modelData.widget, size)
                                page.toastRequested(ok ? qsTr("%1 added to Start").arg(modelData.name)
                                                       : qsTr("%1 is already on Start").arg(modelData.name))
                            }
                        }
                    }

                    SectionHeader { text: qsTr("BUILT-IN WIDGETS") }

                    Repeater {
                        model: [
                            { kind: "clock",        name: qsTr("Clock"),         size: 1, desc: qsTr("Time and date") },
                            { kind: "calendar",     name: qsTr("Calendar"),      size: 2, desc: qsTr("Today and the next days") },
                            { kind: "quickactions", name: qsTr("Quick actions"), size: 1, desc: qsTr("Settings, Wi-Fi, phone and lock") },
                            { kind: "system",       name: qsTr("System status"), size: 2, desc: qsTr("CPU and memory use") },
                            { kind: "note",         name: qsTr("Quick note"),    size: 1, desc: qsTr("A short note kept on this device") },
                            { kind: "stopwatch",    name: qsTr("Stopwatch"),     size: 1, desc: qsTr("Start, pause and reset timing") }
                        ]

                        delegate: NavRow {
                            required property var modelData
                            width: parent ? parent.width : 0
                            title: modelData.name
                            detail: modelData.desc
                            onClicked: {
                                const ok = page.addToStart("widget:" + modelData.kind,
                                                           modelData.name, "", modelData.size)
                                page.toastRequested(ok ? qsTr("%1 added to Start").arg(modelData.name)
                                                       : qsTr("%1 is already on Start").arg(modelData.name))
                            }
                        }
                    }
                }

                Column {
                    visible: page.currentCategory === "language"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("KEYBOARD") }

                    Text {
                        text: qsTr("Select active on-screen keyboard layouts")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("English (US)")
                        checked: ShellSettings.keyboardLayouts.indexOf("en") >= 0
                        onToggled: (v) => {
                            const l = ShellSettings.keyboardLayouts.filter(function (x) { return x !== "en" })
                            if (v) l.unshift("en")
                            ShellSettings.keyboardLayouts = l
                            checked = ShellSettings.keyboardLayouts.indexOf("en") >= 0
                        }
                    }

                    ToggleSwitch {
                        width: parent.width
                        label: qsTr("Persian (فارسی)")
                        checked: ShellSettings.keyboardLayouts.indexOf("fa") >= 0
                        onToggled: (v) => {
                            const l = ShellSettings.keyboardLayouts.filter(function (x) { return x !== "fa" })
                            if (v) l.push("fa")
                            ShellSettings.keyboardLayouts = l
                            checked = ShellSettings.keyboardLayouts.indexOf("fa") >= 0
                        }
                    }
                }

                // ======================================================
                // 7. POWER & SESSION
                // ======================================================
                Column {
                    visible: page.currentCategory === "power"
                    width: parent.width
                    spacing: Theme.largeSpacing

                    SectionHeader { text: qsTr("DEVICE POWER") }

                    Repeater {
                        model: [
                            { title: qsTr("Lock screen"), detail: qsTr("Lock the current session immediately"), action: "lock" },
                            { title: qsTr("Sleep / Suspend"), detail: qsTr("Put the device into low-power state"), action: "suspend" },
                            { title: qsTr("Restart"), detail: qsTr("Reboot the Raspberry Pi / Linux system"), action: "reboot" },
                            { title: qsTr("Shut down"), detail: qsTr("Safely power off the device"), action: "shutdown" },
                            { title: qsTr("Sign out"), detail: qsTr("Exit the Wayland shell session"), action: "logout" }
                        ]
                        delegate: NavRow {
                            width: parent.width
                            title: modelData.title
                            detail: modelData.detail
                            onClicked: {
                                if (modelData.action === "lock") page.lockRequested()
                                else page.askPowerAction(modelData.action, modelData.title)
                            }
                        }
                    }
                }
            }
        }
    }
}