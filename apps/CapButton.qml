import QtQuick

Rectangle {
    id: b
    property string label: ""
    property color fill: "#333333"
    property color ink: "#ffffff"
    property real fontSize: 22
    signal clicked()
    color: ma.pressed ? Helper.accent : fill
    Text {
        anchors.centerIn: parent
        text: b.label
        color: b.ink
        font.pixelSize: b.fontSize
    }
    MouseArea { id: ma; anchors.fill: parent; onClicked: b.clicked() }
}
