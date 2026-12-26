// Calendar.qml - caspian-apps calendar: month grid, day agenda, events on disk.
//
// Events live in ~/.local/share/caspian/calendar.json through Helper.loadEvents /
// saveEvents, so they survive restarts and are shared with any future shell
// integration. No network account: this is the local agenda a phone needs
// before it can sync anything.
import QtQuick

AppBase {
    id: app
    heading: "PRODUCTIVITY"
    subtitle: "calendar"
    maxContent: u * 40

    property var events: []
    property date shown: new Date()
    property date selected: new Date()
    property bool adding: false
    property string draftTitle: ""
    property string draftTime: "09:00"

    readonly property var monthNames: ["January", "February", "March", "April", "May", "June",
                                       "July", "August", "September", "October", "November", "December"]
    readonly property var dayNames: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]

    function dayKey(d) {
        return d.getFullYear() + "-" + two(d.getMonth() + 1) + "-" + two(d.getDate())
    }
    function two(n) { return (n < 10 ? "0" : "") + n }
    function sameDay(a, b) { return dayKey(a) === dayKey(b) }
    function load() {
        const raw = Helper.loadEvents()
        const out = []
        for (let i = 0; i < raw.length; ++i) {
            const e = raw[i]
            if (!e.date || !e.title)
                continue
            out.push({ date: e.date, time: e.time || "", title: e.title })
        }
        out.sort((a, b) => (a.date + a.time).localeCompare(b.date + b.time))
        events = out
    }
    function eventsOn(d) {
        const k = dayKey(d)
        return events.filter((e) => e.date === k)
    }
    // 6x7 grid starting on Monday
    function monthCells() {
        const first = new Date(shown.getFullYear(), shown.getMonth(), 1)
        const offset = (first.getDay() + 6) % 7       // Monday = 0
        const start = new Date(first)
        start.setDate(1 - offset)
        const cells = []
        for (let i = 0; i < 42; ++i) {
            const d = new Date(start)
            d.setDate(start.getDate() + i)
            cells.push({ date: d, inMonth: d.getMonth() === shown.getMonth(),
                         today: sameDay(d, new Date()), day: d.getDate(),
                         count: eventsOn(d).length })
        }
        return cells
    }
    function shiftMonth(delta) {
        shown = new Date(shown.getFullYear(), shown.getMonth() + delta, 1)
    }
    function addEvent() {
        const title = draftTitle.trim()
        if (title.length === 0) {
            adding = false
            return
        }
        const list = events.slice()
        list.push({ date: dayKey(selected), time: draftTime, title: title })
        events = list
        Helper.saveEvents(list)
        draftTitle = ""
        adding = false
    }
    function removeEvent(e) {
        const list = events.filter((x) => !(x.date === e.date && x.time === e.time && x.title === e.title))
        events = list
        Helper.saveEvents(list)
    }

    Component.onCompleted: load()

    // ---------------- month header
    Item {
        id: monthBar
        x: app.u
        width: parent.width - app.u * 2
        height: app.u * 3

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: app.monthNames[app.shown.getMonth()] + " " + app.shown.getFullYear()
            color: app.fg
            font.pixelSize: app.u * 1.4
            font.weight: Font.Light
        }
        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: app.u * 0.4
            CapButton {
                width: app.u * 2.4; height: app.u * 2.4; label: "‹"
                fill: app.key; ink: app.fg; fontSize: app.u * 1.2
                onClicked: app.shiftMonth(-1)
            }
            CapButton {
                width: app.u * 2.4; height: app.u * 2.4; label: "›"
                fill: app.key; ink: app.fg; fontSize: app.u * 1.2
                onClicked: app.shiftMonth(1)
            }
        }
    }

    // ---------------- weekday header
    Row {
        id: weekHead
        anchors.top: monthBar.bottom
        x: app.u
        width: parent.width - app.u * 2
        Repeater {
            model: app.dayNames
            Text {
                width: weekHead.width / 7
                horizontalAlignment: Text.AlignHCenter
                text: modelData
                color: app.muted
                font.pixelSize: app.u * 0.7
            }
        }
    }

    // ---------------- day grid
    Grid {
        id: grid
        anchors.top: weekHead.bottom
        anchors.topMargin: app.u * 0.3
        x: app.u
        width: parent.width - app.u * 2
        columns: 7
        rows: 6
        readonly property real cell: width / 7

        Repeater {
            model: app.monthCells()
            Item {
                width: grid.cell
                height: grid.cell * 0.92
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 1
                    color: app.sameDay(modelData.date, app.selected) ? app.accent
                         : (modelData.today ? app.key : "transparent")
                    opacity: modelData.inMonth ? 1 : 0.35
                    Text {
                        anchors.centerIn: parent
                        text: modelData.day
                        color: app.sameDay(modelData.date, app.selected) ? "#ffffff" : app.fg
                        font.pixelSize: app.u * 0.9
                        font.weight: modelData.today ? Font.DemiBold : Font.Normal
                    }
                    // event dots: at most three, then a count
                    Row {
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 2
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 2
                        Repeater {
                            model: Math.min(3, modelData.count)
                            Rectangle {
                                width: 4; height: 4; radius: 2
                                color: app.sameDay(modelData.date, app.selected) ? "#ffffff" : app.accent
                            }
                        }
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: app.selected = modelData.date
                }
            }
        }
    }

    // ---------------- agenda for the selected day
    ListView {
        id: agenda
        anchors.top: grid.bottom
        anchors.topMargin: app.u * 0.6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        clip: true
        spacing: 2
        model: app.eventsOn(app.selected)

        header: Text {
            height: app.u * 1.8
            text: app.selected.toLocaleDateString(Qt.locale(), "dddd, d MMMM")
            color: app.muted
            font.pixelSize: app.u * 0.8
        }

        delegate: Rectangle {
            width: ListView.view.width
            height: app.u * 2.6
            color: app.panel
            Rectangle {
                x: 0; width: 3; height: parent.height; color: app.accent
            }
            Text {
                x: app.u * 0.6
                anchors.verticalCenter: parent.verticalCenter
                width: app.u * 4
                text: modelData.time.length > 0 ? modelData.time : "—"
                color: app.muted
                font.pixelSize: app.u * 0.8
            }
            Text {
                x: app.u * 4.8
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - app.u * 9
                text: modelData.title
                color: app.fg
                font.pixelSize: app.u * 0.95
                elide: Text.ElideRight
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: app.u * 0.6
                anchors.verticalCenter: parent.verticalCenter
                text: "✕"
                color: app.muted
                font.pixelSize: app.u * 0.9
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -app.u * 0.4
                    onClicked: app.removeEvent(modelData)
                }
            }
        }

        Text {
            anchors.centerIn: parent
            text: qsTr("Nothing planned")
            color: app.muted
            font.pixelSize: app.u * 0.9
            visible: agenda.count === 0
        }
    }

    // ---------------- add event
    CapButton {
        id: addBtn
        anchors.right: parent.right
        anchors.rightMargin: app.u
        anchors.bottom: parent.bottom
        width: app.u * 3; height: app.u * 3
        label: "+"
        fill: app.accent
        fontSize: app.u * 1.4
        onClicked: { app.adding = true; app.draftTitle = "" }
    }

    Rectangle {
        id: sheet
        visible: app.adding
        z: 10
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.55)

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(app.width - app.u * 2, app.u * 26)
            height: app.u * 11
            color: app.panel

            Column {
                anchors.fill: parent
                anchors.margins: app.u * 0.8
                spacing: app.u * 0.5
                Text {
                    text: qsTr("New event on ") + app.dayKey(app.selected)
                    color: app.muted
                    font.pixelSize: app.u * 0.75
                }
                Rectangle {
                    width: parent.width; height: app.u * 2.2; color: app.key
                    TextInput {
                        id: titleField
                        anchors.fill: parent
                        anchors.leftMargin: app.u * 0.5
                        verticalAlignment: TextInput.AlignVCenter
                        color: app.fg
                        font.pixelSize: app.u * 0.95
                        text: app.draftTitle
                        onTextChanged: app.draftTitle = text
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: titleField.text.length === 0
                            text: qsTr("What?")
                            color: app.muted
                            font.pixelSize: app.u * 0.95
                        }
                    }
                }
                Rectangle {
                    width: app.u * 7; height: app.u * 2.2; color: app.key
                    TextInput {
                        id: timeField
                        anchors.fill: parent
                        anchors.leftMargin: app.u * 0.5
                        verticalAlignment: TextInput.AlignVCenter
                        color: app.fg
                        font.pixelSize: app.u * 0.95
                        text: app.draftTime
                        onTextChanged: app.draftTime = text
                    }
                }
                Row {
                    spacing: app.u * 0.5
                    CapButton {
                        width: app.u * 6; height: app.u * 2.4; label: qsTr("Save")
                        fill: app.accent; fontSize: app.u * 0.85
                        onClicked: app.addEvent()
                    }
                    CapButton {
                        width: app.u * 6; height: app.u * 2.4; label: qsTr("Cancel")
                        fill: app.key; ink: app.fg; fontSize: app.u * 0.85
                        onClicked: app.adding = false
                    }
                }
            }
        }
    }
}
