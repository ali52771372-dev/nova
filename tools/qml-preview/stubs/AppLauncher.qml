// PREVIEW STUB of the C++ AppLauncher singleton.
pragma Singleton
import QtQuick

QtObject {
    id: root
    property string socketName: "wayland-0"
    property bool compositorActive: false
    readonly property int appCount: apps.length
    property var apps: []
    signal launched(string desktopId, string name)

    readonly property var fake: [
        ["Alarms & Clock", "clock"], ["Calculator", "calc"], ["Calendar", "calendar"],
        ["Camera", "camera"], ["Edge", "globe"], ["Files", "folder"],
        ["Groove Music", "music"], ["Mail", "mail"], ["Maps", "map"],
        ["Messaging", "chat"], ["App Store", "bag"], ["Phone", "phone"],
        ["Photos", "photos"], ["People", "person"], ["Settings", "gear"],
        ["Terminal", "terminal"], ["Weather", "sun"], ["Xbox", "game"],
        ["7-Zip", "folder"], ["Voice Recorder", "mic"]
    ]
    function rescan() {
        const list = []
        for (const f of fake)
            list.push({ appId: f[1] + ".desktop", desktopId: f[1] + ".desktop",
                        name: f[0], icon: f[1], path: "" })
        apps = list
    }
    function launch(id) { return true }
    function launchAt(row) { return true }
    function hasIcon(name) { return name.length > 0 }
    function publishSessionEnv() {}
}
