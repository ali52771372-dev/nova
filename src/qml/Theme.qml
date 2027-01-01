// Theme.qml - Kirigami-backed theme singleton (device builds).
//
// Kirigami.Units supplies the DPI-aware sizes; the colours deliberately do
// NOT come from the KDE colour scheme any more - they follow the Caspian
// palette (black/white, flat grey panels, the 20 Caspian accent colours),
// switched by ShellSettings.dark.
pragma Singleton
import QtQuick
import org.kde.kirigami as Kirigami
import caspian.shell


QtObject {
    readonly property bool dark: ShellSettings.dark

    // ---- colours ------------------------------------------------------
    readonly property color background: dark ? "#000000" : "#ffffff"
    readonly property color panel:      dark ? "#1f1f1f" : "#e9e9e9"
    readonly property color tileOff:    dark ? "#3b3b3b" : "#cdcdcd"
    readonly property color text:       dark ? "#ffffff" : "#000000"
    readonly property color textMuted:  dark ? "#9a9a9a" : "#666666"
    readonly property color border:     dark ? "#343434" : "#c4c4c4"
    readonly property color accent: ShellSettings.accentColor

    readonly property var accentPalette: [
        "#a4c400", "#60a917", "#008a00", "#00aba9", "#1ba1e2",
        "#0078d7", "#0050ef", "#6a00ff", "#aa00ff", "#f472d0",
        "#d80073", "#a20025", "#e51400", "#fa6800", "#f0a30a",
        "#e3c800", "#825a2c", "#6d8764", "#647687", "#76608a"
    ]

    // ---- type ---------------------------------------------------------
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

    // Sizes derive from gridUnit (~ the line height, DPI aware). The old
    // code multiplied a *point* size and used it as pixels, which made all
    // text tiny on high-DPI phone screens.
    readonly property int fontSmall: Math.round(Kirigami.Units.gridUnit * 0.75)
    readonly property int fontMedium: Math.round(Kirigami.Units.gridUnit * 1.05)
    readonly property int fontLarge: Math.round(Kirigami.Units.gridUnit * 1.7)
    readonly property int fontHuge: Math.round(Kirigami.Units.gridUnit * 3.6)

    // ---- shape and surfaces (one place for the whole look) -----------
    // Corner radii scale with the grid unit, so they match on every DPI.
    // The user can choose square corners in Settings > Personalization.
    readonly property bool squareCorners: ShellSettings.cornerStyle === "square"
    readonly property int radiusSmall: squareCorners ? 0 : Math.max(2, Math.round(Kirigami.Units.gridUnit * 0.25))
    readonly property int radiusMedium: squareCorners ? 0 : Math.max(4, Math.round(Kirigami.Units.gridUnit * 0.5))
    readonly property int radiusLarge: squareCorners ? 0 : Math.max(6, Math.round(Kirigami.Units.gridUnit * 0.9))
    readonly property color surface: panel
    readonly property color surfaceHover: dark ? "#2c2c2c" : "#dcdcdc"
    readonly property color textOnAccent: "#ffffff"

    // ---- motion (durations in ms; scale with animationScale) ----------
    readonly property int durationFast: Math.round(120 * animationScale)
    readonly property int durationNormal: Math.round(240 * animationScale)

    readonly property int smallSpacing: Kirigami.Units.smallSpacing
    readonly property int largeSpacing: Kirigami.Units.largeSpacing
    readonly property int touchTarget: Math.round(Kirigami.Units.gridUnit * 1.8)

    readonly property int unit: Math.max(40,
        Math.min(88, Math.round(Kirigami.Units.gridUnit * 2.2)))

    // ---- device profile ----------------------------------------------
    // Same contract as qml-plain/Theme.qml: main.cpp publishes the real
    // MemTotal so a 2 GB board turns off the expensive, non-essential parts.
    readonly property int memTotalMb: (typeof startupMemTotalMb === "number")
                                      ? startupMemTotalMb : 0
    readonly property bool lowRam: (typeof startupLowRam === "boolean")
                                   ? startupLowRam : (memTotalMb > 0 && memTotalMb <= 2560)

    // ---- animation budget --------------------------------------------
    // Multiplier for non-essential animation durations. 1.0 = full motion;
    // 0 = reduce motion (instant). Set via CASPIAN_ANIM_SCALE=0 for weak GPUs.
    // main.cpp publishes startupAnimScale from the env; default 1.0.
    readonly property real animationScale: (typeof startupAnimScale === "number")
                                           ? startupAnimScale : (lowRam ? 0.75 : 1.0)
    // Non-essential motion (parallax, entrance stagger) is off on low RAM.
    readonly property bool richMotion: !lowRam && animationScale > 0

    // ---- adaptive layout ---------------------------------------------
    // Desktop / tablet layout (tiles left, widgets right) starts at about
    // 42 x 28 grid units, DPI aware so a high-DPI phone never qualifies.
    readonly property real wideMinWidth: Kirigami.Units.gridUnit * 42
    readonly property real wideMinHeight: Kirigami.Units.gridUnit * 28
}
