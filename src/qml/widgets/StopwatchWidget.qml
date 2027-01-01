// StopwatchWidget - start, pause and reset (medium tile).
import QtQuick
import caspian.shell

Item {
    id: root
    anchors.fill: parent
    property bool running: false
    property double startedAt: 0
    property double base: 0
    property double nowMs: 0
    readonly property double elapsed: base + (running ? nowMs - startedAt : 0)

    function two(n) { return (n < 10 ? "0" : "") + n }
    function fmt(ms) {
        const t = Math.floor(ms / 100), ds = t % 10, s = Math.floor(t / 10) % 60, m = Math.floor(t / 600)
        return two(m) + ":" + two(s) + "." + ds
    }

    Timer {
        interval: 100; repeat: true; running: root.running && root.visible
        onTriggered: root.nowMs = Date.now()
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.smallSpacing * 1.5
        spacing: Theme.smallSpacing
        Text {
            text: root.fmt(root.elapsed)
            color: Theme.text
            font.family: Theme.fontFamily
            font.weight: Font.Light
            font.pixelSize: Math.round(Theme.fontLarge * 1.2)
        }
        Row {
            width: parent.width
            spacing: 4
            Repeater {
                model: 2
                Rectangle {
                    width: (parent.width - 4) / 2
                    height: Math.round(Theme.touchTarget * 0.8)
                    color: keyTap.pressed ? Theme.text : (index === 0 ? Theme.accent : Qt.alpha(Theme.text, 0.12))
                    Text {
                        anchors.centerIn: parent
                        color: keyTap.pressed ? Theme.background : Theme.text
                        text: index === 0 ? (root.running ? qsTr("Pause") : qsTr("Start")) : qsTr("Reset")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }
                    TapHandler {
                        id: keyTap
                        onTapped: {
                            if (index === 1) { root.running = false; root.base = 0; return }
                            if (root.running) { root.base += Date.now() - root.startedAt; root.running = false }
                            else { root.startedAt = Date.now(); root.nowMs = root.startedAt; root.running = true }
                        }
                    }
                }
            }
        }
    }
}
