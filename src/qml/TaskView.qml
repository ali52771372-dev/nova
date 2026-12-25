// TaskView.qml - Nova "running apps" switcher (long-press Back).
//
// Cards show the last picture of each open app. Tap = switch to it,
// the X on a card = close that app. Apps that stay open keep their RAM, so
// this is where you get rid of them.
//
// Input: `tasks` = [{ id, title, appId, thumb (image url or ""), current }]
import QtQuick
import nova.shell

Rectangle {
    id: view

    property var tasks: []
    signal activated(int taskId)
    signal closed(int taskId)
    signal closeAll()
    signal dismissed()

    color: Qt.alpha(Theme.background, 0.97)

    // swallow touches; tap on empty space leaves the switcher
    MouseArea { anchors.fill: parent; onClicked: view.dismissed() }

    readonly property real gap: Theme.largeSpacing
    readonly property real cardW: Math.floor((width - gap * 3) / 2)
    readonly property real cardH: Math.round(cardW * Math.max(1.2, Math.min(1.9, height / Math.max(1, width))))

    Text {
        x: Theme.largeSpacing
        y: Theme.smallSpacing
        id: heading
        text: qsTr("running apps · %1").arg(view.tasks.length)
        color: Theme.text
        font.family: Theme.fontFamily
        font.weight: Font.Light
        font.pixelSize: Theme.fontLarge * 1.3
    }

    Flickable {
        id: flick
        anchors.top: heading.bottom
        anchors.topMargin: Theme.smallSpacing
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        contentWidth: width
        contentHeight: grid.height + closeAllLabel.height + Theme.largeSpacing * 4
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Grid {
            id: grid
            x: view.gap
            y: view.gap / 2
            columns: 2
            spacing: view.gap

            Repeater {
                model: view.tasks
                delegate: Item {
                    id: card
                    width: view.cardW
                    height: view.cardH + Theme.touchTarget * 0.8
                    opacity: 0
                    scale: 0.92
                    Component.onCompleted: { opacity = 1; scale = 1 }
                    Behavior on opacity { NumberAnimation { duration: 180 } }
                    Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                    Rectangle {
                        id: thumb
                        width: parent.width
                        height: view.cardH
                        color: Theme.panel
                        border.width: modelData.current ? 3 : 0
                        border.color: Theme.accent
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
                        Text {      // no picture yet: big initial on the accent colour
                            anchors.centerIn: parent
                            visible: modelData.thumb === ""
                            text: modelData.title.length ? modelData.title[0].toUpperCase() : "?"
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.weight: Font.Light
                            font.pixelSize: view.cardW * 0.4
                        }
                        Rectangle { anchors.fill: parent; color: "#000000"
                                    opacity: cardTap.pressed ? 0.25 : 0 }
                        TapHandler { id: cardTap; onTapped: view.activated(modelData.id) }
                    }

                    Column {
                        anchors.top: thumb.bottom
                        anchors.topMargin: 4
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 1
                        Text {
                            width: parent.width
                            text: modelData.title
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            font.weight: modelData.current ? Font.DemiBold : Font.Normal
                            elide: Text.ElideRight
                        }
                        Text {
                            width: parent.width
                            visible: modelData.appId !== ""
                            text: modelData.appId
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.max(9, Theme.fontSmall * 0.82)
                            elide: Text.ElideRight
                        }
                    }

                    Rectangle {     // close button
                        width: Math.round(Theme.touchTarget * 0.75)
                        height: width
                        anchors.top: thumb.top
                        anchors.right: thumb.right
                        color: closeTap.pressed ? Theme.accent : Qt.alpha(Theme.background, 0.8)
                        border.width: 2
                        border.color: Theme.text
                        Text {
                            anchors.centerIn: parent
                            text: "✕"
                            color: Theme.text
                            font.pixelSize: Theme.fontMedium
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
            font.pixelSize: Theme.fontMedium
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
