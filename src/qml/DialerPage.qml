// DialerPage.qml - number pad for placing calls through ModemManager.
import QtQuick
import caspian.shell

Rectangle {
    id: page

    color: Theme.background
    property string number: ""

    MouseArea { anchors.fill: parent }

    onVisibleChanged: if (visible) { number = ""; Telephony.refresh() }

    readonly property string statusText: {
        if (!Telephony.toolInstalled) return qsTr("ModemManager (mmcli) is not installed")
        if (!Telephony.available) return qsTr("No modem found")
        if (Telephony.simLocked) return qsTr("SIM card is locked")
        if (!Telephony.registered) return qsTr("Searching for network…")
        return Telephony.operatorName !== "" ? Telephony.operatorName : qsTr("Connected")
    }
    readonly property bool canCall: Telephony.available && Telephony.registered
                                    && number.length > 0
                                    && Telephony.callState === "idle"
    readonly property real keyW: Math.min(width * 0.27, Theme.touchTarget * 2.2)
    readonly property real gap: 6

    Column {
        x: Theme.largeSpacing
        width: parent.width - Theme.largeSpacing * 2
        spacing: Theme.smallSpacing
        Item { width: 1; height: Theme.smallSpacing }
        Text {
            text: qsTr("PHONE")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.letterSpacing: 1
        }
        Text {
            text: page.statusText
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
    }

    Text {
        id: display
        anchors.horizontalCenter: parent.horizontalCenter
        y: Theme.touchTarget * 2
        width: parent.width - Theme.largeSpacing * 2
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideLeft
        text: page.number
        color: Theme.text
        font.family: Theme.fontFamily
        font.weight: Font.Light
        font.pixelSize: Math.round(Theme.fontLarge * 1.5)
    }

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: display.bottom
        anchors.topMargin: Theme.largeSpacing
        spacing: page.gap

        Grid {
            anchors.horizontalCenter: parent.horizontalCenter
            columns: 3
            spacing: page.gap
            Repeater {
                model: ["1","2","3","4","5","6","7","8","9","*","0","#"]
                delegate: Rectangle {
                    width: page.keyW
                    height: Math.round(page.keyW * 0.62)
                    color: keyTap.pressed ? Theme.accent : Theme.tileOff
                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(Theme.fontLarge * 1.05)
                    }
                    TapHandler {
                        id: keyTap
                        longPressThreshold: 0.5
                        onTapped: if (page.number.length < 32) page.number += modelData
                        onLongPressed: if (modelData === "0" && page.number.length === 0) page.number = "+"
                    }
                }
            }
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: page.gap
            Rectangle {
                width: page.keyW * 2 + page.gap
                height: Math.round(page.keyW * 0.62)
                opacity: page.canCall ? 1 : 0.4
                color: callTap.pressed ? Qt.darker("#60a917", 1.3) : "#60a917"
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Call")
                    color: "#ffffff"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMedium
                }
                TapHandler {
                    id: callTap
                    onTapped: if (page.canCall) Telephony.dial(page.number)
                }
            }
            Rectangle {
                width: page.keyW
                height: Math.round(page.keyW * 0.62)
                color: bsTap.pressed ? Theme.accent : Theme.tileOff
                Text {
                    anchors.centerIn: parent
                    text: "⌫"
                    color: Theme.text
                    font.pixelSize: Math.round(Theme.fontLarge * 0.9)
                }
                TapHandler {
                    id: bsTap
                    longPressThreshold: 0.6
                    onTapped: page.number = page.number.slice(0, -1)
                    onLongPressed: page.number = ""
                }
            }
        }
    }
}
