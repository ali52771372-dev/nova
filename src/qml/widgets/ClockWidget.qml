// ClockWidget - time and date in a medium (2 x 2) tile.
import QtQuick
import caspian.shell

Item {
    id: root
    property date now: new Date()

    // Updates once a second, and only while the tile is on screen.
    Timer {
        interval: 1000; repeat: true; running: root.visible
        onTriggered: root.now = new Date()
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.smallSpacing * 1.5
        spacing: 0
        Text {
            text: Qt.formatTime(root.now, "HH:mm")
            color: Theme.text
            font.family: Theme.fontFamily
            font.weight: Font.Light
            font.pixelSize: Math.round(Theme.fontHuge * 1.05)
        }
        Text {
            width: parent.width
            elide: Text.ElideRight
            text: Qt.formatDate(root.now, "dddd, d MMM")
            color: Theme.text
            opacity: 0.85
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
    }
}
