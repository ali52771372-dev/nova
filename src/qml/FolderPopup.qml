// FolderPopup.qml - the open view of a Start folder.
//
// Tap an app to open it, long-press an app to take it out of the folder,
// and edit the name at the top. Tap outside the panel to close.
import QtQuick
import caspian.shell

Item {
    id: popup

    property var model: null       // TileModel
    property int row: -1           // folder row in the model
    property bool shown: false

    signal launch(string desktopId)

    // Re-evaluated when the model changes (revision), so removing an app
    // updates the panel at once.
    readonly property bool valid: model !== null && row >= 0 && model.revision >= 0
        && model.data(model.index(row, 0), TileModel.TileTypeRole) === TileModel.Folder
    readonly property var apps: valid ? model.data(model.index(row, 0), TileModel.FolderAppsRole) : []
    readonly property string folderName: valid ? model.data(model.index(row, 0), TileModel.NameRole) : ""

    visible: shown && valid
    onValidChanged: if (!valid) shown = false

    function open(r) {
        row = r
        shown = true
    }
    function close() {
        shown = false
    }

    // dimmed backdrop; tapping it closes the folder
    Rectangle {
        anchors.fill: parent
        color: Qt.alpha("#000000", 0.6)
        MouseArea { anchors.fill: parent; onClicked: popup.close() }
    }

    Rectangle {
        id: panel
        width: Math.min(popup.width - Theme.largeSpacing * 2, Theme.unit * 8)
        height: content.implicitHeight + Theme.largeSpacing * 2
        anchors.centerIn: parent
        radius: Theme.radiusMedium
        color: Theme.panel
        border.color: Theme.border
        border.width: 1

        // swallow taps on the panel itself
        MouseArea { anchors.fill: parent }

        Column {
            id: content
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.largeSpacing
            spacing: Theme.largeSpacing

            TextInput {
                id: nameInput
                width: parent.width
                text: popup.folderName
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLarge
                selectByMouse: true
                onAccepted: {
                    if (popup.model && popup.valid)
                        popup.model.renameFolder(popup.row, text)
                    focus = false
                }
            }

            Text {
                text: qsTr("Hold an app to remove it from this folder")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                wrapMode: Text.WordWrap
                width: parent.width
            }

            Grid {
                id: appGrid
                width: parent.width
                columns: 3
                spacing: Theme.smallSpacing
                readonly property real cell: (width - spacing * (columns - 1)) / columns

                Repeater {
                    model: popup.apps
                    Rectangle {
                        required property var modelData
                        required property int index
                        width: appGrid.cell
                        height: appGrid.cell * 0.8
                        radius: Theme.radiusSmall
                        color: Qt.alpha(modelData.accent, 1.0)

                        readonly property color ink: (0.2126 * modelData.accent.r + 0.7152 * modelData.accent.g + 0.0722 * modelData.accent.b) > 0.6
                                                     ? "#000000" : "#ffffff"

                        Text {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: 6
                            text: modelData.name
                            color: parent.ink
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                popup.launch(modelData.appId)
                                popup.close()
                            }
                            onPressAndHold: {
                                if (popup.model && popup.valid)
                                    popup.model.removeFromFolder(popup.row, index)
                            }
                        }
                    }
                }
            }
        }
    }
}
