import QtQuick
import Caspian

CaspianApp {
    id: app
    heading: "فهرست کارها"
    property var tasks: Storage.load("tasks", [])

    function update(list) {
        tasks = list
        Storage.save("tasks", list)
    }
    function add() {
        const t = field.text.trim()
        if (!t)
            return
        update(tasks.concat([{ text: t, checked: false }]))
        field.clear()
    }

    TextField {
        id: field
        anchors { left: parent.left; right: addButton.left; rightMargin: app.u * 0.4; leftMargin: 0 }
        placeholder: "کار جدید…"
        onAccepted: app.add()
    }
    Button {
        id: addButton
        anchors.right: parent.right
        primary: true
        text: "افزودن"
        onClicked: app.add()
    }
    ItemList {
        anchors { left: parent.left; right: parent.right; top: field.bottom; bottom: hint.top; topMargin: app.u * 0.6 }
        model: app.tasks
        onTapped: (i) => {
            const list = app.tasks.slice()
            list[i] = { text: list[i].text, checked: !list[i].checked }
            app.update(list)
        }
        onHeld: (i) => app.update(app.tasks.filter((_, n) => n !== i))
    }
    Label {
        id: hint
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        color: "#808080"
        font.pixelSize: app.u * 0.65
        text: "لمس: انجام شد — نگه داشتن: حذف"
    }
}
