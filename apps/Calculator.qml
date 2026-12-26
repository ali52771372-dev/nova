// Calculator.qml - caspian-apps calculator: 4-function, percent, sign, history,
// physical keyboard support. The maths is the same code the shell shipped
// before; what changed in 2.0 is that the result is never lost (history strip)
// and a hardware keyboard works (a docked phone or a tablet).
import QtQuick

AppBase {
    id: app
    heading: "UTILITIES"
    subtitle: "calculator"
    maxContent: u * 26

    property string cur: "0"
    property real acc: 0
    property string op: ""
    property bool fresh: true
    property string expr: ""
    property var history: []          // [{expr, value}], newest first
    property bool showHistory: false

    function fmt(x) { return isFinite(x) ? String(parseFloat(x.toPrecision(12))) : "Error" }
    function digit(d) {
        if (fresh || cur === "Error") { cur = d; fresh = false }
        else if (cur.length < 14) cur = (cur === "0") ? d : cur + d
    }
    function dot() {
        if (fresh || cur === "Error") { cur = "0."; fresh = false }
        else if (cur.indexOf(".") < 0) cur += "."
    }
    function compute() {
        const b = parseFloat(cur)
        if (op === "+") return acc + b
        if (op === "−") return acc - b
        if (op === "×") return acc * b
        if (op === "÷") return b === 0 ? NaN : acc / b
        return b
    }
    function setOp(o) {
        if (cur === "Error") return
        if (op !== "" && !fresh) { acc = compute(); cur = fmt(acc) } else acc = parseFloat(cur)
        op = o; fresh = true; expr = fmt(acc) + " " + o
    }
    function equals() {
        if (op === "" || cur === "Error") return
        const line = fmt(acc) + " " + op + " " + cur
        const value = fmt(compute())
        cur = value; op = ""; expr = ""; fresh = true
        if (value !== "Error") {
            const h = history.slice()
            h.unshift({ expr: line, value: value })
            history = h.slice(0, 20)
        }
    }
    function clearAll() { cur = "0"; acc = 0; op = ""; expr = ""; fresh = true }
    function back() {
        if (fresh || cur === "Error") return
        cur = cur.length > 1 && !(cur.length === 2 && cur[0] === "-") ? cur.slice(0, -1) : "0"
    }
    function sign() { if (cur !== "0" && cur !== "Error") cur = cur[0] === "-" ? cur.slice(1) : "-" + cur }
    function percent() { if (cur !== "Error") cur = fmt(parseFloat(cur) / 100) }
    function reuse(value) { cur = value; fresh = false; showHistory = false }

    function press(k) {
        if (k.length === 1 && k >= "0" && k <= "9") digit(k)
        else if (k === ".") dot()
        else if (k === "C") clearAll()
        else if (k === "⌫") back()
        else if (k === "±") sign()
        else if (k === "%") percent()
        else if (k === "=") equals()
        else setOp(k)
    }

    // ---- hardware keyboard
    FocusScope {
        anchors.fill: parent
        focus: true
        Keys.onPressed: (event) => {
            const k = event.text
            if (k.length === 1 && k >= "0" && k <= "9") { app.press(k); event.accepted = true }
            else if (k === "." || k === ",") { app.press("."); event.accepted = true }
            else if (k === "+") { app.press("+"); event.accepted = true }
            else if (k === "-") { app.press("−"); event.accepted = true }
            else if (k === "*" || k === "x") { app.press("×"); event.accepted = true }
            else if (k === "/") { app.press("÷"); event.accepted = true }
            else if (k === "%") { app.press("%"); event.accepted = true }
            else if (k === "=" || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                app.press("="); event.accepted = true
            } else if (event.key === Qt.Key_Backspace) { app.press("⌫"); event.accepted = true }
            else if (event.key === Qt.Key_Escape) { app.clearAll(); event.accepted = true }
        }
        Component.onCompleted: forceActiveFocus()
    }

    // ---- previous results
    ListView {
        id: log
        visible: app.showHistory
        anchors.fill: parent
        clip: true
        model: app.history
        delegate: Rectangle {
            width: ListView.view.width
            height: app.u * 2.6
            color: index % 2 === 0 ? app.panel : "transparent"
            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: app.u * 0.4
                Text { text: modelData.expr; color: app.muted; font.pixelSize: app.u * 0.8 }
                Text { text: modelData.value; color: app.fg; font.pixelSize: app.u * 1.05 }
            }
            MouseArea { anchors.fill: parent; onClicked: app.reuse(modelData.value) }
        }
        Text {
            anchors.centerIn: parent
            visible: app.history.length === 0
            text: qsTr("No calculations yet")
            color: app.muted
            font.pixelSize: app.u * 0.9
        }
    }

    Text {
        id: exprText
        visible: !app.showHistory
        x: app.u; width: parent.width - app.u * 2
        horizontalAlignment: Text.AlignRight
        text: app.expr
        color: app.muted
        font.pixelSize: app.u * 0.9
    }
    Text {
        id: shown
        visible: !app.showHistory
        anchors.top: exprText.bottom
        x: app.u; width: parent.width - app.u * 2
        horizontalAlignment: Text.AlignRight
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: app.u
        text: app.cur
        color: app.fg
        font.pixelSize: app.u * 2.6
        font.weight: Font.Light
    }
    // history toggle, top-right of the display area
    Text {
        anchors.right: parent.right
        anchors.rightMargin: app.u
        y: -app.u * 1.2
        text: app.showHistory ? qsTr("Close") : qsTr("History")
        color: app.accent
        font.pixelSize: app.u * 0.8
        MouseArea {
            anchors.fill: parent
            anchors.margins: -app.u * 0.3
            onClicked: app.showHistory = !app.showHistory
        }
    }

    Grid {
        id: pad
        visible: !app.showHistory
        columns: 4
        spacing: 4
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
        readonly property real cw: (parent.width - spacing * 5) / 4
        readonly property real ch: Math.max(app.u * 1.8,
                                            Math.min(cw * 0.8, (parent.height * 0.62 - spacing * 5) / 5))
        Repeater {
            model: ["C", "⌫", "%", "÷", "7", "8", "9", "×", "4", "5", "6", "−",
                    "1", "2", "3", "+", "±", "0", ".", "="]
            CapButton {
                width: pad.cw; height: pad.ch
                label: modelData
                fontSize: app.u * 1.1
                fill: modelData === "=" ? app.accent
                      : ("÷×−+".indexOf(modelData) >= 0 ? app.panel
                      : (modelData >= "0" && modelData <= "9" || modelData === "." ? app.key : app.panel))
                ink: modelData === "=" ? "#ffffff" : app.fg
                onClicked: app.press(modelData)
            }
        }
    }
}
