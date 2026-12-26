// Toast.qml - Caspian notification banner.
// Slides in from the top edge over the status bar, stays ~4 s. Tap opens the
// action center, swipe up (or wait) dismisses it.
import QtQuick
import caspian.shell

Rectangle {
    id: toast

    property string app: ""
    property string title: ""
    property string body: ""
    signal tapped()

    function show(a, t, b) {
        app = a; title = t; body = b
        hideTimer.restart()
        shown = true
    }
    function hide() { shown = false; hideTimer.stop() }

    property bool shown: false
    property real drag: 0

    height: Math.round(Theme.touchTarget * 1.9)
    color: Theme.panel
    y: (shown ? 0 : -height - 2) + Math.min(0, drag)
    visible: y > -height - 1
    Behavior on y { enabled: toast.drag === 0
        NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: Theme.accent }

    Column {
        anchors.fill: parent
        anchors.leftMargin: Theme.largeSpacing
        anchors.rightMargin: Theme.largeSpacing
        anchors.topMargin: Theme.smallSpacing + 2
        spacing: 1
        Text {
            width: parent.width
            text: toast.app
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(Theme.fontSmall * 0.9)
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: toast.title
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: toast.body
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            elide: Text.ElideRight
        }
    }

    Timer { id: hideTimer; interval: 4200; onTriggered: toast.hide() }

    MouseArea {
        anchors.fill: parent
        drag.target: null
        property real startY: 0
        onPressed: (m) => { startY = m.y; hideTimer.stop() }
        onPositionChanged: (m) => { toast.drag = Math.min(0, m.y - startY) }
        onReleased: {
            const dismiss = toast.drag < -toast.height * 0.25
            toast.drag = 0
            if (dismiss) toast.hide(); else hideTimer.restart()
        }
        onClicked: { toast.hide(); toast.tapped() }
    }
}
