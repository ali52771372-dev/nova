// LockScreen.qml - Caspian lock screen.
//
// Huge light clock + date over the wallpaper (or an accent gradient).
// Swipe up (or press any key) to unlock; a short tap makes the screen
// "bounce" as a hint, exactly like Caspian. There is no PIN: it is a visual
// lock only.
import QtQuick
import caspian.shell

Item {
    id: lock

    signal unlocked()
    property bool locked: true
    // true while the PIN pad is shown (only when a PIN is configured)
    property bool pinMode: false
    property string clockText: Qt.formatTime(new Date(), "hh:mm")
    property string dateText: Qt.formatDate(new Date(), "dddd, MMMM d")
    // Windows Phone puts pending notifications on the lock screen itself.
    property int notifications: 0
    property int battery: -1
    property bool charging: false

    function lockNow() {
        clockText = Qt.formatTime(new Date(), "hh:mm")
        dateText = Qt.formatDate(new Date(), "dddd, MMMM d")
        locked = true
        pinMode = false
        slide.y = 0
        lock.forceActiveFocus()
    }
    // swipe up / any key: show the PIN pad when a PIN exists, else unlock
    function unlock() {
        if (!locked)
            return
        if (ShellSettings.hasPin) {
            if (!pinMode) {
                pinMode = true
                pinPad.reset()
                snapBack.restart()
            }
            return
        }
        finishUnlock()
    }
    function finishUnlock() {
        if (!locked)
            return
        pinMode = false
        locked = false
        unlockAnim.restart()
    }

    visible: locked || unlockAnim.running
    focus: locked
    Keys.onPressed: (event) => { unlock(); event.accepted = true }

    Timer {
        interval: 5000; running: lock.visible; repeat: true
        onTriggered: {
            lock.clockText = Qt.formatTime(new Date(), "hh:mm")
            lock.dateText = Qt.formatDate(new Date(), "dddd, MMMM d")
        }
    }

    // everything lives on one sliding sheet
    Item {
        id: slide
        width: lock.width
        height: lock.height

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.darker(Theme.accent, 2.4) }
                GradientStop { position: 1.0; color: "#000000" }
            }
        }
        Image {
            anchors.fill: parent
            visible: ShellSettings.hasWallpaper && status === Image.Ready
            source: ShellSettings.wallpaperUrl
            sourceSize.width: Math.max(1, Math.round(lock.width))
            sourceSize.height: Math.max(1, Math.round(lock.height))
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: false
        }
        Rectangle {
            anchors.fill: parent
            visible: ShellSettings.hasWallpaper
            color: "#000000"
            opacity: Math.max(0.15, ShellSettings.wallpaperDim)
        }

        TopBar {
            anchors.top: parent.top
            width: parent.width
            transparentBar: true
        }

        // Windows Phone composition: the clock sits in the upper third, the
        // date under it, and the whole block lifts and fades a little while the
        // sheet is dragged up - the lock screen "comes apart" before it leaves.
        readonly property real lift: Math.max(0, Math.min(1, -slide.y / Math.max(1, lock.height)))

        Column {
            id: clockBlock
            anchors.left: parent.left
            anchors.leftMargin: Theme.largeSpacing * 1.5
            anchors.top: parent.top
            anchors.topMargin: Math.round(parent.height * 0.24)
            spacing: -Theme.fontHuge * 0.06
            opacity: 1.0 - slide.lift * 0.55
            transform: Translate { y: -slide.lift * Theme.touchTarget * 1.6 }

            Text {
                text: lock.clockText
                color: "#ffffff"
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Math.round(Math.min(Theme.fontHuge * 1.55,
                                                    lock.width * 0.235))
                style: Text.Raised
                styleColor: Qt.rgba(0, 0, 0, 0.18)
            }
            Text {
                text: lock.dateText
                color: "#ffffff"
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Theme.fontLarge * 1.05
                opacity: 0.92
            }
            // unread notifications: a small ring with the count, tucked under
            // the date the way Caspian 8 shows pending items.
            Item {
                width: Math.round(Theme.touchTarget * 0.9)
                height: width
                visible: lock.notifications > 0
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: Qt.rgba(1, 1, 1, 0.16)
                    border.width: 2
                    border.color: Qt.rgba(1, 1, 1, 0.65)
                    Text {
                        anchors.centerIn: parent
                        text: lock.notifications > 9 ? "9+" : String(lock.notifications)
                        color: "#ffffff"
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(parent.height * 0.5)
                    }
                }
            }
        }

        // battery / charging, bottom left, a quiet line rather than an icon
        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.largeSpacing * 1.5
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.largeSpacing * 1.4
            visible: lock.battery >= 0
            text: lock.battery + "%" + (lock.charging ? "  ⚡" : "")
            color: "#ffffff"
            opacity: 0.8
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }

        // hint chevron
        Item {
            id: chevronHolder
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.largeSpacing * 2
            width: Theme.touchTarget * 0.8
            height: width * 0.5
            // a slow bob: the only moving thing on the lock screen, so it reads
            // as the way in. Off on low-RAM devices (Theme.richMotion).
            property real bob: 0
            transform: Translate { y: chevronHolder.bob }
            SequentialAnimation on bob {
                running: lock.visible && Theme.richMotion
                loops: Animation.Infinite
                NumberAnimation { from: 0; to: -Theme.touchTarget * 0.22
                                  duration: 1500; easing.type: Easing.InOutQuad }
                NumberAnimation { from: -Theme.touchTarget * 0.22; to: 0
                                  duration: 1500; easing.type: Easing.InOutQuad }
            }

        Canvas {
            id: chevron
            anchors.fill: parent
            opacity: 0.85
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.strokeStyle = "#ffffff"
                c.lineWidth = 2
                c.beginPath()
                c.moveTo(0, height); c.lineTo(width / 2, 0); c.lineTo(width, height)
                c.stroke()
            }
        }
        }

    }

    // Input: a MouseArea (not pointer handlers) so every touch is consumed
    // here and never reaches the tiles underneath.
    MouseArea {
        anchors.fill: parent
        drag.target: slide
        drag.axis: Drag.YAxis
        drag.minimumY: -lock.height
        drag.maximumY: 0
        onReleased: {
            if (slide.y < -lock.height * 0.22)
                lock.unlock()
            else if (slide.y < -2)
                snapBack.restart()
        }
        onClicked: hint.restart()
    }

    // PIN entry (above the swipe area)
    Rectangle {
        anchors.fill: parent
        visible: lock.pinMode
        color: "#e6000000"
        z: 5
        PinPad {
            id: pinPad
            anchors.fill: parent
            anchors.topMargin: Theme.touchTarget
            prompt: qsTr("Enter PIN")
            onCancelled: lock.pinMode = false
            onSubmitted: (pin) => {
                if (ShellSettings.checkPin(pin)) {
                    lock.finishUnlock()
                } else {
                    const left = ShellSettings.pinLockoutRemaining()
                    pinPad.fail(left > 0
                        ? qsTr("Too many attempts. Try again in %1 s").arg(left)
                        : qsTr("Wrong PIN"))
                }
            }
        }
    }

    // tap hint: little bounce up
    SequentialAnimation {
        id: hint
        NumberAnimation { target: slide; property: "y"; to: -Theme.touchTarget * 1.4
                          duration: 160; easing.type: Easing.OutCubic }
        NumberAnimation { target: slide; property: "y"; to: 0
                          duration: 420; easing.type: Easing.OutBounce }
    }
    NumberAnimation { id: snapBack; target: slide; property: "y"; to: 0
                      duration: 260; easing.type: Easing.OutCubic }
    NumberAnimation { id: unlockAnim; target: slide; property: "y"
                      to: -lock.height; duration: 260; easing.type: Easing.InCubic
                      onFinished: lock.unlocked() }
}
