import QtQuick

AppBase {
    id: app
    backHandler: function () {
        if (thread !== "" || composing) { closeThread(); return true }
        return false
    }
    heading: "MESSAGING"
    maxContent: u * 40
    subtitle: thread === "" ? (composing ? "new" : "messages") : shownName

    property var all: []
    property var threads: []
    property var convo: []
    property string thread: ""
    property bool composing: false
    property bool sending: false
    property string status: ""
    readonly property string shownName: thread === "" ? "" : (Helper.contactName(thread) || thread)

    function stamp(ms) {
        if (!ms) return ""
        const d = new Date(ms), now = new Date()
        const two = function (n) { return (n < 10 ? "0" : "") + n }
        return d.toDateString() === now.toDateString()
            ? two(d.getHours()) + ":" + two(d.getMinutes())
            : d.getFullYear() + "-" + two(d.getMonth() + 1) + "-" + two(d.getDate())
    }
    function newer(a, b) { return a.ts !== b.ts ? a.ts > b.ts : a.id > b.id }
    function rebuild() {
        const g = {}
        for (const m of all) {
            if (!g[m.number]) g[m.number] = { number: m.number, last: m, count: 0 }
            g[m.number].count++
            if (newer(m, g[m.number].last)) g[m.number].last = m
        }
        const arr = Object.keys(g).map(function (k) { return g[k] })
        arr.sort(function (a, b) { return newer(a.last, b.last) ? -1 : 1 })
        threads = arr
        loadConvo()
    }
    function loadConvo() {
        if (thread === "") { convo = []; return }
        const list = all.filter(function (m) { return m.number === thread })
        list.sort(function (a, b) { return newer(a, b) ? 1 : -1 })
        convo = list
    }
    function openThread(n) { thread = n; composing = false; status = ""; loadConvo() }
    function closeThread() { thread = ""; composing = false; convo = [] }

    Connections {
        target: Helper
        function onSmsLoaded(msgs) { app.all = msgs; app.rebuild() }
        function onSmsSent(ok, error) {
            app.sending = false
            if (ok) { compose.text = ""; app.status = ""; Helper.loadSms() }
            else app.status = error
        }
    }
    Timer { interval: 15000; repeat: true; running: true; onTriggered: Helper.loadSms() }
    Component.onCompleted: {
        Helper.loadSms()
        if (StartArg !== "") openThread(StartArg)
    }

    // ---- conversation list
    ListView {
        visible: app.thread === "" && !app.composing
        anchors.fill: parent
        anchors.leftMargin: app.u; anchors.rightMargin: app.u
        anchors.bottomMargin: app.u * 4
        clip: true; spacing: 3
        model: app.threads
        delegate: Rectangle {
            width: ListView.view.width; height: app.u * 3.4
            color: app.panel
            Column {
                anchors.fill: parent; anchors.margins: app.u * 0.6; spacing: 2
                Row {
                    width: parent.width
                    Text {
                        width: parent.width - stampText.width
                        text: Helper.contactName(modelData.number) || modelData.number
                        elide: Text.ElideRight; color: app.fg; font.pixelSize: app.u * 1.0
                    }
                    Text { id: stampText; text: app.stamp(modelData.last.ts); color: app.muted; font.pixelSize: app.u * 0.7 }
                }
                Text {
                    width: parent.width
                    text: (modelData.last.incoming ? "" : "You: ") + modelData.last.text
                    elide: Text.ElideRight; color: app.muted; font.pixelSize: app.u * 0.8
                }
            }
            MouseArea { anchors.fill: parent; onClicked: app.openThread(modelData.number) }
        }
        Text {
            visible: app.threads.length === 0
            anchors.centerIn: parent; width: parent.width - app.u * 2
            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
            text: "No messages. Needs a modem (ModemManager)."
            color: app.muted; font.pixelSize: app.u
        }
    }
    CapButton {
        visible: app.thread === "" && !app.composing
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: app.u
        width: app.u * 3; height: app.u * 3
        label: "+"; fontSize: app.u * 1.8; fill: app.accent
        onClicked: { app.composing = true; toEd.text = ""; toEd.forceActiveFocus() }
    }

    // ---- new message: recipient
    Column {
        visible: app.composing && app.thread === ""
        x: app.u; width: parent.width - app.u * 2; spacing: app.u
        Text { text: "To (phone number)"; color: app.muted; font.pixelSize: app.u * 0.8 }
        Rectangle {
            width: parent.width; height: app.u * 2.6; color: app.panel
            TextEdit {
                id: toEd
                anchors.fill: parent; anchors.margins: app.u * 0.6
                color: app.fg; font.pixelSize: app.u; inputMethodHints: Qt.ImhDialableCharactersOnly
                Keys.onReturnPressed: (e) => { e.accepted = true; go.clicked() }
            }
        }
        Row {
            spacing: app.u
            CapButton { width: app.u * 6; height: app.u * 2.4; label: "Cancel"; fill: app.key; ink: app.fg; fontSize: app.u * 0.9; onClicked: app.composing = false }
            CapButton {
                id: go
                width: app.u * 6; height: app.u * 2.4; label: "Next"; fill: app.accent; fontSize: app.u * 0.9
                onClicked: { const n = toEd.text.replace(/[^0-9+*#]/g, ""); if (n !== "") app.openThread(n) }
            }
        }
    }

    // ---- conversation
    ListView {
        id: msgs
        visible: app.thread !== ""
        anchors.fill: parent
        anchors.leftMargin: app.u * 0.5; anchors.rightMargin: app.u * 0.5
        anchors.bottomMargin: app.u * 4.4
        clip: true; spacing: 6
        model: app.convo
        onCountChanged: positionViewAtEnd()
        delegate: Item {
            width: ListView.view.width
            height: bubble.height
            Rectangle {
                id: bubble
                width: Math.min(parent.width * 0.8, bodyText.implicitWidth + app.u * 1.2)
                height: bodyText.implicitHeight + stampLine.implicitHeight + app.u * 0.9
                x: modelData.incoming ? 0 : parent.width - width
                color: modelData.incoming ? app.panel : app.accent
                Text {
                    id: bodyText
                    x: app.u * 0.6; y: app.u * 0.35
                    width: Math.min(msgs.width * 0.8, implicitWidth)
                    text: modelData.text; wrapMode: Text.Wrap
                    color: modelData.incoming ? app.fg : "#ffffff"; font.pixelSize: app.u * 0.95
                }
                Text {
                    id: stampLine
                    anchors.right: parent.right; anchors.rightMargin: app.u * 0.5
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 2
                    text: app.stamp(modelData.ts); color: modelData.incoming ? app.muted : "#ddeeff"
                    font.pixelSize: app.u * 0.6
                }
            }
        }
    }
    Rectangle {
        visible: app.thread !== ""
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: app.u * 4.2; color: app.panel
        Text {
            visible: app.status !== ""
            anchors.top: parent.top; anchors.left: parent.left; anchors.leftMargin: app.u
            text: app.status; color: "#e51400"; font.pixelSize: app.u * 0.7
        }
        Row {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            anchors.margins: app.u * 0.5; spacing: app.u * 0.4
            height: app.u * 3
            CapButton { width: app.u * 2.6; height: parent.height; label: "‹"; fill: app.key; ink: app.fg; fontSize: app.u * 1.4; onClicked: app.closeThread() }
            Rectangle {
                width: parent.width - app.u * 2.6 - app.u * 5.4 - parent.spacing * 2
                height: parent.height; color: app.bg
                Text { visible: compose.text === ""; anchors.verticalCenter: parent.verticalCenter; x: app.u * 0.5; text: "Message"; color: app.muted; font.pixelSize: app.u * 0.9 }
                TextEdit {
                    id: compose
                    anchors.fill: parent; anchors.margins: app.u * 0.4
                    wrapMode: TextEdit.Wrap; clip: true
                    color: app.fg; font.pixelSize: app.u * 0.9
                }
            }
            CapButton {
                width: app.u * 5; height: parent.height
                label: app.sending ? "…" : "Send"; fill: app.accent; fontSize: app.u * 0.9
                onClicked: if (!app.sending && compose.text.trim() !== "") { app.sending = true; Helper.sendSms(app.thread, compose.text) }
            }
        }
    }
}
