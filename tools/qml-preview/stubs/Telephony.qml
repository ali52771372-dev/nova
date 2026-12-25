// PREVIEW STUB of the C++ singleton of the same name.
pragma Singleton
import QtQuick

QtObject {
    readonly property bool toolInstalled: false
    readonly property bool available: false
    readonly property bool registered: false
    readonly property bool simLocked: false
    readonly property string operatorName: ""
    readonly property int signalQuality: -1
    readonly property string callState: "idle"
    readonly property string callNumber: ""
    readonly property bool callIncoming: false
    readonly property double activeSince: 0
    signal incomingCall(string number)
    signal callEnded(string number)
    signal operationFailed(string message)
    function dial(n) { return false }
    function answer() {}
    function hangup() {}
    function refresh() {}

    // The real ModemManager service emits this when a message lands.
    signal smsReceived(string sender, string text)
}
