// QuickActionsWidget - four shortcuts in a medium (2 x 2) tile.
import QtQuick
import caspian.shell

Grid {
    id: root
    anchors.fill: parent
    anchors.margins: 4
    columns: 2
    spacing: 4
    // the tile forwards these to the Shell
    signal actionRequested(string action)
    readonly property real cellW: (width - spacing) / 2
    readonly property real cellH: (height - spacing) / 2

    component Action: Rectangle {
        id: act
        property string label: ""
        property string action: ""
        width: root.cellW
        height: root.cellH
        color: tap.pressed ? Theme.accent : Qt.alpha(Theme.text, 0.12)
        Text {
            anchors.centerIn: parent
            width: parent.width - 8
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: act.label
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
        TapHandler { id: tap; onTapped: root.actionRequested(act.action) }
    }

    Action { label: qsTr("Settings"); action: "settings" }
    Action { label: qsTr("Wi-Fi"); action: "network" }
    Action { label: qsTr("Phone"); action: "phone" }
    Action { label: qsTr("Lock"); action: "lock" }
}
