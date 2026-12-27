import QtQuick

Rectangle {
    id: root
    property alias text: label.text
    property bool primary: false
    signal clicked()

    implicitWidth: label.implicitWidth + Ui.unit * 2
    implicitHeight: Ui.unit * 2.4
    opacity: enabled ? 1 : 0.4
    color: area.pressed || primary ? Ui.accent : (Ui.dark ? "#333333" : "#d0d0d0")
    scale: area.pressed ? 0.97 : 1

    Text {
        id: label
        anchors.centerIn: parent
        color: root.primary || area.pressed || Ui.dark ? "#ffffff" : "#000000"
        font.pixelSize: Ui.unit * 0.9
    }
    MouseArea { id: area; anchors.fill: parent; onClicked: root.clicked() }
}
