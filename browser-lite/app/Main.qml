import QtQuick
import QtQuick.Window

// Plain Qt Quick (no QtQuick.Controls), in the flat black style of the shell.
Window {
    id: win
    width: 480
    height: 800
    visible: true
    color: "#000000"
    title: Browser.title.length > 0 ? Browser.title : "Browser"

    FontLoader { id: regular; source: Browser.fontUrl }

    // ---- address bar ----
    Rectangle {
        id: bar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 52
        color: "#1f1f1f"

        Row {
            id: navRow
            anchors { left: parent.left; verticalCenter: parent.verticalCenter; leftMargin: 4 }
            spacing: 0
            NavButton { glyph: "\u2039"; enabled: Browser.canBack; onTapped: Browser.back() }
            NavButton { glyph: "\u203A"; enabled: Browser.canForward; onTapped: Browser.forward() }
            NavButton { glyph: "\u21BB"; enabled: !Browser.loading; onTapped: Browser.reload() }
        }

        Rectangle {
            anchors {
                left: navRow.right; right: parent.right; top: parent.top
                bottom: parent.bottom; margins: 8; leftMargin: 6
            }
            radius: height / 2
            color: "#2b2b2b"

            TextInput {
                id: addressInput
                anchors { fill: parent; leftMargin: 16; rightMargin: 16 }
                verticalAlignment: TextInput.AlignVCenter
                color: "#ffffff"
                font.family: regular.name
                font.pixelSize: 18
                selectByMouse: true
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase
                text: Browser.address
                onAccepted: { Browser.navigate(text); focus = false }
                Text {
                    visible: addressInput.text.length === 0
                    text: "Search or address"
                    color: "#777777"
                    font: addressInput.font
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    // ---- page ----
    Flickable {
        id: view
        anchors { left: parent.left; right: parent.right; top: bar.bottom; bottom: status.top }
        clip: true
        contentWidth: width
        contentHeight: Math.max(Browser.pageHeight, height)
        boundsBehavior: Flickable.StopAtBounds
        onWidthChanged: Browser.relayout(Math.round(width))

        Item {
            id: page
            width: view.width
            height: Math.max(Browser.pageHeight, view.height)

            // Pages are drawn on white, as in every browser, unless they paint their own background.
            Rectangle {
                anchors.fill: parent
                color: "#ffffff"
            }

            Repeater {
                model: Browser.rects
                Rectangle {
                    x: modelData.x; y: modelData.y
                    width: modelData.w; height: modelData.h
                    color: modelData.c
                }
            }

            Repeater {
                model: Browser.images
                Image {
                    x: modelData.x; y: modelData.y
                    width: modelData.w; height: modelData.h
                    source: modelData.src
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }
            }

            Repeater {
                model: Browser.texts
                Text {
                    x: modelData.x; y: modelData.y
                    width: modelData.w; height: modelData.h
                    text: modelData.s
                    color: modelData.c
                    font.family: regular.name
                    font.pixelSize: modelData.size
                    font.bold: modelData.bold
                    font.italic: modelData.italic
                    font.underline: modelData.underline
                    wrapMode: Text.NoWrap
                    verticalAlignment: Text.AlignTop
                    horizontalAlignment: modelData.rtl ? Text.AlignRight : Text.AlignLeft
                }
            }

            // Taps reach the engine, which finds the link under the finger.
            MouseArea {
                anchors.fill: parent
                onClicked: (mouse) => Browser.clickAt(mouse.x, mouse.y)
            }
        }
    }

    // ---- status line: loading, errors ----
    Rectangle {
        id: status
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: visible ? 40 : 0
        visible: Browser.loading || Browser.error.length > 0
        color: Browser.error.length > 0 ? "#3a1212" : "#111111"

        Text {
            anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            color: "#ffffff"
            font.family: regular.name
            font.pixelSize: 15
            text: Browser.error.length > 0 ? Browser.error : "Loading\u2026"
        }
    }

    // A nav button: a glyph inside a tap target of at least 40 px.
    component NavButton: Item {
        id: nav
        property string glyph
        signal tapped()
        width: 44; height: 44
        opacity: enabled ? 1 : 0.35
        Text {
            anchors.centerIn: parent
            text: nav.glyph
            color: "#ffffff"
            font.family: regular.name
            font.pixelSize: 24
        }
        MouseArea { anchors.fill: parent; enabled: nav.enabled; onClicked: nav.tapped() }
    }
}
