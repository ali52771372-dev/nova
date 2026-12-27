// A touch list. model: a JS array of strings or of {text, detail, checked}.
import QtQuick

ListView {
    id: root
    signal tapped(int index)
    signal held(int index)

    clip: true
    spacing: 2
    delegate: Rectangle {
        required property int index
        required property var modelData
        readonly property bool plain: typeof modelData === "string"
        width: ListView.view.width
        height: Ui.unit * 2.8
        color: area.pressed ? Ui.accent : (Ui.dark ? "#161616" : "#f0f0f0")
        Column {
            anchors {
                left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter
                leftMargin: Ui.unit * 0.7; rightMargin: Ui.unit * 0.7
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
                text: plain ? modelData : (modelData.text || "")
                color: Ui.dark ? "#ffffff" : "#000000"
                opacity: !plain && modelData.checked ? 0.45 : 1
                font.pixelSize: Ui.unit * 0.95
                font.strikeout: !plain && !!modelData.checked
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignLeft
                visible: text.length > 0
                text: plain ? "" : (modelData.detail || "")
                color: "#808080"
                font.pixelSize: Ui.unit * 0.65
            }
        }
        MouseArea {
            id: area
            anchors.fill: parent
            onClicked: root.tapped(index)
            onPressAndHold: root.held(index)
        }
    }
}
