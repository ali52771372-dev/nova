// NavBar.qml - Caspian navigation bar: back, start, search.
// Thin glyphs on the background colour, drawn in code. The Start icon can be
// replaced by the user (see START BUTTON ICON below).
import QtQuick
import caspian.shell

Item {
    id: navBar

    signal backButtonClicked()
    signal backLongPressed()           // opens the task switcher
    signal startButtonClicked()
    signal searchButtonClicked()
    signal keyboardButtonClicked()     // show / hide the on-screen keyboard
    property bool keyboardActive: false

    // true over a wallpaper (Start screen)
    property bool translucent: false

    height: Math.round(Theme.touchTarget * 1.05)

    Rectangle {
        anchors.fill: parent
        color: navBar.translucent ? Qt.alpha(Theme.background, 0.35) : Theme.background
    }

    readonly property real glyph: Math.round(Theme.fontLarge * 0.95)

    Row {
        anchors.centerIn: parent
        spacing: parent.width * 0.10

        // ---------------- Back: thin arrow with a tail
        Item {
            id: backBtn
            width: Theme.touchTarget * 1.5
            height: navBar.height
            opacity: backTap.pressed ? 0.45 : 1
            Canvas {
                anchors.centerIn: parent
                width: navBar.glyph; height: navBar.glyph
                renderTarget: Canvas.Image
                property color ink: Theme.text
                onInkChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    c.strokeStyle = ink
                    c.lineWidth = 2
                    c.lineJoin = "miter"
                    c.beginPath()
                    c.moveTo(width * 0.92, height * 0.5)
                    c.lineTo(width * 0.10, height * 0.5)
                    c.moveTo(width * 0.42, height * 0.18)
                    c.lineTo(width * 0.10, height * 0.5)
                    c.lineTo(width * 0.42, height * 0.82)
                    c.stroke()
                }
            }
            TapHandler {
                id: backTap
                longPressThreshold: 0.55
                onTapped: navBar.backButtonClicked()
                onLongPressed: navBar.backLongPressed()
            }
        }

        // ---------------- Start button
        //
        // ====================== START BUTTON ICON ======================
        // This is the ONE place to change the Start icon.
        //
        // Option 1 (no rebuild): drop your own image into the shell config
        // folder - the folder that holds settings.json, normally
        //     ~/.config/caspian-shell/
        // and name it exactly   start-icon.svg   or   start-icon.png
        // (SVG wins if both exist). Use a square image with a transparent
        // background, at least 128 x 128 px for PNG. Restart the shell.
        // A ready-to-edit template is shipped as  assets/start-icon.svg.
        //
        // Option 2 (rebuild): replace src/qml/icons/start-icon.png (for the
        // dark theme) and start-icon-dark.png (for the light theme).
        //
        // With no custom file the bundled icon (src/qml/icons/start-icon*.png) is used.
        // ===============================================================
        Item {
            id: startBtn
            width: Theme.touchTarget * 1.5
            height: navBar.height
            opacity: startTap.pressed ? 0.45 : 1

            readonly property real iconSize: navBar.glyph * 1.35
            readonly property string configDir:
                ShellSettings.settingsPath.replace(/[^\/]*$/, "")

            // A user icon in the config folder wins (ShellSettings resolves it
            // once; QML no longer probes two missing files on every start).
            Image {
                id: customIcon
                anchors.centerIn: parent
                width: startBtn.iconSize; height: width
                source: ShellSettings.customStartIcon
                sourceSize: Qt.size(width * 2, height * 2)
                fillMode: Image.PreserveAspectFit
                smooth: true
                cache: false
                visible: ShellSettings.customStartIcon.toString().length > 0
            }

            // Built-in icon: a rounded rectangle, twice the old icon size,
            // holding a 2 x 2 grid of live-tile squares (accent colour, then
            // white, then translucent). Drawn in code, so it is sharp at any
            // size and follows the theme. A custom icon above still wins.
            Rectangle {
                id: defaultIcon
                anchors.centerIn: parent
                width: Math.min(Math.round(startBtn.iconSize * 2.6), startBtn.width - 8)
                height: Math.min(startBtn.iconSize * 2, navBar.height - 8)
                radius: Theme.radiusMedium
                color: Theme.surface
                visible: !customIcon.visible

                // 3 columns x 2 rows of live-tile squares
                readonly property int cols: 3
                readonly property int rows: 2
                readonly property real gap: Math.max(2, Math.round(height * 0.07))
                readonly property real cellW: (width - (cols + 1) * gap) / cols
                readonly property real cellH: (height - (rows + 1) * gap) / rows
                readonly property var cellColors: [
                    Theme.accent, Theme.dark ? "#ffffff" : "#000000", Theme.accent,
                    Theme.dark ? "#ffffff" : "#000000", Theme.accent, Theme.dark ? "#ffffff" : "#000000"
                ]
                readonly property var cellOpacity: [1.0, 1.0, 0.55, 0.45, 1.0, 0.8]

                Repeater {
                    model: defaultIcon.cols * defaultIcon.rows
                    Rectangle {
                        readonly property int col: index % defaultIcon.cols
                        readonly property int row: Math.floor(index / defaultIcon.cols)
                        x: defaultIcon.gap + col * (defaultIcon.cellW + defaultIcon.gap)
                        y: defaultIcon.gap + row * (defaultIcon.cellH + defaultIcon.gap)
                        width: defaultIcon.cellW; height: defaultIcon.cellH
                        radius: Theme.squareCorners ? 0 : Math.max(1, Math.round(Math.min(width, height) * 0.16))
                        color: defaultIcon.cellColors[index]
                        opacity: defaultIcon.cellOpacity[index]
                    }
                }
            }
            TapHandler { id: startTap; onTapped: navBar.startButtonClicked() }
        }

        // ---------------- Search: magnifier
        Item {
            width: Theme.touchTarget * 1.5
            height: navBar.height
            opacity: searchTap.pressed ? 0.45 : 1
            Canvas {
                anchors.centerIn: parent
                width: navBar.glyph; height: navBar.glyph
                renderTarget: Canvas.Image
                property color ink: Theme.text
                onInkChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d")
                    c.reset()
                    c.strokeStyle = ink
                    c.lineWidth = 2
                    c.beginPath()
                    c.arc(width * 0.60, height * 0.40, width * 0.27, 0, Math.PI * 2)
                    c.moveTo(width * 0.41, height * 0.59)
                    c.lineTo(width * 0.10, height * 0.90)
                    c.stroke()
                }
            }
            TapHandler { id: searchTap; onTapped: navBar.searchButtonClicked() }
        }
    }

    // ---------------- keyboard toggle (right edge)
    Item {
        anchors.right: parent.right
        width: Theme.touchTarget * 1.1
        height: navBar.height
        opacity: kbTap.pressed ? 0.45 : 1
        Text {
            anchors.centerIn: parent
            text: "⌨"
            color: navBar.keyboardActive ? Theme.accent : Theme.text
            font.family: "DejaVu Sans"
            font.pixelSize: Math.round(navBar.glyph * 0.95)
        }
        TapHandler { id: kbTap; onTapped: navBar.keyboardButtonClicked() }
    }
}
