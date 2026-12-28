// Files.qml - caspian-apps file manager: shortcuts, breadcrumb, search, sort.
//
// Read-only by design on the phone image: you can browse and open, and the
// destructive actions stay in the desktop tools. What 2.0 adds is the part a
// phone actually needs - jump to Pictures/Music/Videos/Downloads in one tap,
// find a file by name, and sort by what you are looking for.
import QtQuick

AppBase {
    id: app
    backHandler: function () {
        if (path !== Helper.home() && path !== "/") { up(); return true }
        return false
    }
    heading: "FILES"
    subtitle: path === "/" ? "/" : path.split("/").pop()
    maxContent: u * 44

    property string path: Helper.home()
    property bool hidden: false
    property bool showPlaces: true
    property string query: ""
    property int sortMode: 0                  // 0 name, 1 size, 2 type
    readonly property var places: Helper.places()
    readonly property var entries: {
        const all = Helper.list(path, hidden)
        const q = query.toLowerCase()
        const out = q.length === 0 ? all : all.filter(function (e) {
            return e.name.toLowerCase().indexOf(q) >= 0
        })
        const sorted = out.slice()
        sorted.sort(function (a, b) {
            if (a.isDir !== b.isDir)
                return a.isDir ? -1 : 1
            if (sortMode === 2) {
                const ea = a.name.split(".").pop(), eb = b.name.split(".").pop()
                if (ea !== eb)
                    return ea.localeCompare(eb)
            }
            return a.name.localeCompare(b.name)
        })
        return sorted
    }

    function go(p) { path = p; query = ""; showPlaces = false }
    function up() { path = Helper.parentOf(path) }
    readonly property string crumbs: path.replace(Helper.home(), "~")

    // ---- places
    Row {
        id: placeRow
        visible: app.showPlaces
        x: app.u
        width: parent.width - app.u * 2
        spacing: app.u * 0.4
        Repeater {
            model: app.places
            Rectangle {
                width: Math.min(app.u * 8, (placeRow.width - placeRow.spacing * 4) / 5)
                height: app.u * 3.2
                color: placeTap.pressed ? app.accent : app.panel
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 4
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData.name
                    color: app.fg
                    font.pixelSize: app.u * 0.72
                    elide: Text.ElideRight
                }
                TapHandler { id: placeTap; onTapped: app.go(modelData.path) }
            }
        }
    }

    // ---- toolbar: up, crumb, sort
    Row {
        id: bar
        anchors.top: app.showPlaces ? placeRow.bottom : parent.top
        anchors.topMargin: app.u * 0.5
        x: app.u
        width: parent.width - app.u * 2
        height: app.u * 2.4
        spacing: app.u * 0.4
        CapButton {
            width: app.u * 3; height: parent.height
            label: "↑"; fill: app.key; ink: app.fg; fontSize: app.u
            onClicked: app.up()
        }
        Text {
            width: parent.width - app.u * 11
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            text: app.crumbs
            color: app.muted
            font.pixelSize: app.u * 0.75
            elide: Text.ElideMiddle
        }
        CapButton {
            width: app.u * 4; height: parent.height
            label: app.sortMode === 0 ? "A→Z" : (app.sortMode === 1 ? "size" : "type")
            fill: app.key; ink: app.fg; fontSize: app.u * 0.7
            onClicked: app.sortMode = (app.sortMode + 1) % 3
        }
        CapButton {
            width: app.u * 3; height: parent.height
            label: app.hidden ? "•" : "◦"
            fill: app.key; ink: app.fg; fontSize: app.u
            onClicked: app.hidden = !app.hidden
        }
    }

    // ---- search
    Rectangle {
        id: searchBox
        anchors.top: bar.bottom
        anchors.topMargin: app.u * 0.4
        x: app.u
        width: parent.width - app.u * 2
        height: app.u * 2.1
        color: app.panel
        TextInput {
            id: field
            anchors.fill: parent
            anchors.leftMargin: app.u * 0.6
            verticalAlignment: TextInput.AlignVCenter
            color: app.fg
            font.pixelSize: app.u * 0.85
            onTextChanged: app.query = text
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: field.text.length === 0
                text: qsTr("Filter this folder")
                color: app.muted
                font.pixelSize: app.u * 0.85
            }
        }
    }

    ListView {
        anchors.top: searchBox.bottom
        anchors.topMargin: app.u * 0.3
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        clip: true
        spacing: 1
        model: app.entries
        delegate: Rectangle {
            width: ListView.view.width
            height: app.u * 2.5
            color: rowArea.pressed ? Qt.rgba(1, 1, 1, 0.08)
                 : (index % 2 === 0 ? app.panel : "transparent")
            Text {
                x: app.u * 0.5
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width * 0.5
                text: (modelData.isDir ? "▸ " : "  ") + modelData.name
                elide: Text.ElideMiddle
                color: modelData.isDir ? app.accent : app.fg
                font.pixelSize: app.u * 0.88
            }
            Text {
                anchors.right: parent.right
                anchors.rightMargin: app.u * 0.5
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.size
                color: app.muted
                font.pixelSize: app.u * 0.7
            }
            MouseArea {
                id: rowArea
                anchors.fill: parent
                onClicked: {
                    if (modelData.isDir)
                        app.go(modelData.path)
                    else if (modelData.path.toLowerCase().endsWith(".capp"))
                        Helper.installPackage(modelData.path)
                    else if (modelData.path.toLowerCase().endsWith(".apk"))
                        app.reviewApk(modelData.path)
                    else
                        Helper.openPath(modelData.path)
                }
            }
        }
        Text {
            visible: app.entries.length === 0
            anchors.centerIn: parent
            width: parent.width * 0.8
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: app.query.length > 0 ? qsTr("Nothing matches “%1”").arg(app.query)
                                       : qsTr("This folder is empty")
            color: app.muted
            font.pixelSize: app.u * 0.9
        }
    }

    // ---- system packages (.apk): show what they change, then ask ------
    property var apkInfo: null            // from Helper.inspectApk, null when no sheet
    property string apkPath: ""
    property bool apkBusy: false
    property bool apkNeedsUntrusted: false
    property string apkResult: ""

    function reviewApk(p) {
        apkPath = p
        apkResult = ""
        apkNeedsUntrusted = false
        apkInfo = Helper.inspectApk(p)
    }
    function closeApk() {
        if (apkBusy)
            return
        apkInfo = null
        apkPath = ""
        apkNeedsUntrusted = false
        apkResult = ""
    }
    function installApk(untrusted) {
        apkBusy = true
        apkResult = ""
        Helper.installApk(apkPath, untrusted)
    }

    Connections {
        target: Helper
        function onApkFinished(code, message) {
            app.apkBusy = false
            if (code === 0) {
                app.apkNeedsUntrusted = false
                app.apkResult = qsTr("Installed. Restart the shell to see new system changes.")
            } else if (code === 3) {
                app.apkNeedsUntrusted = true
                app.apkResult = qsTr("This package is not signed by a trusted key.")
            } else {
                app.apkResult = message
            }
        }
    }

    Rectangle {
        id: apkSheet
        anchors.fill: parent
        visible: app.apkInfo !== null
        color: Qt.rgba(0, 0, 0, 0.7)
        z: 50
        MouseArea { anchors.fill: parent }   // taps do not reach the list behind

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.92, app.u * 40)
            height: sheetCol.implicitHeight + app.u * 2
            color: app.bg
            border.color: app.muted
            border.width: 1

            Column {
                id: sheetCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: app.u
                spacing: app.u * 0.5

                Text {
                    width: parent.width
                    text: qsTr("Install system package?")
                    color: app.fg
                    font.bold: true
                    font.pixelSize: app.u * 1.0
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && !app.apkInfo.ok
                    text: qsTr("This file is not a valid package.")
                    color: "#ff6b6b"
                    font.pixelSize: app.u * 0.8
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && app.apkInfo.ok
                    text: app.apkInfo ? app.apkInfo.name + "  " + app.apkInfo.version : ""
                    color: app.fg
                    font.pixelSize: app.u * 0.85
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && app.apkInfo.ok && app.apkInfo.desc !== ""
                    text: app.apkInfo ? app.apkInfo.desc : ""
                    color: app.muted
                    font.pixelSize: app.u * 0.7
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && app.apkInfo.ok
                    text: app.apkInfo ? qsTr("Writes %1 files into system folders (/usr, /etc, /lib and similar).").arg(app.apkInfo.systemCount) : ""
                    color: app.accent
                    font.pixelSize: app.u * 0.75
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && app.apkInfo.ok && app.apkInfo.systemSample.length > 0
                    text: app.apkInfo ? app.apkInfo.systemSample.join("\n") : ""
                    color: app.muted
                    font.family: "monospace"
                    font.pixelSize: app.u * 0.6
                    wrapMode: Text.WrapAnywhere
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && app.apkInfo.ok && app.apkInfo.scripts.length > 0
                    text: qsTr("This package runs install scripts as root.")
                    color: app.accent
                    font.pixelSize: app.u * 0.75
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkInfo !== null && app.apkInfo.ok
                    text: app.apkInfo && app.apkInfo.signed ? qsTr("Signed package.")
                                                             : qsTr("NOT signed: it can change anything on this system.")
                    color: app.apkInfo && app.apkInfo.signed ? app.muted : "#ff6b6b"
                    font.pixelSize: app.u * 0.75
                    wrapMode: Text.WordWrap
                }
                Text {
                    width: parent.width
                    visible: app.apkResult.length > 0
                    text: app.apkResult
                    color: app.fg
                    font.pixelSize: app.u * 0.7
                    wrapMode: Text.WordWrap
                }
                Row {
                    spacing: app.u * 0.6
                    Rectangle {
                        width: app.u * 7
                        height: app.u * 2.4
                        color: app.panel
                        Text { anchors.centerIn: parent; text: qsTr("Close"); color: app.fg; font.pixelSize: app.u * 0.8 }
                        MouseArea { anchors.fill: parent; enabled: !app.apkBusy; onClicked: app.closeApk() }
                    }
                    Rectangle {
                        width: app.u * 9
                        height: app.u * 2.4
                        visible: app.apkInfo !== null && app.apkInfo.ok && !app.apkNeedsUntrusted
                        enabled: !app.apkBusy
                        color: app.accent
                        Text {
                            anchors.centerIn: parent
                            text: app.apkBusy ? qsTr("Installing…") : qsTr("Install")
                            color: "#000000"
                            font.pixelSize: app.u * 0.8
                        }
                        MouseArea { anchors.fill: parent; enabled: !app.apkBusy; onClicked: app.installApk(false) }
                    }
                    Rectangle {
                        width: app.u * 14
                        height: app.u * 2.4
                        visible: app.apkNeedsUntrusted
                        enabled: !app.apkBusy
                        color: "#b33a3a"
                        Text {
                            anchors.centerIn: parent
                            text: qsTr("Install anyway")
                            color: "#ffffff"
                            font.pixelSize: app.u * 0.8
                        }
                        MouseArea { anchors.fill: parent; enabled: !app.apkBusy; onClicked: app.installApk(true) }
                    }
                }
            }
        }
    }
}
