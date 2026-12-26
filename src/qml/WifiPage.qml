// WifiPage.qml - pick and join Wi-Fi networks without leaving the shell.
// Backed by NetworkManager through NetworkService (nmcli).
import QtQuick
import QtQuick.Controls
import caspian.shell

Rectangle {
    id: page

    color: Theme.background

    property string selectedSsid: ""
    property bool selectedSecure: false
    property bool selectedKnown: false
    property bool selectedActive: false
    property bool askPassword: false
    property string status: ""

    component FlatButton: Rectangle {
        property alias text: lbl.text
        signal clicked()
        height: Math.round(Theme.touchTarget * 1.0)
        color: btnTap.pressed ? Theme.accent : Theme.tileOff
        Text {
            id: lbl
            anchors.centerIn: parent
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
        }
        TapHandler { id: btnTap; onTapped: parent.clicked() }
    }

    MouseArea { anchors.fill: parent }

    onVisibleChanged: {
        if (visible) {
            status = ""
            selectedSsid = ""
            askPassword = false
            SystemControl.refresh()
            NetworkService.scan()
        }
    }

    Connections {
        target: NetworkService
        function onConnectFinished(ok, ssid, message) {
            if (ok) {
                page.status = qsTr("Connected to %1").arg(ssid)
                page.selectedSsid = ""
                page.askPassword = false
            } else {
                page.status = message
                page.askPassword = page.selectedSecure
            }
            passwordField.text = ""
        }
    }
    Connections {
        target: SystemControl
        function onStateChanged() { wifiSwitch.checked = SystemControl.wifiEnabled }
    }

    function select(n) {
        selectedSsid = n.ssid
        selectedSecure = n.secure
        selectedKnown = n.known
        selectedActive = n.active
        askPassword = n.secure && !n.known && !n.active
        status = ""
        passwordField.text = ""
        if (askPassword)
            Qt.callLater(function () { passwordField.forceActiveFocus() })
    }

    function connectNow() {
        if (askPassword && passwordField.text.length === 0) {
            status = qsTr("Enter the network password")
            return
        }
        status = qsTr("Connecting…")
        NetworkService.connectTo(selectedSsid, askPassword ? passwordField.text : "")
    }

    Column {
        id: header
        x: Theme.largeSpacing
        width: parent.width - Theme.largeSpacing * 2
        spacing: Theme.smallSpacing
        Item { width: 1; height: Theme.smallSpacing }
        Text {
            text: qsTr("NETWORK")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.letterSpacing: 1
        }
        Text {
            text: qsTr("wi-fi")
            color: Theme.text
            font.family: Theme.fontFamily
            font.weight: Font.Light
            font.pixelSize: Theme.fontLarge * 1.6
        }
        ToggleSwitch {
            id: wifiSwitch
            width: parent.width
            label: qsTr("Wi-Fi")
            checked: SystemControl.wifiEnabled
            onToggled: SystemControl.toggleWifi()
        }
        Text {
            width: parent.width
            visible: !NetworkService.available
            wrapMode: Text.WordWrap
            text: qsTr("NetworkManager (nmcli) is not installed.")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
        Text {
            width: parent.width
            visible: NetworkService.available
            text: NetworkService.scanning ? qsTr("Searching for networks…")
                                           : (page.status !== "" ? page.status : qsTr("Available networks"))
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
        }
    }

    ListView {
        id: list
        anchors.top: header.bottom
        anchors.topMargin: Theme.smallSpacing
        anchors.bottom: sheet.visible ? sheet.top : parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.largeSpacing
        anchors.rightMargin: Theme.largeSpacing
        clip: true
        spacing: 2
        model: SystemControl.wifiEnabled ? NetworkService.networks : []

        delegate: Rectangle {
            id: netRow
            property var net: modelData
            width: ListView.view.width
            height: Math.round(Theme.touchTarget * 1.3)
            color: modelData.ssid === page.selectedSsid ? Theme.tileOff : Theme.panel

            Row {
                id: bars
                anchors.left: parent.left
                anchors.leftMargin: Theme.largeSpacing
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2
                height: Math.round(Theme.fontMedium * 0.9)
                Repeater {
                    model: 4
                    Rectangle {
                        width: Math.max(3, Math.round(Theme.fontMedium * 0.2))
                        height: Math.round(bars.height * (index + 1) / 4)
                        anchors.bottom: parent.bottom
                        color: index < netRow.net.bars ? Theme.text : Theme.border
                    }
                }
            }
            Column {
                anchors.left: bars.right
                anchors.leftMargin: Theme.largeSpacing
                anchors.right: lockGlyph.left
                anchors.rightMargin: Theme.smallSpacing
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    width: parent.width
                    text: modelData.ssid
                    elide: Text.ElideRight
                    color: modelData.active ? Theme.accent : Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMedium
                }
                Text {
                    width: parent.width
                    text: modelData.active ? qsTr("Connected")
                          : (modelData.known ? qsTr("Saved")
                             : (modelData.secure ? modelData.security : qsTr("Open")))
                    elide: Text.ElideRight
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                }
            }
            Text {
                id: lockGlyph
                anchors.right: parent.right
                anchors.rightMargin: Theme.largeSpacing
                anchors.verticalCenter: parent.verticalCenter
                visible: modelData.secure
                text: "🔒"
                color: Theme.textMuted
                font.pixelSize: Theme.fontMedium
            }
            TapHandler { onTapped: page.select(modelData) }
        }
    }

    // ---- bottom sheet for the selected network
    Rectangle {
        id: sheet
        visible: page.selectedSsid !== ""
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: sheetCol.height + Theme.largeSpacing * 2
        color: Theme.panel
        Rectangle { width: parent.width; height: 2; color: Theme.accent }

        Column {
            id: sheetCol
            x: Theme.largeSpacing
            y: Theme.largeSpacing
            width: parent.width - Theme.largeSpacing * 2
            spacing: Theme.smallSpacing * 2

            Text {
                width: parent.width
                text: page.selectedSsid
                elide: Text.ElideRight
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLarge
                font.weight: Font.Light
            }
            TextField {
                id: passwordField
                visible: page.askPassword
                width: parent.width
                height: Math.round(Theme.touchTarget * 0.9)
                placeholderText: qsTr("Password")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                                  | Qt.ImhNoAutoUppercase
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
                color: "#000000"
                placeholderTextColor: "#6d6d6d"
                background: Rectangle {
                    color: "#ffffff"
                    border.width: 2
                    border.color: Theme.accent
                }
                onAccepted: page.connectNow()
            }
            Row {
                width: parent.width
                spacing: Theme.smallSpacing
                readonly property int n: 1 + (page.selectedKnown ? 1 : 0) + 1
                FlatButton {
                    width: (parent.width - parent.spacing * (parent.n - 1)) / parent.n
                    text: qsTr("Cancel")
                    onClicked: { page.selectedSsid = ""; page.askPassword = false }
                }
                FlatButton {
                    visible: page.selectedKnown
                    width: (parent.width - parent.spacing * (parent.n - 1)) / parent.n
                    text: qsTr("Forget")
                    onClicked: { NetworkService.forget(page.selectedSsid); page.selectedSsid = "" }
                }
                FlatButton {
                    enabled: !NetworkService.busy
                    opacity: enabled ? 1 : 0.5
                    width: (parent.width - parent.spacing * (parent.n - 1)) / parent.n
                    text: page.selectedActive ? qsTr("Disconnect") : qsTr("Connect")
                    onClicked: {
                        if (page.selectedActive) {
                            NetworkService.disconnectActive()
                            page.selectedSsid = ""
                        } else {
                            page.connectNow()
                        }
                    }
                }
            }
        }
    }
}
