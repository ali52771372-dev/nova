// Theme.qml - plain QtQuick theme (used when CASPIAN_WITH_KIRIGAMI=OFF).
// Exposes exactly the same properties as the Kirigami variant.
//
// Palette and type follow Caspian / Caspian: pure black
// (or white) background, flat grey panels, light-weight clean type
// and the 20 classic Caspian accent colours.
pragma Singleton
import QtQuick
import caspian.shell


QtObject {
    readonly property bool dark: ShellSettings.dark

    // ---- colours ------------------------------------------------------
    readonly property color background: dark ? "#000000" : "#ffffff"
    readonly property color panel:      dark ? "#1f1f1f" : "#e9e9e9"
    // "off" quick-action tiles, jump-list cells that are not available
    readonly property color tileOff:    dark ? "#3b3b3b" : "#cdcdcd"
    readonly property color text:       dark ? "#ffffff" : "#000000"
    readonly property color textMuted:  dark ? "#9a9a9a" : "#666666"
    readonly property color border:     dark ? "#343434" : "#c4c4c4"
    readonly property color accent: ShellSettings.accentColor

    // The 20 Caspian accent colours (Settings > personalization)
    readonly property var accentPalette: [
        "#a4c400", "#60a917", "#008a00", "#00aba9", "#1ba1e2",
        "#0078d7", "#0050ef", "#6a00ff", "#aa00ff", "#f472d0",
        "#d80073", "#a20025", "#e51400", "#fa6800", "#f0a30a",
        "#e3c800", "#825a2c", "#6d8764", "#647687", "#76608a"
    ]

    // ---- type ---------------------------------------------------------
    // First installed family wins; Open Sans / Noto Sans are the usual fallbacks.
    readonly property string fontFamily: pickFont(
        ["Selawik", "Open Sans", "Noto Sans", "Cantarell", "DejaVu Sans"])

    function pickFont(list) {
        if (typeof Qt.fontFamilies === "function") {
            const have = Qt.fontFamilies()
            for (let i = 0; i < list.length; ++i)
                if (have.indexOf(list[i]) >= 0)
                    return list[i]
        }
        return list[0]
    }

    readonly property int fontSmall: 13      // tile names, captions
    readonly property int fontMedium: 19     // list rows, body
    readonly property int fontLarge: 30      // page titles, lock date
    readonly property int fontHuge: 70       // lock-screen clock

    readonly property int smallSpacing: 6
    readonly property int largeSpacing: 14
    readonly property int touchTarget: 44

    readonly property int unit: 48

    // ---- device profile ----------------------------------------------
    // main.cpp publishes the real MemTotal and a low-RAM flag. On a 2 GB board
    // the shell keeps every navigation but drops the parts that cost frames:
    // the wallpaper parallax, the per-tile entrance stagger and the long
    // flip interval. Everything else looks identical to a big device.
    readonly property int memTotalMb: (typeof startupMemTotalMb === "number")
                                      ? startupMemTotalMb : 0
    readonly property bool lowRam: (typeof startupLowRam === "boolean")
                                   ? startupLowRam : (memTotalMb > 0 && memTotalMb <= 2560)

    // ---- animation budget --------------------------------------------
    // Multiplier applied to non-essential animation durations. 1.0 = full
    // Caspian motion; 0 = reduce motion (instant transitions). Set via
    // CASPIAN_ANIM_SCALE=0 for weak GPUs that stutter on the turnstile/flip, or
    // from Settings > personalization > Reduce motion (writes the same env).
    // main.cpp publishes startupAnimScale from the env; default 1.0.
    readonly property real animationScale: (typeof startupAnimScale === "number")
                                           ? startupAnimScale : (lowRam ? 0.75 : 1.0)
    // Non-essential motion (parallax, entrance stagger) is off on low RAM.
    readonly property bool richMotion: !lowRam && animationScale > 0

    // ---- adaptive layout ---------------------------------------------
    // Desktop / tablet layout (tiles left, widgets right) from this size up.
    readonly property real wideMinWidth: 760
    readonly property real wideMinHeight: 520
}
