// PREVIEW STUB of the C++ ShellSettings singleton (same property names).
pragma Singleton
import QtQuick

QtObject {
    id: root
    property bool dark: true
    readonly property string theme: dark ? "dark" : "light"
    property color accentColor: "#0078d7"
    property string wallpaper: ""
    readonly property url wallpaperUrl: wallpaper === "" ? "" : "file://" + wallpaper
    readonly property bool hasWallpaper: wallpaper !== ""
    property real wallpaperDim: 0.25
    property bool moreTiles: false
    property string layoutMode: "auto"
    property bool transparentTiles: true
    readonly property string layoutPath: "/tmp/caspian-preview-layout.json"
    readonly property string settingsPath: "/tmp/caspian-preview-settings.json"
    function listWallpapers() { return @WALLPAPERS@ }
    property int appsOffered: 1
    property bool dnd: false
    property int screenOffSeconds: 60
    property int lockDelaySeconds: 0
    property var keyboardLayouts: ["en", "fa"]
    readonly property bool hasPin: false
    function checkPin(pin) { return true }
    function setPin(o, n) { return true }
    function clearPin(p) { return true }
    function pinLockoutRemaining() { return 0 }
    function saveNow() {}
}
