import QtQuick

AppBase {
    id: app
    heading: "SYSTEM"
    subtitle: "monitor"
    maxContent: u * 40

    property var info: ({})
    property var procs: []
    property int interval: 2000

    function refresh() { info = Helper.sysInfo(); procs = Helper.topProcesses(25) }
    Component.onCompleted: { Helper.sysInfo(); refresh() }
    // Sampling stops while the window is behind another one: a system monitor
    // that keeps reading /proc for nobody is exactly the idle CPU a 2 GB phone
    // must not spend. It resumes (with a fresh sample) when it is visible again.
    Timer {
        interval: app.interval
        repeat: true
        running: app.visible && app.active
        onTriggered: app.refresh()
    }
    onActiveChanged: if (active) app.refresh()

    // wide window: meters on the left, process list on the right
    readonly property bool split: app.wideWindow && app.width > app.height * 1.1
    readonly property real leftW: split ? Math.round(app.contentWidth * 0.42) : app.contentWidth

    Column {
        id: meters
        x: app.u; width: app.leftW - app.u * 2; spacing: app.u * 0.3
        Meter { u: app.u; fg: app.fg; muted: app.muted; panel: app.panel; accent: app.accent; label: "CPU"; pct: app.info.cpuPct || 0; detail: (app.info.cpuPct || 0) + " %  ·  load " + (app.info.load || "") }
        Meter { u: app.u; fg: app.fg; muted: app.muted; panel: app.panel; accent: app.accent; label: "Memory"; pct: app.info.memPct || 0; detail: (app.info.memUsed || "") + " / " + (app.info.memTotal || "") }
        Meter { u: app.u; fg: app.fg; muted: app.muted; panel: app.panel; accent: app.accent; label: "Storage"; pct: app.info.diskPct || 0; detail: app.info.diskText || "" }
        Text {
            visible: !!app.info.zram
            text: qsTr("Compressed: ") + (app.info.zram || "")
            color: app.muted
            font.pixelSize: app.u * 0.75
        }
        Meter {
            u: app.u; fg: app.fg; muted: app.muted; panel: app.panel; accent: app.accent
            visible: (app.info.battery === undefined ? -1 : app.info.battery) >= 0
            label: "Battery"; pct: Math.max(0, app.info.battery || 0)
            detail: (app.info.battery || 0) + " %  " + (app.info.batteryState || "")
        }
        Text {
            text: qsTr("Temperature ") + (app.info.temp || "-") + "   ·   " + qsTr("up ") + (app.info.uptime || "")
            color: app.muted
            font.pixelSize: app.u * 0.75
        }
        Row {
            spacing: app.u * 0.3
            Text { text: qsTr("Refresh"); color: app.muted; font.pixelSize: app.u * 0.72 }
            Repeater {
                model: [["1s", 1000], ["2s", 2000], ["5s", 5000]]
                Text {
                    text: modelData[0]
                    color: app.interval === modelData[1] ? app.accent : app.muted
                    font.pixelSize: app.u * 0.72
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -app.u * 0.2
                        onClicked: app.interval = modelData[1]
                    }
                }
            }
        }
    }

    ListView {
        x: app.split ? app.leftW : app.u
        y: app.split ? 0 : meters.height + app.u * 0.6
        width: app.split ? app.contentWidth - app.leftW - app.u : app.contentWidth - app.u * 2
        height: parent.height - y
        clip: true; spacing: 2
        model: app.procs
        delegate: Rectangle {
            width: ListView.view.width; height: app.u * 2.4; color: app.panel
            Column {
                x: app.u * 0.5
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width * 0.55
                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: modelData.name
                    color: app.fg
                    font.pixelSize: app.u * 0.85
                }
                Text {
                    text: "pid " + modelData.pid
                    color: app.muted
                    font.pixelSize: app.u * 0.65
                }
            }
            Row {
                anchors.right: endBtn.left
                anchors.rightMargin: app.u * 0.5
                anchors.verticalCenter: parent.verticalCenter
                spacing: app.u * 0.5
                Text {
                    text: (modelData.cpu || 0) + "%"
                    color: (modelData.cpu || 0) > 50 ? "#e51400" : app.fg
                    font.pixelSize: app.u * 0.8
                }
                Text { text: modelData.mem; color: app.muted; font.pixelSize: app.u * 0.8 }
            }
            CapButton {
                id: endBtn
                anchors.right: parent.right; anchors.rightMargin: 2; anchors.verticalCenter: parent.verticalCenter
                width: app.u * 3.6; height: parent.height - 4
                label: "End"; fill: app.key; ink: app.fg; fontSize: app.u * 0.75
                onClicked: { Helper.endProcess(modelData.pid); app.refresh() }
            }
        }
    }
}
