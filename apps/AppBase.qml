// Shared window frame: Caspian style header + theme colours.
//
// Responsive rules (every caspian app inherits them):
//  * `u` is the layout unit. It follows the SMALLER of "width / 20" and
//    "height / 32", so a phone in portrait gets exactly what it had before,
//    while a wide desktop window or a phone in landscape never blows the UI
//    up (the old code used width / 20 only, which made a 1920 px window use
//    96 px "units").
//  * Content lives in a centred frame that is at most `maxContent` wide
//    (default 34 u). Apps that want the whole window (Gallery) raise it.
//  * Apps place their children relative to the content area (`parent` inside
//    an app body), never to the window, so the frame can be narrower than
//    the window.
import QtQuick

Window {
    id: win
    visible: true
    width: 480
    height: 800
    minimumWidth: 280
    minimumHeight: 360
    title: subtitle
    color: bg

    property string heading: "CASPIAN"
    property string subtitle: ""

    // The shell's Back button arrives as Escape. An app with sub-pages sets
    // backHandler to step back and return true; otherwise Back goes to Start
    // and the app stays open.
    property var backHandler: null
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (win.backHandler && win.backHandler())
                return
            win.showNormal()
            win.showMinimized()
        }
    }
    default property alias content: body.data

    readonly property color bg: Helper.dark ? "#000000" : "#ffffff"
    readonly property color fg: Helper.dark ? "#ffffff" : "#000000"
    readonly property color panel: Helper.dark ? "#1f1f1f" : "#e6e6e6"
    readonly property color key: Helper.dark ? "#333333" : "#d0d0d0"
    readonly property color muted: Helper.dark ? "#a0a0a0" : "#606060"
    readonly property color accent: Helper.accent

    // layout unit (see above)
    readonly property real u: Math.max(14, Math.min(40, Math.min(width / 20, height / 32)))
    // widest the content may become; an app can override it
    property real maxContent: u * 34
    // width of the centred content frame
    readonly property real contentWidth: Math.min(width, maxContent)
    // true when the window is clearly wider than a phone column
    readonly property bool wideWindow: width >= u * 36
    // true when the window is landscape-shaped
    readonly property bool landscape: width > height * 1.15

    Item {
        id: frame
        width: win.contentWidth
        height: parent.height
        anchors.horizontalCenter: parent.horizontalCenter

        Column {
            id: head
            x: win.u
            y: win.u * 0.5
            width: parent.width - win.u * 2
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: win.heading; color: win.fg
                font.pixelSize: win.u * 0.7; font.letterSpacing: 1
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: win.subtitle; color: win.fg
                font.pixelSize: win.u * 2.2; font.weight: Font.Light
            }
        }
        Item {
            id: body
            anchors.top: head.bottom
            anchors.topMargin: win.u * 0.5
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
        }
    }
}
