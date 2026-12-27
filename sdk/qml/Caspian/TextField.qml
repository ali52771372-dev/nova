import QtQuick

Rectangle {
    id: root
    property alias text: input.text
    property alias input: input
    property string placeholder: ""
    property bool password: false
    signal accepted()
    function clear() { input.clear() }

    implicitWidth: Ui.unit * 12
    implicitHeight: Ui.unit * 2.4
    color: Ui.dark ? "#1f1f1f" : "#e6e6e6"
    border.width: 2
    border.color: input.activeFocus ? Ui.accent : "transparent"

    TextInput {
        id: input
        anchors { fill: parent; leftMargin: Ui.unit * 0.6; rightMargin: Ui.unit * 0.6 }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Ui.dark ? "#ffffff" : "#000000"
        selectionColor: Ui.accent
        font.pixelSize: Ui.unit * 0.9
        echoMode: root.password ? TextInput.Password : TextInput.Normal
        onAccepted: root.accepted()
    }
    Text {
        anchors.fill: input
        verticalAlignment: Text.AlignVCenter
        visible: input.text.length === 0 && input.preeditText.length === 0
        text: root.placeholder
        color: "#808080"
        font: input.font
    }
}
