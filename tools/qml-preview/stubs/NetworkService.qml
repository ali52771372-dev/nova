// PREVIEW STUB of the C++ singleton of the same name.
pragma Singleton
import QtQuick

QtObject {
    readonly property var networks: [
        { ssid: "Home", signal: 88, bars: 4, secure: true, security: "WPA2", active: true, known: true },
        { ssid: "Cafe", signal: 55, bars: 3, secure: true, security: "WPA2", active: false, known: false },
        { ssid: "Guest", signal: 30, bars: 2, secure: false, security: "", active: false, known: false } ]
    readonly property bool available: true
    readonly property bool scanning: false
    readonly property bool busy: false
    readonly property string activeSsid: "Home"
    signal connectFinished(bool ok, string ssid, string message)
    function scan() {}
    function connectTo(ssid, pw) { connectFinished(true, ssid, "") }
    function disconnectActive() {}
    function forget(ssid) {}

    // TopBar calls this on every wifi tick in the real service.
    function refreshActive() { }
}
