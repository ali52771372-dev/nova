// QuickNoteWidget - a short note, saved as you type (medium tile).
import QtQuick
import caspian.shell

Item {
    id: root
    anchors.fill: parent

    Text {
        visible: edit.text === "" && !edit.activeFocus
        x: Theme.smallSpacing * 1.5; y: Theme.smallSpacing * 1.5
        text: qsTr("Tap to write a note…")
        color: Theme.text; opacity: 0.6
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: Theme.smallSpacing * 1.5
        contentWidth: width
        contentHeight: edit.implicitHeight
        clip: true
        TextEdit {
            id: edit
            width: flick.width
            height: Math.max(implicitHeight, flick.height)
            wrapMode: TextEdit.Wrap
            color: Theme.text
            selectionColor: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            property bool loaded: false
            Component.onCompleted: { text = LiveTiles.loadQuickNote(); loaded = true }
            onTextChanged: if (loaded) save.restart()
            onActiveFocusChanged: if (!activeFocus && loaded) LiveTiles.saveQuickNote(text)
        }
    }
    Timer { id: save; interval: 800; onTriggered: LiveTiles.saveQuickNote(edit.text) }
}
