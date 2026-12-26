// TaskView.qml - Caspian "running apps" switcher (long-press Back).
//
// Small, even cards in a grid: each shows the last picture of an open app,
// its name underneath, and a small X to close it. Tap = switch to the app,
// tap on empty space = leave the switcher.
//
// Input: `tasks` = [{ id, title, appId, thumb (image url or ""), current }]
import QtQuick
import caspian.shell

Rectangle {
    id: view

    property var tasks: []
    signal activated(int taskId)
    signal closed(int taskId)
    signal closeAll()
    signal dismissed()

    color: Theme.background

    // tap on empty space leaves the switcher
    MouseArea { anchors.fill: parent; onClicked: view.dismissed() }

    readonly property real margin: Theme.smallSpacing * 2
    readonly property real gap: Theme.smallSpacing
    // 3 columns on a phone, 4 on a wide screen (TV)
    readonly property int cols: width >= 900 ? 4 : 3
    readonly property real cardW: Math.floor((width - margin * 2 - gap * (cols - 1)) / cols)
    // compact picture: a bit taller than wide, never the full screen shape
    readonly property real thumbH: Math.round(cardW * 1.3)
    readonly property real labelH: Math.round(Theme.fontSmall * 2.2)

    Text {
        id: heading
        x: view.margin
        y: Theme.smallSpacing
        text: qsTr("Running apps") + (view.tasks.length > 0 ? "  ·  " + view.tasks.length : "")
        color: Theme.text
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Math.round(Theme.fontMedium * 1.1)
    }

    Flickable {
        id: flick
        anchors.top: heading.bottom
        anchors.topMargin: Theme.smallSpacing
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        contentWidth: width
        contentHeight: grid.height + closeAllLabel.height + Theme.largeSpacing * 3
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Grid {
            id: grid
            x: view.margin
            y: Theme.smallSpacing
            columns: view.cols
            spacing: view.gap

            Repeater {
                model: view.tasks
                delegate: Item {
                    id: card
                    width: view.cardW
                    height: view.thumbH + view.labelH
                    opacity: 0
                    Component.onCompleted: opacity = 1
                    Behavior on opacity { NumberAnimation { duration: 150 } }

                    // the picture (or the app's initial when there is none)
                    Rectangle {
                        id: thumb
                        width: parent.width
                        height: view.thumbH
                        color: Theme.panel
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: modelData.thumb
                            visible: modelData.thumb !== "" && status === Image.Ready
                            fillMode: Image.PreserveAspectCrop
                            verticalAlignment: Image.AlignTop
                            asynchronous: false
                            cache: true
                        }
                        Text {
                            anchors.centerIn: parent
                            visible: modelData.thumb === ""
                            text: modelData.title.length ? modelData.title[0].toUpperCase() : "?"
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.weight: Font.Light
                            font.pixelSize: Math.round(view.cardW * 0.35)
                        }
                        // press feedback
                        Rectangle {
                            anchors.fill: parent
                            color: "#000000"
                            opacity: cardTap.pressed ? 0.25 : 0
                        }
                        // the app that is in front now
                        Rectangle {
                            visible: modelData.current
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 3
                            color: Theme.accent
                        }
                        TapHandler { id: cardTap; onTapped: view.activated(modelData.id) }
                    }

                    // name, one line, under the picture
                    Text {
                        x: 2
                        anchors.top: thumb.bottom
                        anchors.topMargin: Math.round(Theme.smallSpacing * 0.8)
                        width: parent.width - 4
                        text: modelData.title
                        color: modelData.current ? Theme.accent : Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(Theme.fontSmall * 0.9)
                        font.weight: modelData.current ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                    }

                    // small close button in the corner
                    Rectangle {
                        width: Math.round(Theme.touchTarget * 0.6)
                        height: width
                        anchors.top: thumb.top
                        anchors.right: thumb.right
                        color: closeTap.pressed ? Theme.accent : Qt.alpha("#000000", 0.6)
                        Text {
                            anchors.centerIn: parent
                            text: "✕"
                            color: "#ffffff"
                            font.family: "DejaVu Sans"
                            font.pixelSize: Math.round(Theme.fontSmall * 0.9)
                        }
                        TapHandler { id: closeTap; onTapped: view.closed(modelData.id) }
                    }
                }
            }
        }

        Text {
            id: closeAllLabel
            visible: view.tasks.length > 0
            anchors.horizontalCenter: parent.horizontalCenter
            y: grid.y + grid.height + Theme.largeSpacing
            text: qsTr("Close all apps")
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(Theme.fontSmall * 1.05)
            TapHandler { onTapped: view.closeAll() }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: view.tasks.length === 0
        text: qsTr("No apps are running")
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontMedium
    }
}
