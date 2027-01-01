// SystemWidget - CPU and memory load in a wide (4 x 2) tile.
import QtQuick
import caspian.shell

Row {
    anchors.fill: parent
    anchors.margins: Theme.smallSpacing * 1.5
    spacing: Theme.largeSpacing

    component Gauge: Column {
        property string label: ""
        property int pct: 0
        property string detail: ""
        width: (parent.width - parent.spacing) / 2
        height: parent.height
        spacing: 4
        Text {
            text: label
            color: Theme.text; opacity: 0.85
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: detail
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
        }
        Rectangle {
            width: parent.width
            height: Math.max(6, Theme.fontSmall * 0.55)
            color: Qt.alpha(Theme.text, 0.20)
            Rectangle {
                width: parent.width * Math.max(0, Math.min(100, pct)) / 100
                height: parent.height
                color: pct > 90 ? "#e51400" : Theme.text
                Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
            }
        }
    }

    Gauge { label: qsTr("CPU"); pct: LiveTiles.cpuPercent; detail: LiveTiles.cpuPercent + " %" }
    Gauge { label: qsTr("Memory"); pct: LiveTiles.memPercent; detail: LiveTiles.memPercent + " %   " + LiveTiles.memText }
}
