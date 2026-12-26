// WidgetPanel.qml - the right half of the Start screen in desktop / tablet
// layout. A scrollable stack of small "widgets": clock + date, system load
// (CPU / RAM / disk / battery), month calendar, quick actions, calculator,
// quick note and stopwatch.
//
// It is only instantiated by StartMenu while the wide layout is active
// (Loader), so phones never pay for it. Data comes from the C++
// LiveTileService ("LiveTiles" context property).
import QtQuick
import QtQuick.Controls
import caspian.shell

Item {
    id: panel

    signal settingsRequested()
    signal lockRequested()
    signal networkRequested()
    signal phoneRequested()

    property real topPadding: 0
    property real bottomPadding: 0

    // two columns of widgets when there is room, one otherwise
    readonly property real gap: Theme.largeSpacing
    readonly property bool twoColumns: width >= Theme.touchTarget * 14
    readonly property real cardWidth: twoColumns ? Math.floor((flick.width - gap * 3) / 2)
                                                 : flick.width - gap * 2

    // translucent cards when a wallpaper is set, like the transparent tiles
    readonly property color cardColor: Qt.alpha(Theme.panel,
        ShellSettings.hasWallpaper && ShellSettings.transparentTiles ? 0.72 : 1.0)

    // thin separator against the tile half
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Qt.alpha(Theme.border, 0.6)
    }

    // ------------------------------------------------------------ shared bits
    component Card: Rectangle {
        id: card
        property string title: ""
        default property alias content: body.data
        width: panel.cardWidth
        height: body.y + body.childrenRect.height + Theme.largeSpacing
        color: panel.cardColor

        Text {
            id: cardTitle
            visible: card.title !== ""
            x: Theme.largeSpacing
            y: Theme.largeSpacing * 0.8
            text: card.title
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.capitalization: Font.AllUppercase
            font.letterSpacing: 1
        }
        Item {
            id: body
            x: Theme.largeSpacing
            y: (card.title !== "" ? cardTitle.y + cardTitle.height : Theme.largeSpacing * 0.8)
               + Theme.smallSpacing
            width: card.width - Theme.largeSpacing * 2
        }
    }

    // flat key / button
    component Key: Rectangle {
        id: key
        property string label: ""
        property color fill: Theme.tileOff
        property color ink: Theme.text
        property real fontPx: Theme.fontMedium
        signal clicked()
        implicitHeight: Math.round(Theme.touchTarget * 0.95)
        color: keyTap.pressed ? Theme.accent : fill
        Text {
            anchors.centerIn: parent
            width: parent.width - 4
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: key.label
            color: keyTap.pressed ? "#ffffff" : key.ink
            font.family: Theme.fontFamily
            font.pixelSize: key.fontPx
        }
        TapHandler { id: keyTap; onTapped: key.clicked() }
    }

    // labelled progress bar
    component Meter: Item {
        id: meter
        property string label: ""
        property string detail: ""
        property int pct: 0
        width: parent ? parent.width : 100
        height: Theme.fontSmall * 2.6
        Text {
            text: meter.label
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
        Text {
            anchors.right: parent.right
            width: parent.width * 0.7
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideLeft
            text: meter.detail
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: Math.max(6, Theme.fontSmall * 0.55)
            color: Theme.tileOff
            Rectangle {
                width: parent.width * Math.max(0, Math.min(100, meter.pct)) / 100
                height: parent.height
                color: meter.pct > 90 ? "#e51400" : Theme.accent
                Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
            }
        }
    }

    // ------------------------------------------------------------ content
    Flickable {
        id: flick
        anchors.fill: parent
        anchors.topMargin: panel.topPadding
        anchors.bottomMargin: panel.bottomPadding
        contentWidth: width
        contentHeight: layout.height + panel.gap * 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        // a note field must not fight the flick for the touch
        interactive: contentHeight > height

        Grid {
            id: layout
            x: panel.gap
            y: panel.gap
            columns: panel.twoColumns ? 2 : 1
            spacing: panel.gap
            // top-aligned columns; with one column they simply stack
            Column {
                spacing: panel.gap
                width: panel.cardWidth

                // ---- clock + date
                Card {
                    id: clockCard
                    property date now: new Date()
                    Timer {
                        interval: 1000; repeat: true; running: panel.visible
                        onTriggered: clockCard.now = new Date()
                    }
                    Column {
                        width: parent.width
                        Text {
                            text: Qt.formatTime(clockCard.now, "HH:mm")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.weight: Font.Light
                            font.pixelSize: Math.round(Theme.fontHuge * 1.15)
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: Qt.locale().toString(clockCard.now, "dddd, d MMMM yyyy")
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontMedium
                        }
                    }
                }

                // ---- month calendar
                Card {
                    id: calCard
                    title: qsTr("Calendar")
                    property date shown: new Date(new Date().getFullYear(), new Date().getMonth(), 1)
                    readonly property int firstDow: Qt.locale().firstDayOfWeek % 7   // 0 = Sunday
                    readonly property int offset: (shown.getDay() - firstDow + 7) % 7
                    readonly property int daysInMonth: new Date(shown.getFullYear(), shown.getMonth() + 1, 0).getDate()
                    function shift(n) { shown = new Date(shown.getFullYear(), shown.getMonth() + n, 1) }

                    Column {
                        width: parent.width
                        spacing: Theme.smallSpacing
                        Item {
                            width: parent.width
                            height: Theme.touchTarget * 0.8
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: Qt.locale().toString(calCard.shown, "MMMM yyyy")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontMedium
                            }
                            Row {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 4
                                Key { width: Theme.touchTarget * 0.8; height: Theme.touchTarget * 0.8; label: "‹"; onClicked: calCard.shift(-1) }
                                Key { width: Theme.touchTarget * 0.8; height: Theme.touchTarget * 0.8; label: "›"; onClicked: calCard.shift(1) }
                            }
                        }
                        Grid {
                            id: dayGrid
                            width: parent.width
                            columns: 7
                            readonly property real cell: width / 7
                            Repeater {
                                model: 7
                                Text {
                                    width: dayGrid.cell; height: Theme.fontSmall * 1.8
                                    horizontalAlignment: Text.AlignHCenter
                                    text: Qt.locale().dayName((calCard.firstDow + index) % 7, Locale.ShortFormat).substring(0, 2)
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSmall
                                }
                            }
                            Repeater {
                                model: 42
                                Item {
                                    readonly property int day: index - calCard.offset + 1
                                    readonly property bool valid: day >= 1 && day <= calCard.daysInMonth
                                    readonly property bool today: valid
                                        && calCard.shown.getFullYear() === clockCard.now.getFullYear()
                                        && calCard.shown.getMonth() === clockCard.now.getMonth()
                                        && day === clockCard.now.getDate()
                                    width: dayGrid.cell
                                    height: Math.round(Theme.fontMedium * 1.9)
                                    visible: index < 35 || calCard.offset + calCard.daysInMonth > 35
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: Math.min(parent.width, parent.height) - 2
                                        height: width
                                        radius: width / 2
                                        color: Theme.accent
                                        visible: parent.today
                                    }
                                    Text {
                                        anchors.centerIn: parent
                                        text: parent.valid ? parent.day : ""
                                        color: parent.today ? "#ffffff" : Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall * 1.1
                                    }
                                }
                            }
                        }
                    }
                }

                // ---- quick actions
                Card {
                    title: qsTr("Quick actions")
                    Grid {
                        width: parent.width
                        columns: 2
                        spacing: 4
                        readonly property real w: (width - spacing) / 2
                        Key { width: parent.w; label: qsTr("Settings"); onClicked: panel.settingsRequested() }
                        Key { width: parent.w; label: qsTr("Wi-Fi"); onClicked: panel.networkRequested() }
                        Key { width: parent.w; label: qsTr("Phone"); onClicked: panel.phoneRequested() }
                        Key { width: parent.w; label: qsTr("Lock"); onClicked: panel.lockRequested() }
                    }
                }
            }

            Column {
                spacing: panel.gap
                width: panel.cardWidth

                // ---- system load
                Card {
                    title: qsTr("System")
                    Column {
                        width: parent.width
                        spacing: Theme.smallSpacing
                        Meter { label: qsTr("CPU"); pct: LiveTiles.cpuPercent; detail: LiveTiles.cpuPercent + " %" }
                        Meter { label: qsTr("Memory"); pct: LiveTiles.memPercent; detail: LiveTiles.memPercent + " %   " + LiveTiles.memText }
                        Meter { label: qsTr("Storage"); pct: LiveTiles.diskPercent; detail: LiveTiles.diskPercent + " %   " + LiveTiles.diskText }
                        Meter {
                            visible: LiveTiles.batteryAvailable
                            label: qsTr("Battery"); pct: LiveTiles.batteryPercent; detail: LiveTiles.batteryPercent + " %"
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: qsTr("Up %1").arg(LiveTiles.uptimeText)
                                  + (LiveTiles.temperatureText !== "" ? "   ·   " + LiveTiles.temperatureText : "")
                                  + (LiveTiles.networkText !== "" ? "   ·   " + LiveTiles.networkText : "")
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                }

                // ---- calculator
                Card {
                    id: calc
                    title: qsTr("Calculator")
                    property string cur: "0"
                    property real acc: 0
                    property string op: ""
                    property bool fresh: true
                    property string expr: ""

                    function fmt(x) { return isFinite(x) ? String(parseFloat(x.toPrecision(12))) : "Error" }
                    function compute() {
                        const b = parseFloat(cur)
                        if (op === "+") return acc + b
                        if (op === "−") return acc - b
                        if (op === "×") return acc * b
                        if (op === "÷") return b === 0 ? NaN : acc / b
                        return b
                    }
                    function press(k) {
                        if (k >= "0" && k <= "9" && k.length === 1) {
                            if (fresh || cur === "Error") { cur = k; fresh = false }
                            else if (cur.length < 14) cur = (cur === "0") ? k : cur + k
                        } else if (k === ".") {
                            if (fresh || cur === "Error") { cur = "0."; fresh = false }
                            else if (cur.indexOf(".") < 0) cur += "."
                        } else if (k === "C") {
                            cur = "0"; acc = 0; op = ""; expr = ""; fresh = true
                        } else if (k === "⌫") {
                            if (!fresh && cur !== "Error")
                                cur = cur.length > 1 && !(cur.length === 2 && cur[0] === "-") ? cur.slice(0, -1) : "0"
                        } else if (k === "±") {
                            if (cur !== "0" && cur !== "Error") cur = cur[0] === "-" ? cur.slice(1) : "-" + cur
                        } else if (k === "%") {
                            if (cur !== "Error") cur = fmt(parseFloat(cur) / 100)
                        } else if (k === "=") {
                            if (op === "" || cur === "Error") return
                            cur = fmt(compute()); op = ""; expr = ""; fresh = true
                        } else {                      // + − × ÷
                            if (cur === "Error") return
                            if (op !== "" && !fresh) { acc = compute(); cur = fmt(acc) } else acc = parseFloat(cur)
                            op = k; fresh = true; expr = fmt(acc) + " " + k
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: 4
                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignRight
                            text: calc.expr === "" ? " " : calc.expr
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                        }
                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignRight
                            fontSizeMode: Text.HorizontalFit
                            minimumPixelSize: Theme.fontMedium
                            text: calc.cur
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.weight: Font.Light
                            font.pixelSize: Theme.fontLarge * 1.3
                        }
                        Grid {
                            id: calcPad
                            width: parent.width
                            columns: 4
                            spacing: 3
                            readonly property real cw: (width - spacing * 3) / 4
                            Repeater {
                                model: ["C","⌫","%","÷","7","8","9","×","4","5","6","−","1","2","3","+","±","0",".","="]
                                Key {
                                    width: calcPad.cw
                                    label: modelData
                                    fill: modelData === "=" ? Theme.accent : Theme.tileOff
                                    ink: modelData === "=" ? "#ffffff" : Theme.text
                                    onClicked: calc.press(modelData)
                                }
                            }
                        }
                    }
                }

                // ---- quick note
                Card {
                    title: qsTr("Quick note")
                    Rectangle {
                        width: parent.width
                        height: Math.round(Theme.touchTarget * 2.6)
                        color: Theme.tileOff
                        clip: true
                        Text {
                            visible: noteEdit.text === "" && !noteEdit.activeFocus
                            x: Theme.smallSpacing * 1.5; y: Theme.smallSpacing * 1.5
                            text: qsTr("Tap to write a note…")
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall * 1.1
                        }
                        Flickable {
                            id: noteFlick
                            anchors.fill: parent
                            anchors.margins: Theme.smallSpacing * 1.5
                            contentWidth: width
                            contentHeight: noteEdit.implicitHeight
                            clip: true
                            TextEdit {
                                id: noteEdit
                                width: noteFlick.width
                                height: Math.max(implicitHeight, noteFlick.height)
                                wrapMode: TextEdit.Wrap
                                color: Theme.text
                                selectionColor: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSmall * 1.1
                                property bool loaded: false
                                Component.onCompleted: { text = LiveTiles.loadQuickNote(); loaded = true }
                                onTextChanged: if (loaded) noteSave.restart()
                                onActiveFocusChanged: if (!activeFocus && loaded) LiveTiles.saveQuickNote(text)
                                // keep the caret visible while typing
                                onCursorRectangleChanged: {
                                    if (cursorRectangle.y < noteFlick.contentY)
                                        noteFlick.contentY = cursorRectangle.y
                                    else if (cursorRectangle.y + cursorRectangle.height > noteFlick.contentY + noteFlick.height)
                                        noteFlick.contentY = cursorRectangle.y + cursorRectangle.height - noteFlick.height
                                }
                            }
                        }
                        Timer { id: noteSave; interval: 800; onTriggered: LiveTiles.saveQuickNote(noteEdit.text) }
                    }
                }

                // ---- stopwatch
                Card {
                    id: sw
                    title: qsTr("Stopwatch")
                    property bool running: false
                    property double startedAt: 0
                    property double base: 0
                    property double nowMs: 0
                    readonly property double elapsed: base + (running ? nowMs - startedAt : 0)
                    function two(n) { return (n < 10 ? "0" : "") + n }
                    function fmt(ms) {
                        const t = Math.floor(ms / 100), ds = t % 10, s = Math.floor(t / 10) % 60, m = Math.floor(t / 600)
                        return two(m) + ":" + two(s) + "." + ds
                    }
                    Timer {
                        interval: 100; repeat: true; running: sw.running && panel.visible
                        onTriggered: sw.nowMs = Date.now()
                    }
                    Column {
                        width: parent.width
                        spacing: Theme.smallSpacing
                        Text {
                            text: sw.fmt(sw.elapsed)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.weight: Font.Light
                            font.pixelSize: Theme.fontLarge * 1.4
                        }
                        Row {
                            spacing: 4
                            readonly property real w: (parent.width - spacing) / 2
                            Key {
                                width: parent.w
                                label: sw.running ? qsTr("Pause") : qsTr("Start")
                                fill: Theme.accent; ink: "#ffffff"
                                onClicked: {
                                    if (sw.running) { sw.base += Date.now() - sw.startedAt; sw.running = false }
                                    else { sw.startedAt = Date.now(); sw.nowMs = sw.startedAt; sw.running = true }
                                }
                            }
                            Key {
                                width: parent.w
                                label: qsTr("Reset")
                                onClicked: { sw.running = false; sw.base = 0 }
                            }
                        }
                    }
                }
            }
        }
    }
}
