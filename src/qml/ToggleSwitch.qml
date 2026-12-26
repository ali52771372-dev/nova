// ToggleSwitch.qml - Caspian style on/off switch: flat track, square knob.
import QtQuick
import caspian.shell

Item {
    id: toggle
    property bool checked: false
    property string label: ""
    signal toggled(bool value)

    implicitHeight: Math.round(Theme.touchTarget * 1.1)

    Text {
        anchors.left: parent.left
        anchors.right: track.left
        anchors.rightMargin: Theme.largeSpacing
        anchors.verticalCenter: parent.verticalCenter
        text: toggle.label
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontMedium
        wrapMode: Text.WordWrap
    }
    Rectangle {
        id: track
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: Math.round(Theme.touchTarget * 1.2)
        height: Math.round(Theme.touchTarget * 0.55)
        color: toggle.checked ? Theme.accent : "transparent"
        border.width: 2
        border.color: toggle.checked ? Theme.accent : Theme.text
        Rectangle {
            width: parent.height - 8
            height: width
            y: 4
            x: toggle.checked ? parent.width - width - 4 : 4
            color: toggle.checked ? "#ffffff" : Theme.text
            Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        }
    }
    TapHandler { onTapped: { toggle.checked = !toggle.checked; toggle.toggled(toggle.checked) } }
}
