// PREVIEW STUB of the C++ singleton of the same name.
pragma Singleton
import QtQuick

QtObject {
    readonly property bool wifiEnabled: true
    readonly property bool bluetoothEnabled: false
    readonly property bool airplaneMode: false
    readonly property int volume: 60
    readonly property int brightness: 70
    readonly property bool volumeAvailable: true
    readonly property bool brightnessAvailable: true
    readonly property bool flashlightAvailable: true
    readonly property bool flashlight: false
    signal stateChanged()
    signal operationFailed(string message)
    function refresh() {}
    function toggleWifi() { return true }
    function toggleBluetooth() { return true }
    function toggleAirplaneMode() { return true }
    function toggleFlashlight() { return true }
    function setVolume(v) { return true }
    function setBrightness(v) { return true }
    function screenPower(on) {}
    function screenshotPath() { return "/tmp/caspian-preview-shot.png" }
    function openNetworkSettings() { return false }
    function openBluetoothSettings() { return false }
    function openSoundSettings() { return false }
    function openDisplaySettings() { return false }
    function powerAction(a) { return false }
}
