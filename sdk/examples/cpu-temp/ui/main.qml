import QtQuick
import Caspian

CaspianApp {
    id: app
    property string result: "…"

    function refresh() {
        Backend.call("cpu_temp", [], (value, error) => {
            app.result = error ? "حسگر دما در دسترس نیست" : value + " °C"
        })
    }
    Component.onCompleted: refresh()

    Column {
        anchors.centerIn: parent
        width: parent.width
        spacing: app.u
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: app.u * 2
            text: app.result
        }
        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            primary: true
            text: "تازه‌سازی"
            onClicked: app.refresh()
        }
    }
}
