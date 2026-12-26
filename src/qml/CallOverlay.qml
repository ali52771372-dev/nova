// CallOverlay.qml - full-screen incoming / outgoing / active call screen.
// Sits above the lock screen so a call can be answered while locked.
import QtQuick
import caspian.shell

Rectangle {
    id: ov

    visible: Telephony.callState !== "idle"
    color: "#000000"

    property int seconds: 0

    function format(s) {
        const m = Math.floor(s / 60), r = s % 60
        return (m < 10 ? "0" : "") + m + ":" + (r < 10 ? "0" : "") + r
    }

    Timer {
        running: ov.visible && Telephony.callState === "active"
        interval: 1000
        repeat: true
        triggeredOnStart: true
        onTriggered: ov.seconds = Math.max(0,
            Math.floor((Date.now() - Telephony.activeSince) / 1000))
    }

    MouseArea { anchors.fill: parent }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.darker(Theme.accent, 2.2) }
            GradientStop { position: 1.0; color: "#000000" }
        }
    }

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.18
        width: parent.width - Theme.largeSpacing * 2
        spacing: Theme.largeSpacing
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: Telephony.callState === "ringing" ? qsTr("Incoming call")
                  : Telephony.callState === "dialing" ? qsTr("Calling…")
                  : qsTr("In call  %1").arg(ov.format(ov.seconds))
            color: "#ffffff"
            font.family: Theme.fontFamily
            font.weight: Font.Light
            font.pixelSize: Theme.fontMedium
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            text: Telephony.callNumber !== "" ? Telephony.callNumber : qsTr("Unknown number")
            color: "#ffffff"
            font.family: Theme.fontFamily
            font.weight: Font.Light
            font.pixelSize: Math.round(Theme.fontLarge * 1.5)
        }
    }

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: parent.height * 0.12
        spacing: Theme.largeSpacing * 2

        Rectangle {
            visible: Telephony.callState === "ringing"
            width: Math.round(Theme.touchTarget * 2.4)
            height: Math.round(Theme.touchTarget * 1.3)
            color: answerTap.pressed ? Qt.darker("#60a917", 1.3) : "#60a917"
            Text {
                anchors.centerIn: parent
                text: qsTr("Answer")
                color: "#ffffff"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
            TapHandler { id: answerTap; onTapped: Telephony.answer() }
        }
        Rectangle {
            width: Math.round(Theme.touchTarget * 2.4)
            height: Math.round(Theme.touchTarget * 1.3)
            color: endTap.pressed ? Qt.darker("#e51400", 1.3) : "#e51400"
            Text {
                anchors.centerIn: parent
                text: Telephony.callState === "ringing" ? qsTr("Decline") : qsTr("End call")
                color: "#ffffff"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
            TapHandler { id: endTap; onTapped: Telephony.hangup() }
        }
    }
}
