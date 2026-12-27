import QtQuick
import Caspian

CaspianApp {
    id: app
    property string result: ""

    Column {
        anchors.centerIn: parent
        spacing: app.u
        Button {
            text: "Count primes below 200000"
            primary: true
            onClicked: Backend.call("primes", [200000], (n, error) => app.result = error || n)
        }
        Label { text: app.result; font.pixelSize: app.u * 2 }
    }
}
