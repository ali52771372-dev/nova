import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import CASPIAN.Terminal 1.0

ApplicationWindow {
    id: window
    visible: true
    width: 900
    height: 600
    minimumWidth: 420
    minimumHeight: 300
    title: qsTr("Terminal")
    color: "#101418"

    property color accent: "#20a8a0"
    property color panel: "#182127"
    property color textColor: "#e8edf2"
    property color muted: "#9aa8b2"

    header: Rectangle {
        height: 54
        color: window.panel
        border.color: "#35434c"
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 10
            spacing: 10

            Rectangle {
                width: 30
                height: 30
                color: window.accent
                Text {
                    anchors.centerIn: parent
                    text: ">_"
                    color: "white"
                    font.family: "DejaVu Sans Mono"
                    font.bold: true
                    font.pixelSize: 14
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Terminal")
                    color: window.textColor
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Label {
                    text: terminal.running ? terminal.shellName + qsTr(" · Linux PTY") : qsTr("Session stopped")
                    color: window.muted
                    font.pixelSize: 10
                }
            }

            ToolButton {
                text: "＋"
                font.pixelSize: 20
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Restart session")
                onClicked: terminal.restart()
            }
            ToolButton {
                text: "▣"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Paste")
                onClicked: terminal.pasteFromClipboard()
            }
            ToolButton {
                text: "⌫"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Clear screen")
                onClicked: terminal.clearScreen()
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: 10
        color: "#101418"
        border.width: 1
        border.color: "#2d3941"

        TerminalView {
            id: terminal
            anchors.fill: parent
            anchors.margins: 10
            focus: true
            onRunningChanged: {
                if (running)
                    forceActiveFocus()
            }
            onTerminalExited: function(code) {
                status.text = qsTr("Shell exited · code ") + code
            }
        }

        Label {
            id: status
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: 8
            anchors.bottomMargin: 4
            text: ""
            color: "#e0a45a"
            font.pixelSize: 10
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            onClicked: terminal.forceActiveFocus()
            z: -1
        }
    }

    Shortcut {
        sequence: StandardKey.Paste
        onActivated: terminal.pasteFromClipboard()
    }

    Shortcut {
        sequence: "Ctrl+Shift+L"
        onActivated: terminal.clearScreen()
    }
}
