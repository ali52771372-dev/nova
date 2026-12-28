import QtQuick
import Caspian

// نمونه‌ی Db: جدول، درج، جستجو و به‌روزرسانی با SQLite
CaspianApp {
    id: app
    heading: "یادداشت‌ها در پایگاه داده"
    property var notes: []

    function load() {
        Db.run("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, text TEXT NOT NULL, done INTEGER NOT NULL DEFAULT 0)")
        notes = Db.query("SELECT id, text, done FROM notes ORDER BY id DESC")
    }
    function add() {
        const t = field.text.trim()
        if (!t)
            return
        Db.run("INSERT INTO notes (text) VALUES (?)", [t])
        field.clear()
        load()
    }
    Component.onCompleted: load()

    TextField {
        id: field
        anchors { left: parent.left; right: addButton.left; top: parent.top; rightMargin: app.u * 0.4 }
        placeholder: "یادداشت تازه…"
        onAccepted: app.add()
    }
    Button {
        id: addButton
        anchors { right: parent.right; top: parent.top }
        primary: true
        text: "افزودن"
        onClicked: app.add()
    }
    ItemList {
        anchors { left: parent.left; right: parent.right; top: field.bottom; bottom: parent.bottom; topMargin: app.u * 0.6 }
        model: app.notes.map(n => ({ text: n.text, checked: n.done === 1 }))
        onTapped: (i) => {
            const n = app.notes[i]
            Db.run("UPDATE notes SET done = ? WHERE id = ?", [n.done === 1 ? 0 : 1, n.id])
            app.load()
        }
        onHeld: (i) => {
            Db.run("DELETE FROM notes WHERE id = ?", [app.notes[i].id])
            app.load()
        }
    }
}
