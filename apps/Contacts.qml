import QtQuick

AppBase {
    id: app
    backHandler: function () {
        if (mode === "edit") { mode = sel >= 0 ? "detail" : "list"; return true }
        if (mode === "detail") { mode = "list"; return true }
        return false
    }
    heading: "PEOPLE"
    subtitle: mode === "list" ? "contacts" : (mode === "detail" ? "contact" : "edit")
    maxContent: u * 34

    property var list: []
    property string mode: "list"        // list | detail | edit
    property int sel: -1
    property string note: ""
    property string query: ""
    readonly property var shown: {
        const q = query.toLowerCase()
        if (q.length === 0)
            return list
        return list.filter(function (c) {
            return c.name.toLowerCase().indexOf(q) >= 0
                   || String(c.number).toLowerCase().indexOf(q) >= 0
        })
    }
    function initials(name) {
        const parts = String(name).trim().split(/\s+/)
        let out = parts[0] ? parts[0][0] : "?"
        if (parts.length > 1 && parts[parts.length - 1][0])
            out += parts[parts.length - 1][0]
        return out.toUpperCase()
    }

    function reload() { list = Helper.loadContacts() }
    function persist() { Helper.saveContacts(list); reload() }
    function current() { return sel >= 0 && sel < list.length ? list[sel] : { name: "", number: "" } }
    function startEdit(index) {
        sel = index; mode = "edit"
        nameEd.text = current().name; numEd.text = current().number
        nameEd.forceActiveFocus()
    }
    function saveEdit() {
        const name = nameEd.text.replace(/\n/g, " ").trim()
        const number = numEd.text.replace(/[^0-9+*#]/g, "")
        if (name === "" || number === "") { note = "Name and number are required"; return }
        const copy = list.slice()
        if (sel >= 0 && sel < copy.length) copy[sel] = { name: name, number: number }
        else copy.push({ name: name, number: number })
        Helper.saveContacts(copy); reload()
        sel = -1; mode = "list"; note = ""
    }
    function removeCurrent() {
        const copy = list.slice(); copy.splice(sel, 1)
        Helper.saveContacts(copy); reload(); sel = -1; mode = "list"
    }
    Component.onCompleted: reload()
    Connections { target: Helper; function onCallResult(error) { app.note = error } }

    // ---- search
    Rectangle {
        id: searchBox
        visible: app.mode === "list"
        x: app.u; y: 0
        width: parent.width - app.u * 2
        height: app.u * 2.2
        color: app.panel
        TextInput {
            id: search
            anchors.fill: parent
            anchors.leftMargin: app.u * 0.6
            verticalAlignment: TextInput.AlignVCenter
            color: app.fg
            font.pixelSize: app.u * 0.9
            onTextChanged: app.query = text
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: search.text.length === 0
                text: qsTr("Search people or numbers")
                color: app.muted
                font.pixelSize: app.u * 0.9
            }
        }
    }

    ListView {
        id: people
        visible: app.mode === "list"
        anchors.top: searchBox.bottom
        anchors.topMargin: app.u * 0.5
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: app.u; anchors.rightMargin: app.u
        anchors.bottomMargin: app.u * 4
        clip: true; spacing: 2
        model: app.shown
        delegate: Rectangle {
            width: ListView.view.width; height: app.u * 3.2
            color: index % 2 === 0 ? app.panel : "transparent"
            // initials disc, the phone address-book look
            Rectangle {
                id: disc
                x: app.u * 0.4
                anchors.verticalCenter: parent.verticalCenter
                width: app.u * 2.2; height: width; radius: width / 2
                color: Qt.darker(app.accent, 1.0)
                Text {
                    anchors.centerIn: parent
                    text: app.initials(modelData.name)
                    color: "#ffffff"
                    font.pixelSize: app.u * 0.8
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: disc.x + disc.width + app.u * 0.6
                width: parent.width - x - app.u * 7
                Text { text: modelData.name; color: app.fg; font.pixelSize: app.u * 1.0; elide: Text.ElideRight; width: parent.width }
                Text { text: modelData.number; color: app.muted; font.pixelSize: app.u * 0.75 }
            }
            // one-tap call / message, no need to open the contact
            Row {
                anchors.right: parent.right
                anchors.rightMargin: app.u * 0.4
                anchors.verticalCenter: parent.verticalCenter
                spacing: app.u * 0.3
                Text {
                    text: "✆"; color: "#60a917"; font.pixelSize: app.u * 1.3
                    TapHandler { onTapped: Helper.call(modelData.number) }
                }
                Text {
                    text: "✉"; color: app.accent; font.pixelSize: app.u * 1.2
                    TapHandler { onTapped: Helper.openApp("sms", modelData.number) }
                }
            }
            MouseArea {
                anchors.fill: parent
                // the two glyphs sit above this area, so only the row body opens it
                onClicked: {
                    for (let i = 0; i < app.list.length; ++i)
                        if (app.list[i].number === modelData.number && app.list[i].name === modelData.name) {
                            app.sel = i
                            break
                        }
                    app.mode = "detail"
                    app.note = ""
                }
            }
        }
        Text {
            visible: app.shown.length === 0
            anchors.centerIn: parent
            text: app.query.length > 0 ? qsTr("Nobody matches “%1”").arg(app.query)
                                       : qsTr("No contacts yet — tap + to add one")
            color: app.muted
            font.pixelSize: app.u * 0.9
        }
    }
    CapButton {
        visible: app.mode === "list"
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: app.u
        width: app.u * 3; height: app.u * 3
        label: "+"; fontSize: app.u * 1.8; fill: app.accent
        onClicked: app.startEdit(-1)
    }

    // ---- detail
    Column {
        visible: app.mode === "detail"
        x: app.u; width: parent.width - app.u * 2; spacing: app.u
        Text { text: app.current().name; color: app.fg; font.pixelSize: app.u * 1.8; font.weight: Font.Light; width: parent.width; elide: Text.ElideRight }
        Text { text: app.current().number; color: app.muted; font.pixelSize: app.u * 1.1 }
        Text { visible: app.note !== ""; text: app.note; color: "#e51400"; font.pixelSize: app.u * 0.8; width: parent.width; wrapMode: Text.Wrap }
        Row {
            spacing: app.u * 0.6
            CapButton { width: app.u * 6; height: app.u * 2.6; label: "Call"; fill: "#60a917"; fontSize: app.u; onClicked: Helper.call(app.current().number) }
            CapButton { width: app.u * 6.5; height: app.u * 2.6; label: "Message"; fill: app.accent; fontSize: app.u; onClicked: Helper.openApp("sms", app.current().number) }
        }
        Row {
            spacing: app.u * 0.6
            CapButton { width: app.u * 4.5; height: app.u * 2.4; label: "Back"; fill: app.key; ink: app.fg; fontSize: app.u * 0.9; onClicked: app.mode = "list" }
            CapButton { width: app.u * 4.5; height: app.u * 2.4; label: "Edit"; fill: app.key; ink: app.fg; fontSize: app.u * 0.9; onClicked: app.startEdit(app.sel) }
            CapButton { width: app.u * 4.5; height: app.u * 2.4; label: "Delete"; fill: "#e51400"; fontSize: app.u * 0.9; onClicked: app.removeCurrent() }
        }
    }

    // ---- edit
    Column {
        visible: app.mode === "edit"
        x: app.u; width: parent.width - app.u * 2; spacing: app.u * 0.6
        Text { text: "Name"; color: app.muted; font.pixelSize: app.u * 0.8 }
        Rectangle {
            width: parent.width; height: app.u * 2.6; color: app.panel
            TextEdit { id: nameEd; anchors.fill: parent; anchors.margins: app.u * 0.6; color: app.fg; font.pixelSize: app.u; KeyNavigation.tab: numEd }
        }
        Text { text: "Phone number"; color: app.muted; font.pixelSize: app.u * 0.8 }
        Rectangle {
            width: parent.width; height: app.u * 2.6; color: app.panel
            TextEdit { id: numEd; anchors.fill: parent; anchors.margins: app.u * 0.6; color: app.fg; font.pixelSize: app.u; inputMethodHints: Qt.ImhDialableCharactersOnly }
        }
        Text { visible: app.note !== ""; text: app.note; color: "#e51400"; font.pixelSize: app.u * 0.8 }
        Row {
            spacing: app.u * 0.6
            CapButton { width: app.u * 6; height: app.u * 2.4; label: "Cancel"; fill: app.key; ink: app.fg; fontSize: app.u * 0.9; onClicked: { app.mode = app.sel >= 0 ? "detail" : "list"; app.note = "" } }
            CapButton { width: app.u * 6; height: app.u * 2.4; label: "Save"; fill: app.accent; fontSize: app.u * 0.9; onClicked: app.saveEdit() }
        }
    }
}
