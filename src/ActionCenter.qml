// ActionCenter.qml - frosted-glass action center.
//
// Quick actions, notifications, volume and brightness controls.
// Glass look is built from translucent layers, gradients and 1px highlights
// (no blur shader), so it stays cheap on 512 MB devices.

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

        ListElement { name: "Wi-Fi";         glyph: "wifi";    active: false; command: "wifi" }
        ListElement { name: "Bluetooth";     glyph: "bt";      active: false; command: "bluetooth" }
        ListElement { name: "Airplane";      glyph: "plane";   active: false; command: "airplane" }
        ListElement { name: "All settings";  glyph: "gear";    active: false; command: "settings" }
        ListElement { name: "Quiet hours";   glyph: "moon";    active: false; command: "dnd" }
        ListElement { name: "Flashlight";    glyph: "torch";   active: false; command: "torch" }
        ListElement { name: "Screenshot";    glyph: "shot";    active: false; command: "shot" }
        ListElement { name: "Phone";         glyph: "call";    active: false; command: "phone" }
        ListElement { name: "Networks";      glyph: "wifi";    active: false; command: "network" }
        ListElement { name: "Sound";         glyph: "sound";   active: false; command: "sound" }
        ListElement { name: "Display";       glyph: "display"; active: false; command: "display" }
        ListElement { name: "Lock";          glyph: "lock";    active: false; command: "lock" }
    }
    readonly property int shown: expanded ? 12 : 4
    readonly property real gap: 8

    // ---- glass palette (follows the dark / light setting) -------------
    readonly property bool dk: Theme.dark
    readonly property color glassTint:  dk ? Qt.rgba(0.05, 0.06, 0.09, 0.93)
                                           : Qt.rgba(0.96, 0.97, 1.00, 0.94)
    readonly property color glassEdge:  Qt.rgba(1, 1, 1, dk ? 0.22 : 0.80)
    readonly property color cardFill:   dk ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(1, 1, 1, 0.70)
    readonly property color cardEdge:   dk ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.07)
    readonly property color softInk:    Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.16)
    readonly property real  cardRadius: 16

    // Slider with a thin rounded track (inline components cannot see `ac`,
    // so they use Theme directly), accent fill and a round white knob.
    component GlassSlider: Slider {
        id: gs
        implicitHeight: 30
        background: Rectangle {
            x: gs.leftPadding
            y: gs.topPadding + gs.availableHeight / 2 - height / 2
            width: gs.availableWidth
            height: 6
            radius: 3
            color: Qt.rgba(Theme.text.r, Theme.text.g, Theme.text.b, 0.16)
            Rectangle {
                width: gs.handle.x + gs.handle.width / 2
                height: parent.height
                radius: 3
                opacity: gs.enabled ? 1 : 0.35
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.lighter(Theme.accent, 1.25) }
                    GradientStop { position: 1; color: Theme.accent }
                }
            }
        }
        handle: Rectangle {
            x: gs.leftPadding + gs.visualPosition * (gs.availableWidth - width)
            y: gs.topPadding + gs.availableHeight / 2 - height / 2
            width: gs.pressed ? 24 : 20
            height: width
            radius: width / 2
            color: "#ffffff"
            opacity: gs.enabled ? 1 : 0.5
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.22)
            Behavior on width { NumberAnimation { duration: 80 } }
        }
    }

    // --------------------------------------------------
    // GLASS SHEET (the whole panel)
    // --------------------------------------------------

    Rectangle {
        id: sheet
        // Pushed up by `radius` so the rounded top corners hide under the
        // status bar; only the bottom corners are visible.
        x: Theme.smallSpacing
        y: -radius
        width: parent.width - Theme.smallSpacing * 2
        height: parent.height + radius - Theme.smallSpacing
        radius: 26
        color: ac.glassTint
        border.width: 1
        border.color: ac.glassEdge

        // soft sheen across the top, like light on glass
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: parent.radius - 1
            gradient: Gradient {
                GradientStop { position: 0.0;  color: Qt.rgba(1, 1, 1, ac.dk ? 0.12 : 0.45) }
                GradientStop { position: 0.35; color: Qt.rgba(1, 1, 1, 0.0) }
                GradientStop { position: 1.0;  color: Qt.rgba(Theme.accent.r, Theme.accent.g,
                                                              Theme.accent.b, ac.dk ? 0.10 : 0.07) }
            }
        }
    }

    // --------------------------------------------------
    // QUICK ACTIONS
    // --------------------------------------------------

    Grid {
        id: grid

        x: Theme.largeSpacing + Theme.smallSpacing
        y: Theme.largeSpacing + 2
        width: parent.width - (Theme.largeSpacing + Theme.smallSpacing) * 2

        columns: 4
        spacing: ac.gap

        Repeater {
            model: actions

            delegate: Item {
                id: actionTile

                visible: index < ac.shown

                width: (grid.width - ac.gap * 3) / 4
                height: Math.round(width * 0.86)

                scale: tileTap.pressed ? 0.93 : 1.0
                Behavior on scale {
                    NumberAnimation { duration: 100; easing.type: Easing.OutQuad }
                }

                // glow under an active tile
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: ac.cardRadius + 3
                    color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.30)
                    opacity: model.active ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 160 } }
                }

                Rectangle {
                    id: tileFace
                    anchors.fill: parent
                    radius: ac.cardRadius
                    color: model.active ? Theme.accent : ac.cardFill
                    border.width: 1
                    border.color: model.active
                                  ? Qt.rgba(1, 1, 1, 0.45) : ac.cardEdge
                    Behavior on color { ColorAnimation { duration: 140 } }

                    // glass sheen on the upper half
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 1
                        height: parent.height * 0.5
                        radius: parent.radius - 1
                        gradient: Gradient {
                            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, model.active ? 0.30 : 0.14) }
                            GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0.0) }
                        }
                    }
                }

                // Wi-Fi icon
                Canvas {
                    visible: model.glyph === "wifi"

                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.17

                    width: parent.height * 0.40
                    height: width

                    property color ink: model.active ? "#ffffff" : Theme.text

                    onInkChanged: requestPaint()

                    onPaint: {
                        const c = getContext("2d")
                        c.reset()

                        c.strokeStyle = ink
                        c.fillStyle = ink
                        c.lineWidth = 2.4
                        c.lineCap = "round"

                        const cx = width / 2
                        const cy = height * 0.90

                        for (let r = 1; r <= 3; ++r) {
                            c.beginPath()
                            c.arc(cx, cy, width * 0.16 * r + width * 0.08,
                                  Math.PI * 1.22, Math.PI * 1.78)
                            c.stroke()
                        }

                        c.beginPath()
                        c.arc(cx, cy, 2.4, 0, Math.PI * 2)
                        c.fill()
                    }
                }

                // Other icons
                Text {
                    visible: model.glyph !== "wifi"

                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.13

                    text: ({
                        wifi: "◠",
                        bt: "ᛒ",
                        rot: "↻",
                        gear: "⚙",
                        plane: "✈",
                        pin: "●",
                        battery: "▮",
                        lock: "▣",
                        sound: "♫",
                        display: "☼",
                        moon: "☾",
                        torch: "✦",
                        shot: "▢",
                        call: "✆"
                    })[model.glyph] || "■"

                    color: model.active ? "#ffffff" : Theme.text

                    font.family: "DejaVu Sans"
                    font.pixelSize: Math.round(parent.height * 0.38)
                }

                // Action title
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 7

                    width: parent.width - 8
                    horizontalAlignment: Text.AlignHCenter

                    text: model.name
                    elide: Text.ElideRight

                    color: model.active ? "#ffffff" : Theme.text

                    font.family: Theme.fontFamily
                    font.weight: model.active ? Font.DemiBold : Font.Normal
                    font.pixelSize: Math.round(Theme.fontSmall * 0.88)
                }

                TapHandler {
                    id: tileTap
                    longPressThreshold: 0.6

                    onLongPressed: {
                        if (model.command === "wifi" ||
                            model.command === "network") {
                            ac.networkRequested()
                        } else if (model.command === "bluetooth") {
                            SystemControl.openBluetoothSettings()
                        }
                    }

                    onTapped: {
                        if (model.command === "settings")
                            ac.settingsRequested()

                        else if (model.command === "lock")
                            ac.lockRequested()

                        else if (model.command === "sound")
                            SystemControl.openSoundSettings()

                        else if (model.command === "display")
                            SystemControl.openDisplaySettings()

                        else if (model.command === "network") {
                            if (NetworkService.available)
                                ac.networkRequested()
                            else
                                SystemControl.openNetworkSettings()
                        }

                        else if (model.command === "wifi")
                            SystemControl.toggleWifi()

                        else if (model.command === "bluetooth")
                            SystemControl.toggleBluetooth()

                        else if (model.command === "airplane")
                            SystemControl.toggleAirplaneMode()

                        else if (model.command === "dnd")
                            ShellSettings.dnd = !ShellSettings.dnd

                        else if (model.command === "torch")
                            SystemControl.toggleFlashlight()

                        else if (model.command === "shot")
                            ac.screenshotRequested()

                        else if (model.command === "phone")
                            ac.phoneRequested()
                    }
                }
            }
        }
    }

    // --------------------------------------------------
    // VOLUME AND BRIGHTNESS PANEL
    // --------------------------------------------------

    Rectangle {
        id: slidersCard

        x: Theme.largeSpacing + Theme.smallSpacing
        y: grid.y + grid.height + Theme.smallSpacing + 6

        width: parent.width - (Theme.largeSpacing + Theme.smallSpacing) * 2
        height: Theme.touchTarget * 1.7

        radius: ac.cardRadius
        color: ac.cardFill
        border.width: 1
        border.color: ac.cardEdge

        Row {
            anchors.fill: parent
            anchors.leftMargin: Theme.largeSpacing
            anchors.rightMargin: Theme.largeSpacing
            anchors.topMargin: Theme.smallSpacing
            anchors.bottomMargin: Theme.smallSpacing
            spacing: Theme.largeSpacing * 1.5

            // Volume
            Column {
                width: (parent.width - parent.spacing) / 2
                height: parent.height
                spacing: 2

                Item {
                    width: parent.width
                    height: 20

                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Volume")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Math.round(Theme.fontSmall * 0.92)
                    }

                    Text {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: Math.round(volumeSlider.value) + "%"
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Math.round(Theme.fontSmall * 0.85)
                    }
                }

                GlassSlider {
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

            // Brightness
            Column {
                width: (parent.width - parent.spacing) / 2
                height: parent.height
                spacing: 2

                Item {
                    width: parent.width
                    height: 20

                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Brightness")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Math.round(Theme.fontSmall * 0.92)
                    }

                    Text {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: Math.round(brightnessSlider.value) + "%"
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Math.round(Theme.fontSmall * 0.85)
                    }
                }

                GlassSlider {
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
    }

    // --------------------------------------------------
    // EXPAND / COLLAPSE PILL
    // --------------------------------------------------

    // A round chevron button in the corner of the quick-action grid, the way
    // the phone shade expands - instead of a text pill floating over the
    // notification list.
    Rectangle {
        id: expandBar

        anchors.right: parent.right
        anchors.rightMargin: Theme.largeSpacing
        y: slidersCard.y + slidersCard.height + Theme.smallSpacing
        width: Math.round(Theme.touchTarget * 0.72)
        height: width
        radius: width / 2

        color: expandTap.pressed
               ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.30)
               : ac.cardFill
        border.width: 1
        border.color: ac.cardEdge

        Canvas {
            anchors.centerIn: parent
            width: Math.round(parent.width * 0.42)
            height: width
            rotation: ac.expanded ? 0 : 180
            Behavior on rotation { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.strokeStyle = Theme.text
                c.lineWidth = 2
                c.lineCap = "round"
                c.lineJoin = "round"
                c.beginPath()
                c.moveTo(0, height * 0.32)
                c.lineTo(width / 2, height * 0.72)
                c.lineTo(width, height * 0.32)
                c.stroke()
            }
        }

        TapHandler {
            id: expandTap
            onTapped: ac.expanded = !ac.expanded
        }
    }

    // --------------------------------------------------
    // NOTIFICATIONS HEADER
    // --------------------------------------------------

    Item {
        id: notifHeader

        x: Theme.largeSpacing + Theme.smallSpacing
        y: expandBar.y + expandBar.height + Theme.smallSpacing + 2
        width: parent.width - (Theme.largeSpacing + Theme.smallSpacing) * 2
        height: 30

        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter

            text: notifications.count > 0
                  ? qsTr("Notifications (%1)").arg(notifications.count)
                  : qsTr("Notifications")

            color: Theme.text
            font.family: Theme.fontFamily
            font.weight: Font.DemiBold
            font.pixelSize: Theme.fontMedium
        }

        Rectangle {
            visible: notifications.count > 0
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: clearLabel.implicitWidth + Theme.largeSpacing * 1.4
            height: 24
            radius: 12
            color: clearTap.pressed
                   ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.30)
                   : Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.16)

            Text {
                id: clearLabel
                anchors.centerIn: parent
                text: qsTr("Clear all")
                color: Theme.accent
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontSmall
            }

            TapHandler {
                id: clearTap
                onTapped: ac.clearNotifications()
            }
        }
    }

    // --------------------------------------------------
    // NOTIFICATIONS LIST
    // --------------------------------------------------

    ListView {
        id: list

        anchors.top: notifHeader.bottom
        anchors.topMargin: Theme.smallSpacing
        anchors.bottom: grabber.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.largeSpacing + Theme.smallSpacing
        anchors.rightMargin: Theme.largeSpacing + Theme.smallSpacing

        clip: true
        spacing: ac.gap

        model: notifications
        reuseItems: true

        delegate: Rectangle {
            width: ListView.view.width
            height: Math.round(Theme.touchTarget * 1.6)
            radius: ac.cardRadius

            color: notifTap.pressed
                   ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.22)
                   : ac.cardFill

            border.width: 1
            border.color: ac.cardEdge

            Behavior on color {
                ColorAnimation { duration: 100 }
            }

            TapHandler {
                id: notifTap
                onTapped: ac.removeNotification(index)
            }

            // round app badge with the first letter of the app name
            Rectangle {
                id: badge
                x: Theme.largeSpacing
                anchors.verticalCenter: parent.verticalCenter
                width: Math.round(Theme.touchTarget * 0.78)
                height: width
                radius: width / 2
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.lighter(Theme.accent, 1.25) }
                    GradientStop { position: 1; color: Theme.accent }
                }
                Text {
                    anchors.centerIn: parent
                    text: (model.app || "?").charAt(0).toUpperCase()
                    color: "#ffffff"
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontMedium
                }
            }

            Column {
                anchors.left: badge.right
                anchors.leftMargin: Theme.largeSpacing
                anchors.right: parent.right
                anchors.rightMargin: Theme.largeSpacing
                anchors.verticalCenter: parent.verticalCenter

                spacing: 2

                Row {
                    width: parent.width

                    Text {
                        width: parent.width - timeLabel.width
                        text: model.app
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.weight: Font.DemiBold
                        font.pixelSize: Math.round(Theme.fontSmall * 0.88)
                        elide: Text.ElideRight
                    }

                    Text {
                        id: timeLabel
                        text: model.time
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(Theme.fontSmall * 0.85)
                    }
                }

                Text {
                    width: parent.width
                    text: model.title
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontMedium
                    elide: Text.ElideRight
                }

                Text {
                    width: parent.width
                    text: model.body
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    elide: Text.ElideRight
                }
            }
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        y: notifHeader.y + notifHeader.height + Theme.largeSpacing * 1.8
        visible: notifications.count === 0

        text: qsTr("No new notifications")
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontMedium
    }

    // --------------------------------------------------
    // BOTTOM GRABBER
    // --------------------------------------------------

    Item {
        id: grabber

        anchors.bottom: parent.bottom
        width: parent.width
        height: Theme.touchTarget * 0.7

        Rectangle {
            anchors.centerIn: parent
            width: Theme.touchTarget * 1.3
            height: 5
            radius: 2.5
            color: Theme.text
            opacity: 0.35
        }
    }
}
