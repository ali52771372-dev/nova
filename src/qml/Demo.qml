// Demo.qml - demo-mode root: the identical shell UI in an ordinary window.
//
// Used for developing the shell on a desktop machine and in headless CI
// (QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software). No Wayland code
// is loaded in this mode, so the same binary runs anywhere.
import QtQuick
import caspian.shell


Window {
    id: root

    // "WIDTHxHEIGHT" from --demo-size (default 480x854, a phone screen).
    readonly property int demoW: demoSizeStr.indexOf("x") > 0
        ? parseInt(demoSizeStr.substring(0, demoSizeStr.indexOf("x")))
        : 480
    readonly property int demoH: demoSizeStr.indexOf("x") > 0
        ? parseInt(demoSizeStr.substring(demoSizeStr.indexOf("x") + 1))
        : 854

    width: demoW
    height: demoH
    visible: true
    title: "CASPIAN Shell (demo mode)"
    color: Theme.background

    Rectangle {
        id: appArea
        anchors.fill: parent
        color: Theme.background
    }

    Shell {
        id: shell
        objectName: "shell"
        anchors.fill: parent

        // Demo mode has no compositor, so apps open as ordinary windows on
        // the host desktop. Without this handler a tap only hid the Start
        // screen and showed the placeholder - nothing was ever started.
        onLaunchRequested: (desktopId) => {
            const ok = AppLauncher.launch(desktopId)
            shell.startVisible = true          // stay on the Start screen
            toast.show(ok ? qsTr("Launched in a separate window")
                          : qsTr("Could not start this app"))
        }
    }

    // small transient message above the navigation bar
    Rectangle {
        id: toast
        function show(msg) { toastText.text = msg; opacity = 1; toastTimer.restart() }
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: shell.bottomInset + Theme.largeSpacing
        width: toastText.width + Theme.largeSpacing * 2
        height: toastText.height + Theme.largeSpacing
        color: Theme.panel
        border.color: Theme.accent
        border.width: 2
        opacity: 0
        visible: opacity > 0
        z: 1000
        Behavior on opacity { NumberAnimation { duration: 150 } }
        Text {
            id: toastText
            anchors.centerIn: parent
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
        }
        Timer { id: toastTimer; interval: 2200; onTriggered: toast.opacity = 0 }
    }
}
