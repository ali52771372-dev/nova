// AppIcon.qml - an app's icon, Caspian style: a flat white glyph.
//
// Loads image://appicon/<name>?mono (see IconProvider). If the icon cannot
// be found, a thin white initial letter is shown instead.
import QtQuick
import caspian.shell

Item {
    id: iconRoot

    property string iconName: ""
    property string fallbackText: ""
    property bool mono: false

    Image {
        id: img
        anchors.fill: parent
        visible: status === Image.Ready
        // Resolution order:
        //   1. caspian-* icons have a white-glyph twin for tiles (-mono);
        //   2. the icon named by the launcher/tile;
        //   3. the bundled CASPIAN icon for that short name ("phone", "settings",
        //      "wifi" are what older layouts saved - they keep working).
        // Other icons are silhouetted by IconProvider when mono is requested.
        function resolve(base, monoWanted) {
            if (base.length === 0)
                return ""
            const suffixed = monoWanted && base.indexOf("caspian-") === 0 ? base + "-mono" : base
            if (AppLauncher.hasIcon(suffixed))
                return suffixed
            if (AppLauncher.hasIcon(base))
                return base
            // Older layouts (and older seeds) saved theme icon names for the
            // three built-in screens; map them to the bundled CASPIAN glyphs.
            const legacy = {
                "preferences-system": "caspian-settings",
                "settings": "caspian-settings",
                "phone": "caspian-phone",
                "network-wireless": "caspian-wifi",
                "wifi": "caspian-wifi"
            }
            const alias = legacy[base] || ("caspian-" + base)
            const aliasMono = monoWanted ? alias + "-mono" : alias
            if (AppLauncher.hasIcon(aliasMono))
                return aliasMono
            if (AppLauncher.hasIcon(alias))
                return alias
            return ""
        }
        readonly property string name: resolve(iconRoot.iconName, iconRoot.mono)
        source: name.length > 0
                ? "image://appicon/" + name + (iconRoot.mono ? "?mono" : "")
                : ""
        sourceSize.width: Math.max(32, Math.ceil(iconRoot.width))
        sourceSize.height: Math.max(32, Math.ceil(iconRoot.height))
        fillMode: Image.PreserveAspectFit
        asynchronous: false
        cache: true
        smooth: true
        mipmap: true
    }

    Text {
        anchors.centerIn: parent
        visible: img.status !== Image.Ready
        text: iconRoot.fallbackText.length > 0
              ? iconRoot.fallbackText[0].toUpperCase() : "?"
        color: "#ffffff"
        font.family: Theme.fontFamily
        font.pixelSize: Math.round(iconRoot.height * 0.7)
        font.weight: Font.Light
    }
}
