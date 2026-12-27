import QtQuick

Row {
    id: root
    property bool checked: false
    property alias text: label.text
    signal toggled(bool checked)
    spacing: Ui.unit * 0.6

    Rectangle {
        width: Ui.unit * 2.6
        height: Ui.unit * 1.2
        color: root.checked ? Ui.accent : "transparent"
        border.width: 2
        border.color: root.checked ? Ui.accent : "#808080"
        Rectangle {
            width: Ui.unit * 0.6
            height: parent.height
            x: root.checked ? parent.width - width : 0
            color: Ui.dark ? "#ffffff" : "#000000"
            Behavior on x { NumberAnimation { duration: 120 } }
        }
        MouseArea {
            anchors.fill: parent
            anchors.margins: -Ui.unit * 0.5
            onClicked: { root.checked = !root.checked; root.toggled(root.checked) }
        }
    }
    Label { id: label }
}
