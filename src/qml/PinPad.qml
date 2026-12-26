// PinPad.qml - numeric keypad used by the lock screen and by the PIN setup
// in Settings. It only collects digits; the caller decides what they mean.
import QtQuick
import caspian.shell

Item {
    id: pad

    property string prompt: ""
    property string error: ""
    property string pin: ""
    property int maxLength: 8
    property int minLength: 4
    property bool cancelable: true

    signal submitted(string pin)
    signal cancelled()

    property real shakeX: 0

    function reset() { pin = ""; error = "" }
    function fail(message) { error = message; pin = ""; shake.restart() }

    readonly property real keySize: Math.max(Theme.touchTarget * 1.1,
        Math.min(width * 0.24, Theme.touchTarget * 2,
                 (height - Theme.touchTarget * 4.4) / 5))
    readonly property real gap: 6

    function press(d) {
        if (pin.length >= maxLength) return
        error = ""
        pin += d
    }
    function backspace() { if (pin.length > 0) pin = pin.slice(0, -1) }
    function submit() {
        if (pin.length < minLength) {
            fail(qsTr("Enter at least %1 digits").arg(minLength))
            return
        }
        pad.submitted(pin)
    }

    SequentialAnimation {
        id: shake
        NumberAnimation { target: pad; property: "shakeX"; to: -14; duration: 50 }
        NumberAnimation { target: pad; property: "shakeX"; to: 14; duration: 80 }
        NumberAnimation { target: pad; property: "shakeX"; to: -8; duration: 70 }
        NumberAnimation { target: pad; property: "shakeX"; to: 0; duration: 50 }
    }

    // swallow touches
    MouseArea { anchors.fill: parent }

    Column {
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: pad.shakeX
        spacing: Theme.largeSpacing

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: pad.prompt
            color: Theme.text
            font.family: Theme.fontFamily
            font.weight: Font.Light
            font.pixelSize: Theme.fontLarge
        }

        // entered digits as dots
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.smallSpacing * 2
            height: Math.round(Theme.fontMedium * 1.4)
            Repeater {
                model: Math.max(pad.pin.length, pad.minLength)
                delegate: Rectangle {
                    width: Math.round(Theme.fontMedium * 0.7)
                    height: width
                    radius: width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    color: index < pad.pin.length ? Theme.text : "transparent"
                    border.width: 2
                    border.color: Theme.text
                }
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            width: pad.width - Theme.largeSpacing * 2
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: pad.error
            color: "#e51400"
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            height: Math.round(Theme.fontSmall * 2.6)
        }

        Grid {
            anchors.horizontalCenter: parent.horizontalCenter
            columns: 3
            spacing: pad.gap
            Repeater {
                model: ["1","2","3","4","5","6","7","8","9","x","0","<"]
                delegate: Rectangle {
                    readonly property bool blank: modelData === "x" && !pad.cancelable
                    width: pad.keySize
                    height: Math.round(pad.keySize * 0.78)
                    visible: !blank
                    color: tap.pressed ? Theme.accent : Theme.tileOff
                    Text {
                        anchors.centerIn: parent
                        text: modelData === "x" ? "✕" : (modelData === "<" ? "⌫" : modelData)
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(Theme.fontLarge * 0.95)
                    }
                    TapHandler {
                        id: tap
                        onTapped: {
                            if (modelData === "x") pad.cancelled()
                            else if (modelData === "<") pad.backspace()
                            else pad.press(modelData)
                        }
                    }
                }
            }
        }

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: pad.keySize * 3 + pad.gap * 2
            height: Math.round(pad.keySize * 0.6)
            color: okTap.pressed ? Qt.darker(Theme.accent, 1.3) : Theme.accent
            Text {
                anchors.centerIn: parent
                text: qsTr("OK")
                color: "#ffffff"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
            }
            TapHandler { id: okTap; onTapped: pad.submit() }
        }
    }
}
