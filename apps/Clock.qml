// Clock.qml - caspian-apps clock: alarm list, stopwatch with laps, timer.
//
// Alarms are real entries on disk (~/.local/share/caspian/alarms.json) and are
// checked while this window is open; the shell's own notification banner is
// fed through Helper.alarm(). A phone that forgets its alarms is worse than no
// alarm at all, so the list survives restarts and a disabled alarm stays put.
import QtQuick

AppBase {
    id: app
    heading: "TIME"
    subtitle: tab === 0 ? "alarms" : (tab === 1 ? "stopwatch" : "timer")
    maxContent: u * 32

    property int tab: 0
    property var alarms: []
    property string newTime: "07:30"
    property string newLabel: ""
    property string ringing: ""

    // stopwatch
    property bool swRunning: false
    property double swStart: 0
    property double swBase: 0
    property double swNow: 0
    property var laps: []
    readonly property double swMs: swBase + (swRunning ? swNow - swStart : 0)
    // countdown
    property int tmSet: 300
    property double tmEnd: 0
    property bool tmRunning: false
    property double tmLeftMs: 0
    property bool tmRinging: false

    function two(n) { return (n < 10 ? "0" : "") + n }
    function fmtMs(ms) {
        const t = Math.floor(ms / 10), cs = t % 100, s = Math.floor(t / 100) % 60,
              m = Math.floor(t / 6000), h = Math.floor(m / 60)
        return (h > 0 ? two(h) + ":" : "") + two(m % 60) + ":" + two(s) + "." + two(cs)
    }
    function fmtSec(s) { return two(Math.floor(s / 60)) + ":" + two(s % 60) }

    function loadAlarms() { alarms = Helper.loadAlarms() }
    function persist(list) { alarms = list; Helper.saveAlarms(list) }
    function addAlarm() {
        const list = alarms.slice()
        list.push({ time: newTime, label: newLabel.trim(), enabled: true })
        list.sort(function (a, b) { return a.time.localeCompare(b.time) })
        persist(list)
        newLabel = ""
    }
    function toggleAlarm(i) {
        const list = alarms.slice()
        list[i] = { time: list[i].time, label: list[i].label, enabled: !list[i].enabled }
        persist(list)
    }
    function removeAlarm(i) {
        const list = alarms.slice()
        list.splice(i, 1)
        persist(list)
    }

    Component.onCompleted: loadAlarms()

    // one ticker: stopwatch, timer and alarm checks
    Timer {
        interval: 250
        repeat: true
        running: true
        onTriggered: {
            if (app.swRunning)
                app.swNow = Date.now()
            if (app.tmRunning) {
                app.tmLeftMs = Math.max(0, app.tmEnd - Date.now())
                if (app.tmLeftMs === 0) {
                    app.tmRunning = false
                    app.tmRinging = true
                    Helper.alarm()
                }
            }
            // alarms: fire within the same minute, once
            const now = new Date()
            const stamp = app.two(now.getHours()) + ":" + app.two(now.getMinutes())
            if (stamp !== app.lastAlarmStamp) {
                app.lastAlarmStamp = stamp
                for (let i = 0; i < app.alarms.length; ++i) {
                    if (app.alarms[i].enabled && app.alarms[i].time === stamp) {
                        app.ringing = app.alarms[i].label.length > 0
                                      ? app.alarms[i].label : stamp
                        Helper.alarm()
                    }
                }
            }
        }
    }
    property string lastAlarmStamp: ""

    function swToggle() {
        if (swRunning) { swBase += Date.now() - swStart; swRunning = false }
        else { swStart = Date.now(); swNow = swStart; swRunning = true }
    }
    function swLap() {
        const list = laps.slice()
        list.unshift({ n: list.length + 1, ms: swMs })
        laps = list.slice(0, 30)
    }
    function swReset() { swRunning = false; swBase = 0; laps = [] }
    function tmToggle() {
        tmRinging = false
        if (tmRunning) { tmRunning = false; tmSet = Math.max(1, Math.ceil(tmLeftMs / 1000)) }
        else { tmEnd = Date.now() + tmSet * 1000; tmLeftMs = tmSet * 1000; tmRunning = true }
    }

    // ---- tabs
    Row {
        id: tabs
        x: app.u
        spacing: app.u
        Repeater {
            model: [qsTr("Alarms"), qsTr("Stopwatch"), qsTr("Timer")]
            Text {
                text: modelData
                font.pixelSize: app.u * 1.0
                color: app.tab === index ? app.accent : app.muted
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -app.u * 0.35
                    onClicked: app.tab = index
                }
            }
        }
    }

    // ================= alarms
    Column {
        visible: app.tab === 0
        anchors.top: tabs.bottom
        anchors.topMargin: app.u * 1.2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: app.u * 0.5

        ListView {
            id: alarmList
            width: parent.width
            height: parent.height - app.u * 6
            clip: true
            spacing: 2
            model: app.alarms
            delegate: Rectangle {
                width: ListView.view.width
                height: app.u * 3.4
                color: index % 2 === 0 ? app.panel : "transparent"
                Text {
                    x: app.u * 0.4
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.time
                    color: modelData.enabled ? app.fg : app.muted
                    font.pixelSize: app.u * 1.5
                    font.weight: Font.Light
                }
                Text {
                    x: app.u * 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - app.u * 12
                    text: modelData.label.length > 0 ? modelData.label : qsTr("Alarm")
                    color: app.muted
                    font.pixelSize: app.u * 0.75
                    elide: Text.ElideRight
                }
                // on/off
                Rectangle {
                    id: sw
                    anchors.right: del.left
                    anchors.rightMargin: app.u * 0.4
                    anchors.verticalCenter: parent.verticalCenter
                    width: app.u * 2.2; height: app.u * 1.2; radius: height / 2
                    color: modelData.enabled ? app.accent : app.key
                    Rectangle {
                        x: modelData.enabled ? parent.width - width - 2 : 2
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.height - 4; height: width; radius: width / 2
                        color: "#ffffff"
                    }
                    TapHandler { onTapped: app.toggleAlarm(index) }
                }
                Text {
                    id: del
                    anchors.right: parent.right
                    anchors.rightMargin: app.u * 0.5
                    anchors.verticalCenter: parent.verticalCenter
                    text: "✕"
                    color: app.muted
                    font.pixelSize: app.u * 1.0
                    TapHandler {
                        onTapped: app.removeAlarm(index)
                    }
                }
            }
            Text {
                visible: app.alarms.length === 0
                anchors.centerIn: parent
                text: qsTr("No alarms")
                color: app.muted
                font.pixelSize: app.u * 0.9
            }
        }

        // new alarm row
        Row {
            width: parent.width
            spacing: app.u * 0.4
            Rectangle {
                width: app.u * 6; height: app.u * 2.6; color: app.key
                TextInput {
                    id: timeField
                    anchors.fill: parent
                    horizontalAlignment: TextInput.AlignHCenter
                    verticalAlignment: TextInput.AlignVCenter
                    color: app.fg
                    font.pixelSize: app.u * 1.1
                    text: app.newTime
                    onTextChanged: app.newTime = text
                    inputMask: "99:99"
                }
            }
            Rectangle {
                width: parent.width - app.u * 12.5; height: app.u * 2.6; color: app.key
                TextInput {
                    anchors.fill: parent
                    anchors.leftMargin: app.u * 0.5
                    verticalAlignment: TextInput.AlignVCenter
                    color: app.fg
                    font.pixelSize: app.u * 0.85
                    onTextChanged: app.newLabel = text
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: parent.text.length === 0
                        text: qsTr("Label")
                        color: app.muted
                        font.pixelSize: app.u * 0.85
                    }
                }
            }
            CapButton {
                width: app.u * 3; height: app.u * 2.6
                label: "+"; fill: app.accent; fontSize: app.u * 1.3
                onClicked: app.addAlarm()
            }
        }
    }

    // ================= stopwatch
    Item {
        visible: app.tab === 1
        anchors.top: tabs.bottom
        anchors.topMargin: app.u * 2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: app.fmtMs(app.swMs)
            color: app.fg
            font.pixelSize: app.u * 2.6
            font.weight: Font.Light
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: app.u * 4.4
            spacing: app.u * 0.6
            CapButton {
                width: app.u * 6; height: app.u * 2.6
                label: app.swRunning ? qsTr("Pause") : qsTr("Start")
                fill: app.accent; fontSize: app.u * 0.85
                onClicked: app.swToggle()
            }
            CapButton {
                width: app.u * 5; height: app.u * 2.6
                label: app.swRunning ? qsTr("Lap") : qsTr("Reset")
                fill: app.key; ink: app.fg; fontSize: app.u * 0.85
                onClicked: app.swRunning ? app.swLap() : app.swReset()
            }
        }
        ListView {
            anchors.top: parent.top
            anchors.topMargin: app.u * 7.6
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            clip: true
            spacing: 1
            model: app.laps
            delegate: Row {
                width: ListView.view.width
                height: app.u * 2
                Text {
                    width: parent.width / 2
                    text: qsTr("Lap %1").arg(modelData.n)
                    color: app.muted
                    font.pixelSize: app.u * 0.8
                }
                Text {
                    width: parent.width / 2
                    horizontalAlignment: Text.AlignRight
                    text: app.fmtMs(modelData.ms)
                    color: app.fg
                    font.pixelSize: app.u * 0.8
                }
            }
        }
    }

    // ================= timer
    Item {
        visible: app.tab === 2
        anchors.top: tabs.bottom
        anchors.topMargin: app.u * 2
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: app.tmRinging ? qsTr("Time's up")
                                : app.fmtSec(app.tmRunning ? Math.ceil(app.tmLeftMs / 1000) : app.tmSet)
            color: app.tmRinging ? app.accent : app.fg
            font.pixelSize: app.u * 2.6
            font.weight: Font.Light
        }
        Row {
            visible: !app.tmRunning
            anchors.horizontalCenter: parent.horizontalCenter
            y: app.u * 4
            spacing: app.u * 0.4
            Repeater {
                model: [["−5m", -300], ["−1m", -60], ["+1m", 60], ["+5m", 300]]
                CapButton {
                    width: app.u * 4; height: app.u * 2.4
                    label: modelData[0]
                    fill: app.key; ink: app.fg; fontSize: app.u * 0.8
                    onClicked: {
                        app.tmRinging = false
                        app.tmSet = Math.max(1, Math.min(35999, app.tmSet + modelData[1]))
                    }
                }
            }
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            y: app.u * 7.4
            spacing: app.u * 0.6
            CapButton {
                width: app.u * 6; height: app.u * 2.6
                label: app.tmRunning ? qsTr("Pause") : qsTr("Start")
                fill: app.accent; fontSize: app.u * 0.85
                onClicked: app.tmToggle()
            }
            CapButton {
                width: app.u * 5; height: app.u * 2.6
                label: qsTr("Reset")
                fill: app.key; ink: app.fg; fontSize: app.u * 0.85
                onClicked: { app.tmRunning = false; app.tmRinging = false; app.tmSet = 300 }
            }
        }
    }
}
