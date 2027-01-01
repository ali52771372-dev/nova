// ActionCenter.qml - Hybrid Metro-Android action center.
//
// Preserves all SystemControl, ShellSettings, NotificationServer logic
// and signals from the original shell component while adopting the hybrid
// Windows Phone + Android visual layout (low-overhead, no blur shaders).

import QtQuick
import QtQuick.Controls
import caspian.shell

Rectangle {
    id: ac

    color: "transparent"
    clip: true

    property bool expanded: false

    signal settingsRequested()
    signal lockRequested()
    signal networkRequested()
    signal phoneRequested()
    signal screenshotRequested()
    signal notificationCountChanged(int count)

    function addNotification(app, title, body, notificationId) {
        if (notificationId !== undefined && notificationId > 0) {
            for (let i = 0; i < notifications.count; ++i) {
                if (notifications.get(i).notificationId === notificationId) {
                    notifications.setProperty(i, "title", title)
                    notifications.setProperty(i, "body", body)
                    notifications.setProperty(i, "time",
                                              Qt.formatTime(new Date(), "hh:mm"))
                    return
                }
            }
        }

        notifications.insert(0, {
            app: app,
            title: title,
            body: body,
            notificationId: notificationId || 0,
            time: Qt.formatTime(new Date(), "hh:mm")
        })

        notificationCountChanged(notifications.count)
    }

    function clearNotifications() {
        notifications.clear()
        notificationCountChanged(0)
    }

    function removeNotification(row) {
        if (row >= 0 && row < notifications.count) {
            notifications.remove(row)
            notificationCountChanged(notifications.count)
        }
    }

    function removeNotificationById(notificationId) {
        let changed = false

        for (let i = notifications.count - 1; i >= 0; --i) {
            if (notifications.get(i).notificationId === notificationId) {
                notifications.remove(i)
                changed = true
            }
        }

        if (changed)
            notificationCountChanged(notifications.count)
    }

    function syncActions() {
        for (let i = 0; i < actions.count; ++i) {
            const c = actions.get(i).command
            let on = false

            if (c === "wifi")
                on = SystemControl.wifiEnabled
            else if (c === "bluetooth")
                on = SystemControl.bluetoothEnabled
            else if (c === "airplane")
                on = SystemControl.airplaneMode
            else if (c === "dnd")
                on = ShellSettings.dnd
            else if (c === "torch")
                on = SystemControl.flashlight
            else
                continue

            if (actions.get(i).active !== on)
                actions.setProperty(i, "active", on)
        }
    }

    function triggerAction(command) {
        if (command === "settings")
            ac.settingsRequested()
        else if (command === "lock")
            ac.lockRequested()
        else if (command === "sound")
            SystemControl.openSoundSettings()
        else if (command === "display")
            SystemControl.openDisplaySettings()
        else if (command === "network") {
            if (NetworkService.available)
                ac.networkRequested()
            else
                SystemControl.openNetworkSettings()
        }
        else if (command === "wifi")
            SystemControl.toggleWifi()
        else if (command === "bluetooth")
            SystemControl.toggleBluetooth()
        else if (command === "airplane")
            SystemControl.toggleAirplaneMode()
        else if (command === "dnd")
            ShellSettings.dnd = !ShellSettings.dnd
        else if (command === "torch")
            SystemControl.toggleFlashlight()
        else if (command === "shot")
            ac.screenshotRequested()
        else if (command === "phone")
            ac.phoneRequested()
    }

    function longPressAction(command) {
        if (command === "wifi" || command === "network")
            ac.networkRequested()
        else if (command === "bluetooth")
            SystemControl.openBluetoothSettings()
    }

    Component.onCompleted: {
        SystemControl.refresh()
        syncActions()
    }

    Timer {
        interval: 12000
        running: ac.visible
        repeat: true
        onTriggered: SystemControl.refresh()
    }

    onVisibleChanged: {
        if (visible)
            SystemControl.refresh()
    }

    Connections {
        target: SystemControl
        function onStateChanged() {
            ac.syncActions()
        }
    }

    Connections {
        target: ShellSettings
        function onDndChanged() {
            ac.syncActions()
        }
    }

    Connections {
        target: typeof NotificationServer !== "undefined"
                ? NotificationServer : null

        function onNotificationReceived(notificationId, appName, summary, body) {
            ac.addNotification(appName, summary, body, notificationId)
        }

        function onNotificationDismissed(notificationId) {
            ac.removeNotificationById(notificationId)
        }
    }

    ListModel {
        id: notifications
    }

    ListModel {
        id: actions

        // Row 1 (wide 2x1 hybrid tiles)
        ListElement { name: "Wi-Fi";        glyph: "wifi";    active: false; command: "wifi" }
        ListElement { name: "Bluetooth";    glyph: "bt";      active: false; command: "bluetooth" }
        // Row 2 (3-column tiles)
        ListElement { name: "Airplane";     glyph: "plane";   active: false; command: "airplane" }
        ListElement { name: "Quiet hours";  glyph: "moon";    active: false; command: "dnd" }
        ListElement { name: "Flashlight";   glyph: "torch";   active: false; command: "torch" }
        // Row 3 (3-column tiles - shown when expanded)
        ListElement { name: "Screenshot";   glyph: "shot";    active: false; command: "shot" }
        ListElement { name: "Phone";        glyph: "call";    active: false; command: "phone" }
        ListElement { name: "Networks";     glyph: "wifi";    active: false; command: "network" }
        // Row 4 (3-column tiles - shown when expanded)
        ListElement { name: "Sound";        glyph: "sound";   active: false; command: "sound" }
        ListElement { name: "Display";      glyph: "display"; active: false; command: "display" }
        ListElement { name: "Lock";         glyph: "lock";    active: false; command: "lock" }
        ListElement { name: "All settings"; glyph: "gear";    active: false; command: "settings" }
    }

    readonly property int shown: expanded ? actions.count : 5
    readonly property real gap: 8
    readonly property real sidePad: Theme.largeSpacing + Theme.smallSpacing
    readonly property real contentWidth: width - sidePad * 2

    // ---- Neutral dark glass-slate palette (no purple tint) ----------
    readonly property bool dk: Theme.dark
    readonly property color panelTint:  dk ? Qt.rgba(0.04, 0.045, 0.055, 0.96)
                                           : Qt.rgba(0.94, 0.95, 0.96, 0.96)
    readonly property color panelEdge:  Qt.rgba(1, 1, 1, dk ? 0.10 : 0.65)
    readonly property color cardFill:   dk ? Qt.rgba(0.12, 0.13, 0.15, 0.84)
                                           : Qt.rgba(1, 1, 1, 0.82)
    readonly property color cardEdge:   dk ? Qt.rgba(1, 1, 1, 0.09)
                                           : Qt.rgba(0, 0, 0, 0.08)
    readonly property color activeTile: Theme.accent
    readonly property real  tileRadius: Theme.radiusSmall
    readonly property real  cardRadius: Theme.radiusMedium

    component HybridSlider: Slider {
        id: hs
        implicitHeight: 28
        background: Rectangle {
            x: hs.leftPadding
            y: hs.topPadding + hs.availableHeight / 2 - height / 2
            width: hs.availableWidth
            height: 3
            radius: 1.5
            color: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.22)
            Rectangle {
                width: Math.max(0, hs.handle.x + hs.handle.width / 2)
                height: parent.height
                radius: 1.5
                opacity: hs.enabled ? 1 : 0.35
                color: Theme.accent
            }
        }
        handle: Rectangle {
            x: hs.leftPadding + hs.visualPosition * (hs.availableWidth - width)
            y: hs.topPadding + hs.availableHeight / 2 - height / 2
            width: hs.pressed ? 18 : 14
            height: width
            radius: width / 2
            color: "#ffffff"
            opacity: hs.enabled ? 1 : 0.5
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.35)
            Behavior on width { NumberAnimation { duration: 80 } }
        }
    }

    // Reusable hybrid tile with anchored top icon slot and bottom text slot
    component QuickTile: Item {
        id: qtTile
        property string tileName: ""
        property string tileGlyph: ""
        property bool tileActive: false
        property string tileCommand: ""
        property string tileSubtitle: ""
        property bool wide: false

        scale: qtTap.pressed ? 0.97 : 1.0
        Behavior on scale {
            NumberAnimation { duration: 90; easing.type: Easing.OutQuad }
        }

        Rectangle {
            anchors.fill: parent
            radius: ac.tileRadius
            color: qtTile.tileActive ? ac.activeTile : ac.cardFill
            border.width: 1
            border.color: qtTile.tileActive
                          ? Qt.rgba(1, 1, 1, 0.24) : ac.cardEdge
            Behavior on color { ColorAnimation { duration: 140 } }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 1
                height: Math.min(22, parent.height * 0.32)
                radius: Math.max(0, parent.radius - 1)
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.rgba(1, 1, 1, qtTile.tileActive ? 0.14 : 0.04) }
                    GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0.0) }
                }
            }
        }

        // 1) Top icon slot
        Item {
            id: iconSlot
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.topMargin: 10
            height: qtTile.wide ? 26 : 24
            clip: true

            Canvas {
                visible: qtTile.tileGlyph === "wifi"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 22
                height: 22

                property color ink: qtTile.tileActive ? Theme.textOnAccent : Theme.text
                onInkChanged: requestPaint()

                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    c.strokeStyle = ink
                    c.fillStyle = ink
                    c.lineWidth = 2.0
                    c.lineCap = "round"
                    const cx = width / 2
                    const cy = height * 0.88
                    for (let r = 1; r <= 3; ++r) {
                        c.beginPath()
                        c.arc(cx, cy, width * 0.16 * r + width * 0.06,
                              Math.PI * 1.22, Math.PI * 1.78)
                        c.stroke()
                    }
                    c.beginPath()
                    c.arc(cx, cy, 2.0, 0, Math.PI * 2)
                    c.fill()
                }
            }

            Text {
                visible: qtTile.tileGlyph !== "wifi"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: ({
                    bt: "ᛒ",
                    gear: "⚙",
                    plane: "✈",
                    lock: "▣",
                    sound: "♫",
                    display: "☼",
                    moon: "☾",
                    torch: "✦",
                    shot: "▢",
                    call: "✆"
                })[qtTile.tileGlyph] || "■"
                color: qtTile.tileActive ? Theme.textOnAccent : Theme.text
                font.family: "DejaVu Sans"
                font.pixelSize: qtTile.wide ? 18 : 16
            }
        }

        // 2) Bottom text slot (strictly below iconSlot)
        Item {
            id: labelSlot
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: iconSlot.bottom
            anchors.bottom: parent.bottom
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.topMargin: 0
            anchors.bottomMargin: 6
            clip: true

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                spacing: 2

                Text {
                    width: parent.width
                    text: qtTile.tileName
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    color: qtTile.tileActive ? Theme.textOnAccent : Theme.text
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Math.round(Theme.fontSmall * 0.92)
                }

                Text {
                    visible: qtTile.tileSubtitle.length > 0
                    width: parent.width
                    text: qtTile.tileSubtitle
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    color: qtTile.tileActive
                           ? Qt.rgba(1, 1, 1, 0.85) : Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(Theme.fontSmall * 0.76)
                }
            }
        }

        TapHandler {
            id: qtTap
            longPressThreshold: 0.6
            onLongPressed: ac.longPressAction(qtTile.tileCommand)
            onTapped: ac.triggerAction(qtTile.tileCommand)
        }
    }

    // --------------------------------------------------
    // BACKGROUND PANEL
    // --------------------------------------------------

    Rectangle {
        id: sheet
        anchors.fill: parent
        color: ac.panelTint
        border.width: 0

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: ac.panelEdge
        }
    }

    // --------------------------------------------------
    // HEADER (ACTION & NOTIFICATIONS + DATE)
    // --------------------------------------------------

    Item {
        id: header
        x: ac.sidePad
        y: Theme.largeSpacing
        width: ac.contentWidth
        height: 44

        Column {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1

            Text {
                text: qsTr("ACTION & NOTIFICATIONS")
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Bold
                font.pixelSize: Math.round(Theme.fontMedium * 1.05)
                font.letterSpacing: 0.4
            }

            Text {
                text: qsTr("Quick Settings")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(Theme.fontSmall * 0.88)
            }
        }

        Text {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignRight
            text: Qt.formatDate(new Date(), "dddd,\nMMMM d")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(Theme.fontSmall * 0.84)
            lineHeight: 1.15
        }
    }

    // Everything between header and footer scrolls: expanded, the tiles are
    // taller than a TV screen and used to run underneath the footer buttons.
    Flickable {
        id: scroller
        anchors.top: header.bottom
        anchors.topMargin: Theme.smallSpacing + 4
        anchors.bottom: footerBar.top
        width: parent.width
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: list.y + Math.max(list.height,
                       notifications.count === 0 ? Theme.touchTarget : 0) + Theme.smallSpacing

        // --------------------------------------------------
        // QUICK ACTIONS: ROW 1 (2 WIDE TILES)
        // --------------------------------------------------

        Row {
            id: topRow
            x: ac.sidePad
            y: 0
            width: ac.contentWidth
            spacing: ac.gap

            QuickTile {
                width: (topRow.width - ac.gap) / 2
                height: Math.round(Theme.touchTarget * 1.72)
                wide: true
                tileName: actions.get(0).name
                tileGlyph: actions.get(0).glyph
                tileActive: actions.get(0).active
                tileCommand: actions.get(0).command
                tileSubtitle: tileActive ? qsTr("Connected") : qsTr("Off")
            }

            QuickTile {
                width: (topRow.width - ac.gap) / 2
                height: Math.round(Theme.touchTarget * 1.72)
                wide: true
                tileName: actions.get(1).name
                tileGlyph: actions.get(1).glyph
                tileActive: actions.get(1).active
                tileCommand: actions.get(1).command
                tileSubtitle: tileActive ? qsTr("On") : qsTr("Off")
            }
        }

        // --------------------------------------------------
        // QUICK ACTIONS: GRID (3 COLUMNS)
        // --------------------------------------------------

        Grid {
            id: grid
            x: ac.sidePad
            y: topRow.y + topRow.height + ac.gap
            width: ac.contentWidth
            columns: 3
            spacing: ac.gap

            Repeater {
                model: actions

                delegate: QuickTile {
                    visible: index >= 2 && index < ac.shown
                    width: (grid.width - ac.gap * 2) / 3
                    height: Math.round(Theme.touchTarget * 1.66)
                    tileName: model.name
                    tileGlyph: model.glyph
                    tileActive: model.active
                    tileCommand: model.command
                    tileSubtitle: (model.command === "airplane" ||
                                   model.command === "dnd" ||
                                   model.command === "torch")
                                  ? (model.active ? qsTr("On") : qsTr("Off"))
                                  : ""
                }
            }
        }

        // --------------------------------------------------
        // SPLIT SLIDER CARDS (BRIGHTNESS & VOLUME)
        // --------------------------------------------------

        Row {
            id: slidersRow
            x: ac.sidePad
            y: grid.y + grid.height + ac.gap + 2
            width: ac.contentWidth
            spacing: ac.gap

            Rectangle {
                width: (slidersRow.width - ac.gap) / 2
                height: Math.round(Theme.touchTarget * 1.56)
                radius: ac.cardRadius
                color: ac.cardFill
                border.width: 1
                border.color: ac.cardEdge

                Column {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    anchors.topMargin: 9
                    anchors.bottomMargin: 6
                    spacing: 2

                    Item {
                        width: parent.width
                        height: 18

                        Text {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("☼  Brightness")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Math.round(Theme.fontSmall * 0.88)
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: Math.round(brightnessSlider.value) + "%"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(Theme.fontSmall * 0.82)
                        }
                    }

                    HybridSlider {
                        id: brightnessSlider
                        width: parent.width
                        from: 1
                        to: 100
                        value: SystemControl.brightness
                        enabled: SystemControl.brightnessAvailable

                        onPressedChanged: {
                            if (!pressed && enabled)
                                SystemControl.setBrightness(value)
                        }
                    }
                }
            }

            Rectangle {
                width: (slidersRow.width - ac.gap) / 2
                height: Math.round(Theme.touchTarget * 1.56)
                radius: ac.cardRadius
                color: ac.cardFill
                border.width: 1
                border.color: ac.cardEdge

                Column {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    anchors.topMargin: 9
                    anchors.bottomMargin: 6
                    spacing: 2

                    Item {
                        width: parent.width
                        height: 18

                        Text {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("♫  Volume")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Math.round(Theme.fontSmall * 0.88)
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: Math.round(volumeSlider.value) + "%"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(Theme.fontSmall * 0.82)
                        }
                    }

                    HybridSlider {
                        id: volumeSlider
                        width: parent.width
                        from: 0
                        to: 150
                        value: SystemControl.volume
                        enabled: SystemControl.volumeAvailable

                        onPressedChanged: {
                            if (!pressed && enabled)
                                SystemControl.setVolume(value)
                        }
                    }
                }
            }
        }

        // --------------------------------------------------
        // NOTIFICATIONS HEADER
        // --------------------------------------------------

        Item {
            id: notifHeader
            x: ac.sidePad
            y: slidersRow.y + slidersRow.height + Theme.largeSpacing
            width: ac.contentWidth
            height: 26

            Text {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: notifications.count > 0
                      ? qsTr("NOTIFICATIONS (%1)").arg(notifications.count)
                      : qsTr("NOTIFICATIONS")
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Bold
                font.pixelSize: Math.round(Theme.fontSmall * 0.90)
                font.letterSpacing: 0.4
            }

            Text {
                visible: notifications.count > 0
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Clear All")
                color: clearTap.pressed ? Qt.lighter(Theme.accent, 1.3) : Theme.accent
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Math.round(Theme.fontSmall * 0.90)

                TapHandler {
                    id: clearTap
                    onTapped: ac.clearNotifications()
                }
            }
        }

        // --------------------------------------------------
        // NOTIFICATIONS LIST (BLADE CARDS)
        // --------------------------------------------------

        Column {
            id: list
            x: ac.sidePad
            y: notifHeader.y + notifHeader.height + Theme.smallSpacing
            width: ac.contentWidth
            spacing: ac.gap

            Repeater {
                model: notifications

                delegate: Rectangle {
                    width: list.width
                    height: Math.round(Theme.touchTarget * 1.65)
                    radius: ac.tileRadius
                    color: notifTap.pressed
                           ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.22)
                           : ac.cardFill
                    border.width: 1
                    border.color: ac.cardEdge
                    clip: true

                    Behavior on color { ColorAnimation { duration: 100 } }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 3
                        color: Theme.accent
                    }

                    TapHandler {
                        id: notifTap
                        onTapped: ac.removeNotification(index)
                    }

                    Rectangle {
                        id: badge
                        x: 14
                        y: 12
                        width: 28
                        height: 28
                        radius: 4
                        color: Theme.accent
                        Text {
                            anchors.centerIn: parent
                            text: (model.app || "?").charAt(0).toUpperCase()
                            color: "#ffffff"
                            font.family: Theme.fontFamily
                            font.weight: Font.Bold
                            font.pixelSize: Math.round(Theme.fontSmall * 0.92)
                        }
                    }

                    Column {
                        anchors.left: badge.right
                        anchors.leftMargin: 10
                        anchors.right: parent.right
                        anchors.rightMargin: 12
                        y: 10
                        spacing: 2

                        Row {
                            width: parent.width

                            Text {
                                width: parent.width - timeLabel.width
                                text: model.title || model.app
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.weight: Font.DemiBold
                                font.pixelSize: Math.round(Theme.fontSmall * 0.95)
                                elide: Text.ElideRight
                            }

                            Text {
                                id: timeLabel
                                text: model.time
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Math.round(Theme.fontSmall * 0.80)
                            }
                        }

                        Text {
                            width: parent.width
                            text: model.body
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(Theme.fontSmall * 0.84)
                            elide: Text.ElideRight
                        }

                        Text {
                            text: qsTr("[ Dismiss ]")
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.weight: Font.DemiBold
                            font.pixelSize: Math.round(Theme.fontSmall * 0.78)
                            topPadding: 3
                        }
                    }
                }
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: notifHeader.y + notifHeader.height + Theme.largeSpacing
            visible: notifications.count === 0
            text: qsTr("No new notifications")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
        }
    }

    onExpandedChanged: scroller.contentY = 0

    // --------------------------------------------------
    // FOOTER (EDIT / EXPAND · ALL SETTINGS + GRABBER)
    // --------------------------------------------------

    Item {
        id: footerBar
        anchors.bottom: parent.bottom
        width: parent.width
        height: Math.round(Theme.touchTarget * 1.5)

        Row {
            anchors.left: parent.left
            anchors.leftMargin: ac.sidePad
            anchors.top: parent.top
            anchors.topMargin: 4
            spacing: 14

            Text {
                text: ac.expanded ? qsTr("▲  Collapse") : qsTr("▼  Expand")
                color: editTap.pressed ? Theme.accent : Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Math.round(Theme.fontSmall * 0.92)

                TapHandler {
                    id: editTap
                    margin: 10
                    onTapped: ac.expanded = !ac.expanded
                }
            }

            Text {
                text: "·"
                color: Theme.textMuted
                font.pixelSize: Math.round(Theme.fontSmall * 0.92)
            }

            Text {
                text: qsTr("All Settings")
                color: settingsTap.pressed ? Theme.accent : Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Math.round(Theme.fontSmall * 0.92)

                TapHandler {
                    id: settingsTap
                    margin: 10
                    onTapped: ac.settingsRequested()
                }
            }
        }

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 8
            width: Theme.touchTarget * 1.3
            height: 3
            radius: 1.5
            color: Theme.text
            opacity: 0.35
        }
    }
}
