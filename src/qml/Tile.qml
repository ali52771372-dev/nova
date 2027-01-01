// Tile.qml - one live tile, Caspian style.
//
// * flat accent rectangle, white glyph centred, small name bottom-left
// * press feedback: the tile tilts away from the finger (3D) and shrinks
// * entrance: tiles swing in one after another when Start appears
// * live face: flips to real clock, calendar, battery, network or memory data
//
// Sizes are set by the caller (widthUnits x heightUnits from the model).
import QtQuick
import QtQuick.Controls
import caspian.shell

Item {
    id: tileRoot

    property color accentColor: "#0078d7"
    property string appId: ""
    property string tileName: ""
    property string tileIcon: ""
    property int tileType: 1          // TileModel.TileType
    // Apps inside a folder tile: [{appId, name, icon, accent}]
    property var folderApps: []
    readonly property bool isFolder: tileType === TileModel.Folder
    property bool dragging: false
    property bool showLive: false
    property string liveText: ""
    property string liveSub: ""
    property string liveHeading: ""
    property var liveInfo: ({})
    // Per-tile monochrome opt-in. Default false: the tile shows the app's
    // REAL full-color icon (PNG/SVG) with original colors and transparency
    // preserved — Caspian tiles are colored brand glyphs on an accent
    // background, NOT white silhouettes. Only set true for tiles that
    // intentionally use a monochrome glyph (system tiles drawn by us).
    // CASPIAN's own icons are coloured squares with a white glyph; on a coloured
    // tile the glyph alone is the Caspian look (and it recolours with the theme).
    property bool monoIcon: String(tileIcon).indexOf("caspian-") === 0

    // App-provided live face (app.json "live"): the app's own QML.
    property string liveFile: ""
    // Built-in system tiles keep their data from LiveTiles (a small C++
    // service reading procfs/sysfs). Every other tile is static unless the
    // app supplies a live face. Only medium and wide tiles flip.
    readonly property bool liveCapable: tileType !== 0
        && (liveFile !== "" || (liveInfo && liveInfo.kind !== undefined && liveInfo.kind !== ""))

    function refreshLiveData() {
        liveInfo = LiveTiles.tileInfo(tileRoot.appId, tileRoot.tileName)
        if (liveInfo && liveInfo.kind !== undefined) {
            liveText = liveInfo.value || ""
            liveSub = liveInfo.subtitle || ""
            liveHeading = liveInfo.heading || ""
        }
    }

    Component.onCompleted: refreshLiveData()
    onAppIdChanged: refreshLiveData()
    onTileNameChanged: refreshLiveData()

    Connections {
        target: LiveTiles
        function onDataChanged() { tileRoot.refreshLiveData() }
    }

    // Entrance animation (see TileGrid): bump `entranceSerial` to replay.
    property int entranceSerial: 0
    property int entranceDelay: 0

    property bool editMode: false

    // Widget tiles. widgetKind names a built-in widget ("clock", "calendar",
    // "quickactions", "system", "note", "stopwatch"); widgetFile is the QML
    // file of an app's own widget. Both are empty for ordinary app tiles.
    property string widgetKind: ""
    property string widgetFile: ""
    readonly property bool isWidget: widgetKind !== "" || widgetFile !== ""
    // Ink for labels on this tile: theme text on neutral widget tiles, and
    // black or white on coloured app tiles depending on how light the colour is.
    readonly property real tileLuma: 0.2126 * accentColor.r + 0.7152 * accentColor.g + 0.0722 * accentColor.b
    readonly property color inkOnTile: isWidget ? Theme.text
                                                 : (tileLuma > 0.6 ? "#000000" : Theme.textOnAccent)
    readonly property string widgetSource: {
        if (widgetFile !== "") return widgetFile.charAt(0) === "/" ? "file://" + widgetFile : widgetFile
        const files = { clock: "ClockWidget", calendar: "CalendarWidget",
                        quickactions: "QuickActionsWidget", system: "SystemWidget",
                        note: "QuickNoteWidget", stopwatch: "StopwatchWidget" }
        return files[widgetKind] ? "widgets/" + files[widgetKind] + ".qml" : ""
    }
    signal widgetAction(string action)

    signal liveClicked()
    signal editRequested()
    signal unpinClicked()
    signal resizeClicked()
    signal resizeSelected(int tileSize)
    signal dragPressed()
    signal dragMoved(real dx, real dy)
    signal dragReleased()

    // ---- item-level transforms: press tilt + entrance swing
    property real tiltX: 0          // degrees about the X axis
    property real tiltY: 0          // degrees about the Y axis
    property real pressScale: 1.0
    property real enterAngle: 0     // degrees about the tile's left edge
    property real enterOpacity: 1
    opacity: enterOpacity * (dragging ? 0.85 : 1.0)

    transform: [
        Scale {
            origin.x: tileRoot.width / 2; origin.y: tileRoot.height / 2
            xScale: tileRoot.pressScale; yScale: tileRoot.pressScale
        },
        Rotation {
            origin.x: tileRoot.width / 2; origin.y: tileRoot.height / 2
            axis { x: 1; y: 0; z: 0 }
            angle: tileRoot.tiltX
        },
        Rotation {
            origin.x: tileRoot.width / 2; origin.y: tileRoot.height / 2
            axis { x: 0; y: 1; z: 0 }
            angle: tileRoot.tiltY
        },
        Rotation {
            origin.x: 0; origin.y: tileRoot.height / 2
            axis { x: 0; y: 1; z: 0 }
            angle: tileRoot.enterAngle
        }
    ]

    Behavior on tiltX { NumberAnimation { duration: 90 } }
    Behavior on tiltY { NumberAnimation { duration: 90 } }
    Behavior on pressScale { NumberAnimation { duration: 90 } }

    onEntranceSerialChanged: { if (entranceSerial > 0) enterAnim.restart() }
    SequentialAnimation {
        id: enterAnim
        ScriptAction { script: { tileRoot.enterAngle = -80; tileRoot.enterOpacity = 0 } }
        PauseAnimation { duration: tileRoot.entranceDelay }
        ParallelAnimation {
            NumberAnimation { target: tileRoot; property: "enterAngle"
                              to: 0; duration: 320; easing.type: Easing.OutCubic }
            NumberAnimation { target: tileRoot; property: "enterOpacity"
                              to: 1; duration: 200 }
        }
    }

    // ---- body
    Rectangle {
        id: body
        anchors.fill: parent
        radius: Theme.radiusMedium
        // widgets stay opaque so their text is readable over any wallpaper
        readonly property real tileAlpha: !tileRoot.isWidget && ShellSettings.hasWallpaper && ShellSettings.transparentTiles ? 0.80 : 1.0
        color: tileRoot.isWidget
               ? Qt.alpha(tileRoot.dragging ? Theme.surfaceHover : Theme.surface, tileAlpha)
               : Qt.alpha(tileRoot.dragging ? Qt.lighter(tileRoot.accentColor, 1.2)
               : tileRoot.showLive ? Qt.darker(tileRoot.accentColor, 1.25)
                                   : tileRoot.accentColor, tileAlpha)

        transform: Rotation {
            id: flipRotation
            origin.x: body.width / 2
            origin.y: body.height / 2
            axis { x: 0; y: 1; z: 0 }
            angle: 0
        }

        // ---- front face
        Item {
            id: frontFace
            anchors.fill: parent
            visible: !tileRoot.showLive

            AppIcon {
                id: glyph
                visible: !tileRoot.isWidget && !tileRoot.isFolder
                anchors.horizontalCenter: parent.horizontalCenter
                readonly property real labelHeight: Theme.fontSmall * 2.2
                y: tileRoot.tileType === 0
                   ? (parent.height - height) / 2
                   : (parent.height - labelHeight - height) / 2 + labelHeight * 0.15
                width: Math.min(parent.width, parent.height) * (tileRoot.tileType === 0 ? 0.55 : 0.5)
                height: width
                iconName: tileRoot.tileIcon
                fallbackText: tileRoot.tileName
                mono: tileRoot.monoIcon
            }

            // Folder preview: a 3x3 grid of the first apps inside it
            Grid {
                id: folderPreview
                visible: tileRoot.isFolder
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: parent.width * 0.1
                columns: 3
                spacing: Math.max(2, parent.width * 0.03)
                readonly property real cell: (parent.width * 0.8 - spacing * 2) / 3
                Repeater {
                    model: Math.min(9, tileRoot.folderApps.length)
                    Rectangle {
                        required property int index
                        readonly property var app: tileRoot.folderApps[index]
                        readonly property color c: app.accent
                        width: folderPreview.cell; height: folderPreview.cell
                        radius: Theme.radiusSmall
                        color: Qt.alpha(c, 1.0)
                        border.width: 1
                        border.color: Qt.alpha("#ffffff", 0.45)
                        Text {
                            anchors.centerIn: parent
                            text: parent.app.name.length > 0 ? parent.app.name.charAt(0).toUpperCase() : "?"
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.max(8, parent.width * 0.45)
                            color: (0.2126 * parent.c.r + 0.7152 * parent.c.g + 0.0722 * parent.c.b) > 0.6
                                   ? "#000000" : "#ffffff"
                        }
                    }
                }
            }

            Text {
                visible: tileRoot.tileType !== 0 && !tileRoot.isWidget
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.leftMargin: 8
                anchors.bottomMargin: 6
                width: parent.width - 16
                text: tileRoot.tileName
                color: tileRoot.inkOnTile
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }

            // A widget: built-in, or the QML file an app declared in app.json.
            Loader {
                id: widgetLoader
                anchors.fill: parent
                active: tileRoot.isWidget && tileRoot.tileType !== 0
                source: tileRoot.widgetSource
                asynchronous: true
                Connections {
                    target: widgetLoader.item
                    ignoreUnknownSignals: true
                    function onActionRequested(action) { tileRoot.widgetAction(action) }
                }
            }
            // An app widget that fails to load must not break Start.
            Text {
                visible: widgetLoader.status === Loader.Error
                anchors.centerIn: parent
                width: parent.width - 16
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr("Widget unavailable")
                color: tileRoot.inkOnTile; opacity: 0.7
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }
        }

        // ---- back face, system tiles: time, battery, memory and so on
        Column {
            anchors.centerIn: parent
            visible: tileRoot.showLive && tileRoot.liveFile === ""
            spacing: 0
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: tileRoot.liveHeading
                color: Qt.alpha(tileRoot.inkOnTile, 0.82)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: tileRoot.liveText
                color: tileRoot.inkOnTile
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Math.min(Theme.fontLarge * 1.3, tileRoot.width * 0.28)
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                width: tileRoot.width - 12
                horizontalAlignment: Text.AlignHCenter
                text: tileRoot.liveSub
                color: Qt.alpha(tileRoot.inkOnTile, 0.85)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                elide: Text.ElideRight
            }
        }

        // ---- back face, app tiles: the app's own live QML (app.json "live")
        Loader {
            id: liveLoader
            anchors.fill: parent
            anchors.margins: Math.round(Theme.unit * 0.08)
            visible: tileRoot.showLive
            active: tileRoot.showLive && tileRoot.liveFile !== ""
            source: tileRoot.liveFile !== ""
                    ? (tileRoot.liveFile.charAt(0) === "/" ? "file://" + tileRoot.liveFile : tileRoot.liveFile)
                    : ""
            onStatusChanged: if (status === Loader.Error) tileRoot.liveFile = ""
        }
    }

    Timer {
        // The live face only needs to change when the data does; on a 2 GB
        // device the flip every 8.5 s is pure wake-ups. 15 s looks the same.
        interval: Theme.lowRam ? 15000 : 8500
        running: tileRoot.liveCapable && !tileRoot.dragging && !tileRoot.editMode
                 && tileRoot.visible && tileRoot.width > 0
        repeat: true
        onTriggered: flip.restart()
    }

    SequentialAnimation {
        id: flip
        // Scaled by Theme.animationScale so weak GPUs can reduce/kill the flip.
        NumberAnimation {
            target: flipRotation; property: "angle"
            from: 0; to: 90; duration: Math.round(160 * Theme.animationScale); easing.type: Easing.InQuad
        }
        ScriptAction {
            script: {
                tileRoot.refreshLiveData()
                tileRoot.showLive = !tileRoot.showLive
            }
        }
        NumberAnimation {
            target: flipRotation; property: "angle"
            from: -90; to: 0; duration: Math.round(160 * Theme.animationScale); easing.type: Easing.OutQuad
        }
    }

    // ---- input
    MouseArea {
        id: area
        anchors.fill: parent
        pressAndHoldInterval: 350
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        preventStealing: tileRoot.dragging

        property point pressScene: Qt.point(0, 0)

        function tiltFrom(mx, my) {
            // press near the right edge -> right edge dips away, etc.
            const nx = Math.max(-1, Math.min(1, (mx - width / 2) / (width / 2)))
            const ny = Math.max(-1, Math.min(1, (my - height / 2) / (height / 2)))
            tileRoot.tiltY = nx * 10
            tileRoot.tiltX = -ny * 10
            tileRoot.pressScale = 0.96
        }
        function untilt() {
            tileRoot.tiltX = 0
            tileRoot.tiltY = 0
            tileRoot.pressScale = 1.0
        }

        onPressed: (mouse) => {
            if (mouse.button === Qt.RightButton) {   // mouse: right-click = edit mode
                tileRoot.editRequested()
                return
            }
            pressScene = mapToItem(null, mouse.x, mouse.y)
            tiltFrom(mouse.x, mouse.y)
        }
        onPressAndHold: {
            untilt()
            tileRoot.editRequested()
            tileRoot.dragging = true
            tileRoot.dragPressed()
        }
        onPositionChanged: (mouse) => {
            if (!tileRoot.dragging)
                return
            const p = mapToItem(null, mouse.x, mouse.y)
            tileRoot.dragMoved(p.x - pressScene.x, p.y - pressScene.y)
        }
        onReleased: {
            untilt()
            if (tileRoot.dragging) {
                tileRoot.dragging = false
                tileRoot.dragReleased()
            }
        }
        onCanceled: {
            untilt()
            if (tileRoot.dragging) {
                tileRoot.dragging = false
                tileRoot.dragReleased()
            }
        }
        onClicked: (mouse) => { if (mouse.button === Qt.LeftButton) tileRoot.liveClicked() }
    }

    // ---- edit-mode buttons
    Rectangle {                       // unpin
        visible: tileRoot.editMode && !tileRoot.dragging
        width: Theme.touchTarget * 0.7
        height: width
        radius: width / 2
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 4
        color: Theme.dark ? "#202020" : "#ffffff"
        border.color: Theme.text
        border.width: 1
        z: 10
        Text {
            anchors.centerIn: parent
            text: "✕"
            color: tileRoot.inkOnTile
            font.pixelSize: Theme.fontSmall
        }
        MouseArea {
            anchors.fill: parent
            anchors.margins: -6
            onClicked: tileRoot.unpinClicked()
        }
    }

    // ---- resize arrow (edit mode) ------------------------------------
    // A small arrow on the LEFT edge of the tile. One tap changes the size
    // by one step: Small -> Medium -> Wide, then back down Wide -> Medium ->
    // Small. The arrow points right while the next tap makes the tile
    // bigger and flips to point left while the next tap makes it smaller.
    property bool growing: tileType < 2
    onTileTypeChanged: {
        if (tileType >= 2) growing = false
        else if (tileType <= 0) growing = true
    }
    readonly property int nextTileType: tileType <= 0 ? 1
                                      : tileType >= 2 ? 1
                                      : (growing ? 2 : 0)

    Item {
        id: resizeArrow
        visible: tileRoot.editMode && !tileRoot.dragging
        z: 10
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(Theme.touchTarget * 0.62, tileRoot.width * 0.32)
        height: Math.min(Theme.touchTarget * 1.0, tileRoot.height * 0.6)
        clip: true                    // only the right half of the pill shows

        Rectangle {                   // (Qt 6.4 has no per-corner radius)
            x: -parent.width
            width: parent.width * 2
            height: parent.height
            radius: parent.width
            color: arrowTap.pressed ? Qt.alpha(Theme.text, 0.35)
                                    : (Theme.dark ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(1, 1, 1, 0.75))
            border.color: Qt.alpha(Theme.text, 0.85)
            border.width: 1
            Behavior on color { ColorAnimation { duration: 90 } }
        }

        Canvas {
            id: arrowGlyph
            anchors.centerIn: parent
            width: Math.round(parent.width * 0.5)
            height: width
            rotation: tileRoot.growing ? 0 : 180
            Behavior on rotation { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            onWidthChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.strokeStyle = Theme.dark ? "#ffffff" : "#000000"
                c.lineWidth = 2
                c.lineCap = "round"
                c.lineJoin = "round"
                c.beginPath()
                c.moveTo(width * 0.30, height * 0.12)
                c.lineTo(width * 0.78, height * 0.50)
                c.lineTo(width * 0.30, height * 0.88)
                c.stroke()
            }
        }

        MouseArea {
            id: arrowTap
            anchors.fill: parent
            anchors.margins: -8
            onClicked: tileRoot.resizeSelected(tileRoot.nextTileType)
        }
    }
}
