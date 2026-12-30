import QtQuick
import Caspian

CaspianApp {
    id: app
    heading: "Install app"
    property string state_: "ask"      // ask | busy | done | failed
    property string message: Setup.error
    readonly property string signature: Setup.info.signature || "none"
    readonly property string publisher: Setup.info.publisher || ""
    readonly property var names: ({
        "files": "Read and change your files",
        "network": "Use the internet",
        "notifications": "Show notifications",
        "backend": "Run Python/C++ code with your full user access"
    })

    Connections {
        target: Setup
        function onFinished(ok, msg) {
            app.message = msg
            app.state_ = ok ? "done" : "failed"
        }
    }
    Column {
        width: parent.width
        spacing: app.u * 0.7
        Label {
            width: parent.width
            font.pixelSize: app.u * 1.3
            text: Setup.error ? "This package cannot be installed"
                              : (Setup.info.name + "  " + Setup.info.version)
        }
        Label {
            width: parent.width
            visible: !Setup.error
            text: {
                const p = Setup.info.permissions || []
                return p.length ? "Permissions:\n" + p.map(x => "• " + (app.names[x] || x)).join("\n")
                                : "This app needs no special permissions."
            }
        }
        Label {
            width: parent.width
            visible: !Setup.error
            font.pixelSize: app.u * 0.75
            color: app.signature === "trusted" ? "#2fa866"
                 : app.signature === "invalid" ? "#ff6b6b" : "#e0a000"
            text: app.signature === "trusted" ? "Signed by \"" + app.publisher + "\" and trusted by you."
                : app.signature === "unknown" ? "Signed by \"" + app.publisher + "\", which is not in your trusted publishers list."
                : app.signature === "invalid" ? "Invalid signature: the package was changed or is fake, so it will not be installed."
                : "This package is not signed. Install it only if you trust its author."
        }
        Label {
            width: parent.width
            visible: !Setup.error && app.state_ === "ask" && app.signature !== "invalid"
            text: "Only install apps whose authors you trust."
            color: "#808080"
            font.pixelSize: app.u * 0.7
        }
        Label {
            width: parent.width
            text: app.state_ === "busy" ? "Installing…"
                : app.state_ === "done" ? "Installed. Its icon is in the app list."
                : app.message
        }
        Button {
            width: parent.width
            primary: true
            visible: !Setup.error && app.state_ === "ask" && app.signature !== "invalid"
            text: "Install"
            onClicked: { app.state_ = "busy"; Setup.install(app.signature !== "trusted") }
        }
        Button {
            width: parent.width
            visible: app.state_ !== "busy"
            text: app.state_ === "ask" && !Setup.error && app.signature !== "invalid" ? "Cancel" : "Close"
            onClicked: Qt.quit()
        }
    }
}
