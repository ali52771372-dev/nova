// TopBar.qml - Caspian style status bar.
//
//   left : Wi-Fi signal (only if a wireless interface exists)
//   right: battery glyph + percentage, clock
//
// All data comes from /sys and /proc through XHR (enabled in main.cpp):
// no daemon, no D-Bus, practically no RAM.
import QtQuick
import caspian.shell

Item {
    id: topBar

    readonly property real barHeight: Math.round(Theme.touchTarget * 0.62)

    // true over a wallpaper (Start screen): the bar becomes see-through
    property bool translucent: false
    // fully transparent (lock screen)
    property bool transparentBar: false
    signal actionCenterRequested()

    height: barHeight
    z: 20
    TapHandler { onTapped: topBar.actionCenterRequested() }

    property int batteryPercent: -1
    property bool charging: false
    property int wifiBars: -1            // -1 = hidden (wifi off/no hw), 0..4
    property string wifiName: ""         // SSID of the active connection
    property int notificationCount: 0
    property string clockText: Qt.formatTime(new Date(), "hh:mm")

    // overridable so the preview tool / tests can point at fake files
    property string powerSupplyDir: "/sys/class/power_supply"
    property string wirelessFile: "/proc/net/wireless"

    // first sysfs battery that answers wins (laptops, phones, SBC boards)
    readonly property var batteryNames: ["BAT0", "BAT1", "battery", "axp20x-battery", "bq27541-0"]
    property string batteryName: ""

    Timer {
        interval: 5000; running: true; repeat: true
        onTriggered: topBar.clockText = Qt.formatTime(new Date(), "hh:mm")
    }
    Timer {
        interval: 20000; running: true; repeat: true; triggeredOnStart: true
        onTriggered: { topBar.readBattery(); NetworkService.refreshActive() }
    }
    // Reflect Wi-Fi changes the moment NetworkManager reports them (no restart):
    // refreshActive() emits networksChanged when nmcli returns; toggling the
    // radio via SystemControl emits stateChanged.
    Connections { target: NetworkService; function onNetworksChanged() { topBar.updateWifi() } }
    Connections { target: SystemControl; function onStateChanged() { topBar.updateWifi() } }

    function readFile(path, cb) {
        const x = new XMLHttpRequest()
        x.onreadystatechange = function () {
            if (x.readyState === XMLHttpRequest.DONE)
                cb(x.status === 200 || x.status === 0 ? x.responseText : "")
        }
        x.open("GET", "file://" + path)
        x.send()
    }

    function readBattery() {
        const names = batteryName !== "" ? [batteryName] : batteryNames
        const tryNext = function (i) {
            if (i >= names.length) { topBar.batteryPercent = -1; return }
            const dir = topBar.powerSupplyDir + "/" + names[i]
            topBar.readFile(dir + "/capacity", function (txt) {
                const v = parseInt(txt)
                if (isNaN(v)) { tryNext(i + 1); return }
                topBar.batteryName = names[i]
                topBar.batteryPercent = v
                topBar.readFile(dir + "/status", function (s) {
                    topBar.charging = s.trim() === "Charging"
                })
            })
        }
        tryNext(0)
    }

    // Wi-Fi state is read from NetworkManager via the NetworkService singleton
    // (nmcli), NOT /proc/net/wireless — the latter is empty on many cfg80211
    // drivers unless already associated, which is why the icon never showed.
    // NetworkService.refreshActive() (polled by the timer below) populates
    // `networks`; this derives the active network's bars + SSID from it and
    // updates live without a UI restart.
    function updateWifi() {
        if (!NetworkService.available || !SystemControl.wifiEnabled) {
            topBar.wifiBars = -1
            topBar.wifiName = ""
            return
        }
        const nets = NetworkService.networks
        let active = null
        for (let i = 0; i < nets.length; ++i) {
            if (nets[i].active) { active = nets[i]; break }
        }
        if (active) {
            topBar.wifiBars = Math.max(0, Math.min(4, active.bars))
            topBar.wifiName = active.ssid || ""
        } else {
            topBar.wifiBars = 0        // radio on, not associated
            topBar.wifiName = ""
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: !topBar.transparentBar
        color: topBar.translucent ? Qt.alpha(Theme.background, 0.35) : Theme.background
    }

    // ---- left: cellular, Wi-Fi, quiet-hours moon, unread badge
    Row {
        id: leftRow
        anchors.left: parent.left
        anchors.leftMargin: Theme.largeSpacing
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.smallSpacing * 2

        // cellular signal (ModemManager) + operator name
        Row {
            visible: Telephony.available
            spacing: Theme.smallSpacing
            anchors.verticalCenter: parent.verticalCenter
            Row {
                id: cell
                spacing: 2
                height: Math.round(Theme.fontSmall * 0.95)
                anchors.verticalCenter: parent.verticalCenter
                Repeater {
                    model: 4
                    Rectangle {
                        width: Math.max(2, Math.round(Theme.fontSmall * 0.22))
                        height: Math.round(cell.height * (index + 1) / 4)
                        anchors.bottom: parent.bottom
                        color: Telephony.registered && index < Math.ceil(Math.max(0, Telephony.signalQuality) / 25)
                               ? Theme.text : Theme.tileOff
                    }
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: Telephony.simLocked ? qsTr("SIM locked")
                      : (Telephony.registered ? Telephony.operatorName : qsTr("No service"))
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(Theme.fontSmall * 0.9)
            }
        }

        // Wi-Fi (four rising bars, like the Caspian signal glyph) + active SSID.
        // Visible whenever the Wi-Fi radio is on (wifiBars >= 0); bars reflect
        // the active network's signal (0 = on but not associated).
        Row {
            id: wifi
            visible: topBar.wifiBars >= 0
            spacing: 2
            height: Math.round(Theme.fontSmall * 0.95)
            anchors.verticalCenter: parent.verticalCenter
            Repeater {
                model: 4
                Rectangle {
                    width: Math.max(2, Math.round(Theme.fontSmall * 0.22))
                    height: Math.round(wifi.height * (index + 1) / 4)
                    anchors.bottom: parent.bottom
                    color: index < topBar.wifiBars ? Theme.text : Theme.tileOff
                }
            }
            Text {
                visible: topBar.wifiName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                text: topBar.wifiName
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(Theme.fontSmall * 0.85)
                elide: Text.ElideRight
                width: Math.min(implicitWidth, Math.round(Theme.fontSmall * 8))
            }
        }

        // quiet hours
        Text {
            visible: ShellSettings.dnd
            anchors.verticalCenter: parent.verticalCenter
            text: "☾"
            color: Theme.text
            font.family: "DejaVu Sans"
            font.pixelSize: Theme.fontSmall
        }

        // unread notification marker
        Rectangle {
            visible: topBar.notificationCount > 0
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(7, badgeText.implicitWidth + 7)
            height: Math.max(7, Theme.fontSmall * 0.9)
            radius: Theme.squareCorners ? 0 : height / 2
            color: Theme.accent
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: topBar.notificationCount > 9 ? "9+" : String(topBar.notificationCount)
                color: Theme.textOnAccent
                font.family: Theme.fontFamily
                font.pixelSize: Math.max(7, Theme.fontSmall * 0.65)
            }
        }
    }

    // ---- right: clock, then battery to its left
    Text {
        id: clockLabel
        anchors.right: parent.right
        anchors.rightMargin: Theme.largeSpacing
        anchors.verticalCenter: parent.verticalCenter
        text: topBar.clockText
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
    }

    Row {
        visible: topBar.batteryPercent >= 0
        anchors.right: clockLabel.left
        anchors.rightMargin: Theme.largeSpacing
        anchors.verticalCenter: parent.verticalCenter
        spacing: 5

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: topBar.batteryPercent + "%"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
        // battery glyph: outline + fill + terminal nub
        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.round(Theme.fontSmall * 1.7)
            height: Math.round(Theme.fontSmall * 0.85)
            Rectangle {
                id: shellRect
                width: parent.width - 2; height: parent.height
                color: "transparent"
                border.width: 1; border.color: Theme.text
                Rectangle {
                    x: 2; y: 2
                    height: parent.height - 4
                    width: Math.max(1, (parent.width - 4) * Math.max(0, topBar.batteryPercent) / 100)
                    color: topBar.charging ? "#60a917"
                         : topBar.batteryPercent <= 15 ? "#e51400" : Theme.text
                }
            }
            Rectangle {
                x: parent.width - 2; y: Math.round(parent.height * 0.3)
                width: 2; height: Math.round(parent.height * 0.4)
                color: Theme.text
            }
        }
    }
}
