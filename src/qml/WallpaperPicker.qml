// WallpaperPicker.qml - full-screen overlay to choose the Start wallpaper.
//
// Lists images from ShellSettings.listWallpapers() (Pictures, backgrounds
// folders). Thumbnails are decoded at a small sourceSize so a few hundred
// files do not eat the RAM of a small device.
import QtQuick
import caspian.shell

Rectangle {
    id: picker

    signal closeRequested()

    color: Theme.background
    property var files: []

    function refresh() { files = ShellSettings.listWallpapers() }
    onVisibleChanged: if (visible) refresh()

    // swallow touches so nothing underneath reacts
    MouseArea { anchors.fill: parent }

    // ---- header
    Rectangle {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Theme.touchTarget * 1.4
        color: Theme.background

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.largeSpacing
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("wallpaper")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontLarge * 1.5
            font.weight: Font.Light
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: Theme.largeSpacing
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Done")
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
            MouseArea {
                anchors.fill: parent
                anchors.margins: -12
                onClicked: picker.closeRequested()
            }
        }
    }

    // ---- darkness selector: keeps white tile text readable
    Row {
        id: dimRow
        anchors.top: header.bottom
        anchors.topMargin: Theme.smallSpacing
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Theme.largeSpacing
        spacing: Theme.smallSpacing
        visible: ShellSettings.hasWallpaper

        Repeater {
            model: [ { label: qsTr("Bright"), v: 0.0 },
                     { label: qsTr("Normal"), v: 0.25 },
                     { label: qsTr("Dark"),   v: 0.5 } ]
            delegate: Rectangle {
                readonly property bool active: Math.abs(ShellSettings.wallpaperDim - modelData.v) < 0.05
                width: (dimRow.width - dimRow.spacing * 2) / 3
                height: Theme.touchTarget * 0.8
                color: active ? Theme.accent : Theme.tileOff
                border.width: 0
                Text {
                    anchors.centerIn: parent
                    text: modelData.label
                    color: active ? Theme.textOnAccent : Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: ShellSettings.wallpaperDim = modelData.v
                }
            }
        }
    }

    // ---- thumbnails (first cell = "None")
    GridView {
        id: grid
        anchors.top: dimRow.visible ? dimRow.bottom : header.bottom
        anchors.topMargin: Theme.smallSpacing
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Theme.largeSpacing
        clip: true
        cellWidth: Math.floor(width / 3)
        cellHeight: Math.round(cellWidth * 1.5)
        model: picker.files.length + 1
        cacheBuffer: cellHeight * 2

        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight
            readonly property string file: index === 0 ? "" : picker.files[index - 1]
            readonly property bool selected: ShellSettings.wallpaper === file

            Rectangle {
                anchors.fill: parent
                anchors.margins: 3
                color: Theme.panel
                border.width: selected ? 3 : 0
                border.color: Theme.accent

                Image {
                    anchors.fill: parent
                    anchors.margins: selected ? 3 : 0
                    visible: file !== ""
                    source: file !== "" ? "file://" + encodeURI(file) : ""
                    sourceSize.width: 200
                    sourceSize.height: 300
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: false
                }
                Text {
                    anchors.centerIn: parent
                    visible: file === ""
                    text: qsTr("None")
                    color: Theme.text
                    font.pixelSize: Theme.fontMedium
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: ShellSettings.wallpaper = file
            }
        }

        Text {
            anchors.centerIn: parent
            visible: picker.files.length === 0
            width: parent.width * 0.8
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: Theme.fontSmall
            y: Theme.touchTarget * 3
            text: qsTr("No images found.\nPut pictures in ~/Pictures or start with --wallpaper <file>.")
        }
    }
}
