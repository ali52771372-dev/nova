import QtQuick
import Caspian

CaspianApp {
    id: app
    property int count: Storage.load("count", 0)

    function add() {                       // JavaScript
        count += 1
        Storage.save("count", count)
    }

    Column {
        anchors.centerIn: parent
        spacing: app.u
        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            font.pixelSize: app.u * 4
            text: app.count
        }
        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            primary: true
            text: "اضافه کن"
            onClicked: app.add()
        }
    }
}
