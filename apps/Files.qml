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
}
