// The window of every Caspian app: header, theme, Back button, pages.
//
//   CaspianApp {
//       title: "My app"
//       Button { text: "Next"; onClicked: app.push(secondPage) }
//   }
import QtQuick
import QtQuick.Window

Window {
    id: app
    visible: true
    width: 480
    height: 800
    minimumWidth: 280
    minimumHeight: 360
    color: Ui.dark ? "#000000" : "#ffffff"

    property string heading: App.name
    // return true if you handled Back yourself
    property var backHandler: null
    readonly property real u: Math.max(14, Math.min(40, Math.min(width / 20, height / 32)))
    readonly property int depth: stack.length
    default property alias content: home.data

    property var stack: []

    function push(component, properties) {
        const item = component.createObject(pages, properties || {})
        if (!item) {
            console.warn("push:", component.errorString())
            return null
        }
        item.width = Qt.binding(() => pages.width)
        item.height = Qt.binding(() => pages.height)
        stack = stack.concat([item])
        return item
    }
    function pop() {
        if (stack.length === 0)
            return
        const item = stack[stack.length - 1]
        stack = stack.slice(0, -1)
        item.destroy()
    }
    function back() {
        if (backHandler && backHandler())
            return
        if (stack.length > 0) {
            pop()
            return
        }
        showNormal()
        showMinimized()       // Back on the first page goes to Start
    }

    Binding { target: Ui; property: "unit"; value: app.u }
    Shortcut { sequences: ["Escape", "Back"]; onActivated: app.back() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Ui.rtl
        LayoutMirroring.childrenInherit: true

        Text {
            id: header
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: app.u }
            text: app.heading
            color: Ui.dark ? "#ffffff" : "#000000"
            font.pixelSize: app.u * 1.8
            font.weight: Font.Light
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignLeft   // mirrored to right for RTL apps
        }
        Item {
            id: pages
            anchors {
                left: parent.left; right: parent.right; top: header.bottom; bottom: parent.bottom
                leftMargin: app.u; rightMargin: app.u; topMargin: app.u * 0.6; bottomMargin: app.u * 0.6
            }
            Item {
                id: home
                anchors.fill: parent
                visible: app.stack.length === 0
            }
        }
    }
    // only the top page is visible
    onStackChanged: {
        for (let i = 0; i < stack.length; ++i)
            stack[i].visible = i === stack.length - 1
    }
}
