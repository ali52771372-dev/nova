// Notes.qml - caspian-apps notes: plain-text notes with a real list (title,
// snippet, date), search, autosave and a delete that asks once.
import QtQuick

AppBase {
    id: app
    backHandler: function () {
        if (current !== "") { closeNote(); return true }
        return false
    }
    heading: "PRODUCTIVITY"
    subtitle: current === "" ? "notes" : "edit"
    maxContent: u * 40

    property string current: ""
    property var notes: []
    property string query: ""
    property bool loading: false
    property bool confirmingDelete: false

    function refresh() { notes = Helper.noteIndex(query) }
    function openNote(id) {
        loading = true
        current = id
        editor.text = Helper.readNote(id)
        loading = false
        editor.forceActiveFocus()
    }
    function saveNow() {
        if (current === "")
            return
        if (editor.text.trim() === "")
            Helper.removeNote(current)
        else
            Helper.writeNote(current, editor.text)
    }
    function newNote() {
        saveNow()
        const id = Helper.newNoteId()
        Helper.writeNote(id, "")
        openNote(id)
    }
    function closeNote() {
        saveNow()
        current = ""
        confirmingDelete = false
        refresh()
    }
    function deleteCurrent() {
        Helper.removeNote(current)
        current = ""
        confirmingDelete = false
        refresh()
    }
    readonly property int words: editor.text.length === 0 ? 0
        : editor.text.trim().split(/\s+/).length

    Component.onCompleted: refresh()
    onClosing: closeNote()

    // ---- search
    Rectangle {
        id: searchBox
        visible: app.current === ""
        x: app.u; y: 0
        width: parent.width - app.u * 2
        height: app.u * 2.2
        color: app.panel
        TextInput {
            id: search
            anchors.fill: parent
            anchors.leftMargin: app.u * 0.7
            anchors.rightMargin: app.u * 0.7
            verticalAlignment: TextInput.AlignVCenter
            color: app.fg
            font.pixelSize: app.u * 0.95
            onTextChanged: { app.query = text; app.refresh() }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: search.text.length === 0
                text: qsTr("Search notes")
                color: app.muted
                font.pixelSize: app.u * 0.95
            }
        }
    }

    // ---- list
    ListView {
        visible: app.current === ""
        anchors.top: searchBox.bottom
        anchors.topMargin: app.u * 0.5
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        anchors.bottomMargin: app.u * 4
        clip: true
        spacing: 2
        model: app.notes
        delegate: Rectangle {
            width: ListView.view.width
            height: app.u * 3.4
            color: index % 2 === 0 ? app.panel : "transparent"
            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: app.u * 0.4
                width: parent.width - app.u * 0.8
                spacing: 2
                Text {
                    width: parent.width
                    text: modelData.title
                    color: app.fg
                    font.pixelSize: app.u * 1.0
                    elide: Text.ElideRight
                }
                Row {
                    width: parent.width
                    spacing: app.u * 0.6
                    Text {
                        text: modelData.modified
                        color: app.muted
                        font.pixelSize: app.u * 0.7
                    }
                    Text {
                        text: modelData.words + qsTr(" words")
                        color: app.muted
                        font.pixelSize: app.u * 0.7
                    }
                }
            }
            MouseArea { anchors.fill: parent; onClicked: app.openNote(modelData.id) }
        }
        Text {
            visible: app.notes.length === 0
            anchors.centerIn: parent
            text: app.query.length > 0 ? qsTr("No note contains “%1”").arg(app.query)
                                       : qsTr("No notes yet — tap + to write one")
            color: app.muted
            font.pixelSize: app.u * 0.9
        }
    }
    CapButton {
        visible: app.current === ""
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: app.u
        width: app.u * 3; height: app.u * 3
        label: "+"
        fontSize: app.u * 1.8
        fill: app.accent
        onClicked: app.newNote()
    }

    // ---- editor
    Flickable {
        id: flick
        visible: app.current !== ""
        anchors.fill: parent
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        anchors.bottomMargin: app.u * 5
        contentWidth: width
        contentHeight: Math.max(editor.implicitHeight, height)
        clip: true
        TextEdit {
            id: editor
            width: flick.width
            height: flick.contentHeight
            wrapMode: TextEdit.Wrap
            color: app.fg
            selectionColor: app.accent
            selectedTextColor: "#ffffff"
            font.pixelSize: app.u * 1.0
            onTextChanged: if (!app.loading && app.current !== "") saveTimer.restart()
        }
    }
    Timer { id: saveTimer; interval: 700; onTriggered: app.saveNow() }

    Text {
        visible: app.current !== ""
        anchors.left: parent.left
        anchors.leftMargin: app.u
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u * 1.1
        text: app.words + qsTr(" words · saved automatically")
        color: app.muted
        font.pixelSize: app.u * 0.7
    }
    Row {
        visible: app.current !== ""
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: app.u
        spacing: app.u
        CapButton {
            width: app.u * 6; height: app.u * 2.4
            label: qsTr("Done"); fill: app.accent; fontSize: app.u * 0.9
            onClicked: app.closeNote()
        }
        CapButton {
            width: app.u * 6; height: app.u * 2.4
            label: qsTr("Delete"); fill: app.key; ink: app.fg; fontSize: app.u * 0.9
            onClicked: app.confirmingDelete = true
        }
    }

    // delete asks once - losing a note to a fat finger is unforgivable
    Rectangle {
        visible: app.confirmingDelete
        z: 20
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.55)
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(app.width - app.u * 3, app.u * 26)
            height: app.u * 8
            color: app.panel
            Column {
                anchors.centerIn: parent
                spacing: app.u * 0.6
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Delete this note?")
                    color: app.fg
                    font.pixelSize: app.u * 1.0
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: app.u * 0.6
                    CapButton {
                        width: app.u * 7; height: app.u * 2.4
                        label: qsTr("Delete"); fill: "#e51400"; fontSize: app.u * 0.85
                        onClicked: app.deleteCurrent()
                    }
                    CapButton {
                        width: app.u * 7; height: app.u * 2.4
                        label: qsTr("Keep"); fill: app.key; ink: app.fg; fontSize: app.u * 0.85
                        onClicked: app.confirmingDelete = false
                    }
                }
            }
        }
    }
}
