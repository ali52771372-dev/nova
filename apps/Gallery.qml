import QtQuick

AppBase {
    id: app
    backHandler: function () {
        if (viewing >= 0) { viewing = -1; return true }
        return false
    }
    heading: "PICTURES"
    subtitle: "photos"
    maxContent: 100000          // use the whole window

    property var imgs: []
    property int viewing: -1
    property bool confirmingDelete: false
    function reload() { imgs = Helper.images() }
    Component.onCompleted: reload()

    GridView {
        id: grid
        anchors.fill: parent
        anchors.leftMargin: 2; anchors.rightMargin: 2
        // about one thumbnail per 9 units: 3 columns on a phone, more on wide windows
        readonly property int columnsFit: Math.max(3, Math.round(width / (app.u * 9)))
        cellWidth: Math.floor(width / columnsFit); cellHeight: cellWidth
        clip: true
        model: app.imgs
        delegate: Item {
            width: grid.cellWidth; height: grid.cellHeight
            Image {
                anchors.fill: parent; anchors.margins: 1
                source: modelData.url
                sourceSize.width: 256; sourceSize.height: 256
                fillMode: Image.PreserveAspectCrop
                asynchronous: true; cache: false
            }
            MouseArea { anchors.fill: parent; onClicked: app.viewing = index }
        }
        Text {
            visible: app.imgs.length === 0
            anchors.centerIn: parent; width: parent.width - app.u * 2
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            text: "No pictures in ~/Pictures yet. Screenshots land in Pictures/Screenshots."
            color: app.muted; font.pixelSize: app.u * 0.9
        }
    }

    Rectangle {
        id: viewer
        visible: app.viewing >= 0
        anchors.fill: parent
        color: "#000000"
        z: 10
        Item {
            id: stage
            anchors.fill: parent
            anchors.bottomMargin: app.u * 3.6
            clip: true
            Image {
                id: big
                width: stage.width; height: stage.height
                source: app.viewing >= 0 && app.viewing < app.imgs.length ? app.imgs[app.viewing].url : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.width: 2048; sourceSize.height: 2048
                onSourceChanged: { scale = 1; x = 0; y = 0 }
            }
            PinchHandler { target: big; minimumScale: 1; maximumScale: 6 }
            DragHandler { target: big; enabled: big.scale > 1 }
            TapHandler { acceptedButtons: Qt.LeftButton; gesturePolicy: TapHandler.DragThreshold
                         onDoubleTapped: { big.scale = 1; big.x = 0; big.y = 0 } }
        }
        // counter + file name: the viewer should say what you are looking at
        Text {
            anchors.top: parent.top
            anchors.topMargin: app.u * 0.6
            anchors.horizontalCenter: parent.horizontalCenter
            text: (app.viewing + 1) + " / " + app.imgs.length + "   ·   "
                  + (app.viewing >= 0 && app.viewing < app.imgs.length
                     ? app.imgs[app.viewing].path.split("/").pop() : "")
            color: "#dddddd"
            font.pixelSize: app.u * 0.7
        }

        // delete asks once: the file goes to the trash, and that is irreversible
        Rectangle {
            visible: app.confirmingDelete
            anchors.fill: parent
            color: Qt.rgba(0, 0, 0, 0.6)
            z: 20
            Rectangle {
                anchors.centerIn: parent
                width: Math.min(app.width - app.u * 3, app.u * 28)
                height: app.u * 8
                color: "#1f1f1f"
                Column {
                    anchors.centerIn: parent
                    spacing: app.u * 0.6
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Move this picture to the trash?")
                        color: "#ffffff"
                        font.pixelSize: app.u * 0.9
                    }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: app.u * 0.6
                        CapButton {
                            width: app.u * 7; height: app.u * 2.4
                            label: qsTr("Delete"); fill: "#e51400"; fontSize: app.u * 0.85
                            onClicked: {
                                if (app.viewing >= 0 && app.viewing < app.imgs.length)
                                    Helper.trash(app.imgs[app.viewing].path)
                                app.confirmingDelete = false
                                app.viewing = -1
                                app.reload()
                            }
                        }
                        CapButton {
                            width: app.u * 7; height: app.u * 2.4
                            label: qsTr("Keep"); fill: "#333333"; ink: "#ffffff"; fontSize: app.u * 0.85
                            onClicked: app.confirmingDelete = false
                        }
                    }
                }
            }
        }

        Row {
            anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: app.u * 0.6; spacing: app.u * 0.5
            CapButton { width: app.u * 3.5; height: app.u * 2.6; label: "‹"; fill: app.key; ink: app.fg; fontSize: app.u * 1.3
                        onClicked: app.viewing = (app.viewing + app.imgs.length - 1) % app.imgs.length }
            CapButton { width: app.u * 4.5; height: app.u * 2.6; label: "Close"; fill: app.accent; fontSize: app.u * 0.9; onClicked: app.viewing = -1 }
            CapButton { width: app.u * 4.5; height: app.u * 2.6; label: "Delete"; fill: "#e51400"; fontSize: app.u * 0.9
                        onClicked: app.confirmingDelete = true }
            CapButton { width: app.u * 3.5; height: app.u * 2.6; label: "›"; fill: app.key; ink: app.fg; fontSize: app.u * 1.3
                        onClicked: app.viewing = (app.viewing + 1) % app.imgs.length }
        }
    }
}
