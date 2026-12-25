import QtQuick

Item {
    id: m
    property string label: ""
    property int pct: 0
    property string detail: ""
    property real u: 24
    property color fg: "#ffffff"
    property color muted: "#a0a0a0"
    property color panel: "#1f1f1f"
    property color accent: "#0078d7"

    width: parent ? parent.width : 100
    height: u * 2.3
    Text { text: m.label; color: m.muted; font.pixelSize: m.u * 0.75 }
    Text { anchors.right: parent.right; text: m.detail; color: m.fg; font.pixelSize: m.u * 0.75 }
    Rectangle {
        anchors.bottom: parent.bottom; width: parent.width; height: m.u * 0.8; color: m.panel
        Rectangle {
            width: parent.width * Math.max(0, Math.min(100, m.pct)) / 100
            height: parent.height
            color: m.pct > 90 ? "#e51400" : m.accent
        }
    }
}
