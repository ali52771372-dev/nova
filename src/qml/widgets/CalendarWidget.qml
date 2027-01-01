// CalendarWidget - today's date and the next days, in a wide (4 x 2) tile.
import QtQuick
import caspian.shell

Item {
    id: root
    property date now: new Date()

    Timer {
        interval: 60000; repeat: true; running: root.visible
        onTriggered: root.now = new Date()
    }

    Row {
        anchors.fill: parent
        anchors.margins: Theme.smallSpacing * 1.5
        spacing: Theme.largeSpacing

        Column {
            width: Math.round(parent.width * 0.38)
            height: parent.height
            Text {
                text: root.now.getDate()
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Math.round(Theme.fontHuge * 1.2)
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: Qt.formatDate(root.now, "dddd MMMM yyyy")
                color: Theme.text
                opacity: 0.85
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }
        }

        // the next three days as small columns
        Row {
            width: parent.width - Math.round(parent.width * 0.38) - parent.spacing
            height: parent.height
            spacing: 2
            Repeater {
                model: 3
                Rectangle {
                    readonly property date day: new Date(root.now.getFullYear(), root.now.getMonth(), root.now.getDate() + index + 1)
                    width: (parent.width - parent.spacing * 2) / 3
                    height: parent.height
                    color: Qt.alpha(Theme.text, 0.10)
                    Column {
                        anchors.centerIn: parent
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: Qt.locale().dayName(day.getDay(), Locale.ShortFormat)
                            color: Theme.text; opacity: 0.8
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: day.getDate()
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontMedium
                        }
                    }
                }
            }
        }
    }
}
