// AllAppsList.qml - alphabetical app list, Caspian style.
//
// * section letters in an accent-outlined box; tap one -> JumpList grid
// * app rows: accent square with the white glyph + name
// * long-press a row -> "Pin to Start" / "Unpin from Start"
// The ListView is reuseItems-enabled: 300 apps cost a handful of delegates.
//
// Rows are plain JS objects (the C++ model's rows plus synthetic
// {"type":"header"} rows), so delegates read modelData.<key>.
import QtQuick
import QtQuick.Controls
import caspian.shell

Item {
    id: appsRoot

    property var appsModel: null
    property string searchQuery: ""
    property var tilesModel: null
    signal launchRequested(string desktopId)
    signal pinRequested(string appId, string name, string icon)
    signal unpinRequested(string appId)

    readonly property bool jumpVisible: jumpList.visible
    function closeJumpList() { jumpList.close() }
    function openJumpList() { if (sectionRows.length > 0) jumpList.open() }

    readonly property var filtered: {
        const rows = []
        if (!appsModel)
            return rows
        const q = searchQuery.toLowerCase()
        let lastSection = ""
        for (let i = 0; i < appsModel.count; ++i) {
            const item = appsModel.get(i)
            if (q.length > 0 && item.name.toLowerCase().indexOf(q) < 0)
                continue
            if (item.section !== lastSection) {
                lastSection = item.section
                rows.push({ type: "header", section: item.section })
            }
            rows.push({ type: "app", appId: item.appId, name: item.name,
                        icon: item.icon, section: item.section,
                        updateVersion: item.updateVersion || "" })
        }
        return rows
    }
    // [{section, row}] for the jump list
    readonly property var sectionRows: {
        const r = []
        for (let i = 0; i < filtered.length; ++i)
            if (filtered[i].type === "header")
                r.push({ section: filtered[i].section, row: i })
        return r
    }

    ListView {
        id: listRoot
        anchors.fill: parent
        model: appsRoot.filtered
        reuseItems: true
        cacheBuffer: 480
        clip: true
        ScrollIndicator.vertical: ScrollIndicator { }

        property var menuApp: null
        property bool menuPinned: false
        // apps installed from a .capp file can also be uninstalled here
        readonly property bool menuRemovable: !!menuApp
            && String(menuApp.appId).indexOf("capp.") === 0
        property bool confirmRemove: false

        function showMenu(delegateItem, app) {
            menuApp = app
            menuPinned = appsRoot.tilesModel ? appsRoot.tilesModel.isPinned(app.appId) : false
            confirmRemove = false
            // open BELOW the row: the finger is still down on it
            const p = delegateItem.mapToItem(appsRoot, 0, delegateItem.height)
            ctxMenu.x = Theme.largeSpacing
            // below the row; above it when there is no room left
            ctxMenu.y = (p.y + ctxMenu.height > appsRoot.height)
                        ? p.y - delegateItem.height - ctxMenu.height : p.y
            ctxMenu.visible = true
        }
        function hideMenu() { ctxMenu.visible = false }
        onMovementStarted: hideMenu()

        delegate: Item {
            width: listRoot.width
            height: modelData.type === "header" ? Math.round(Theme.touchTarget * 1.1)
                                                : Math.round(Theme.touchTarget * 1.25)

            // ---- section letter: a big accent letter on the background, the
            // Windows Phone app-list mark. Tapping it opens the jump list.
            Item {
                visible: modelData.type === "header"
                anchors.fill: parent

                Rectangle {                       // hairline above every section
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: Theme.largeSpacing
                    anchors.rightMargin: Theme.largeSpacing
                    height: 1
                    color: Theme.border
                    opacity: 0.7
                }
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.largeSpacing
                    anchors.baseline: parent.bottom
                    anchors.bottomMargin: Theme.smallSpacing
                    text: modelData.section
                    color: headerTap.pressed ? Theme.text : Theme.accent
                    font.family: Theme.fontFamily
                    font.weight: Font.Light
                    font.pixelSize: Math.round(Theme.fontLarge * 0.95)
                }
                TapHandler { id: headerTap; onTapped: appsRoot.openJumpList() }
            }

            // ---- app row
            Rectangle {
                id: rowDelegate
                visible: modelData.type === "app"
                width: parent.width
                height: parent.height
                color: rowArea.pressed ? Qt.rgba(1, 1, 1, 0.09) : "transparent"

                Item {
                    anchors.fill: parent
                    Rectangle {
                        id: iconBox
                        x: Theme.largeSpacing
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.round(Theme.touchTarget * 0.82)
                        height: width
                        color: "transparent"
                        AppIcon {
                            anchors.centerIn: parent
                            width: parent.width * 0.78
                            height: width
                            iconName: modelData.icon || ""
                            fallbackText: modelData.name || ""
                            mono: false
                        }
                    }
                    Text {
                        anchors.left: iconBox.right
                        anchors.leftMargin: Theme.largeSpacing * 0.9
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.right: updateBadge.visible ? updateBadge.left : parent.right
                        anchors.rightMargin: updateBadge.visible ? Theme.smallSpacing : Theme.largeSpacing
                        text: modelData.name || ""
                        color: Theme.text
                        // keep Persian names next to their icon too
                        horizontalAlignment: Text.AlignLeft
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(Theme.fontMedium * 1.05)
                        elide: Text.ElideRight
                    }

                    // A newer package for this app is in a package folder.
                    // Tapping it opens Files, where the install is confirmed.
                    Rectangle {
                        id: updateBadge
                        visible: (modelData.updateVersion || "") !== ""
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.largeSpacing
                        anchors.verticalCenter: parent.verticalCenter
                        height: updateText.implicitHeight + Theme.smallSpacing
                        width: updateText.implicitWidth + Theme.largeSpacing
                        radius: Theme.radiusSmall
                        color: Theme.accent
                        Text {
                            id: updateText
                            anchors.centerIn: parent
                            text: qsTr("Update %1").arg(modelData.updateVersion || "")
                            color: Theme.textOnAccent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                        }
                        TapHandler {
                            onTapped: appsRoot.launchRequested("caspian-files.desktop")
                        }
                    }
                }

                // MouseArea (same mechanism the tiles use): hold the left
                // button / finger, or right-click, for the pin menu.
                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    pressAndHoldInterval: 450
                    property bool held: false
                    onPressed: (mouse) => {
                        held = false
                        if (mouse.button === Qt.RightButton) {
                            held = true
                            listRoot.showMenu(rowDelegate, modelData)
                        }
                    }
                    onPressAndHold: (mouse) => {
                        if (mouse.button === Qt.LeftButton) {
                            held = true
                            listRoot.showMenu(rowDelegate, modelData)
                        }
                    }
                    onClicked: (mouse) => {
                        if (!held && mouse.button === Qt.LeftButton)
                            appsRoot.launchRequested(modelData.appId)
                    }
                }
            }
        }

        Text {
            anchors.centerIn: parent
            text: qsTr("No apps match your search")
            color: Theme.textMuted
            font.family: Theme.fontFamily
            visible: listRoot.count === 0
        }
    }

    MouseArea {
        visible: ctxMenu.visible
        anchors.fill: parent
        z: 40
        onClicked: listRoot.hideMenu()
    }

    Rectangle {
        id: ctxMenu
        visible: false
        z: 41
        width: Math.min(appsRoot.width - Theme.largeSpacing * 2, Theme.touchTarget * 5)
        height: Theme.touchTarget * (listRoot.menuRemovable ? 2 : 1)
        color: Theme.panel
        border.width: 2
        border.color: Theme.accent

        Text {
            height: Theme.touchTarget
            verticalAlignment: Text.AlignVCenter
            anchors.left: parent.left
            anchors.leftMargin: Theme.largeSpacing
            text: listRoot.menuPinned ? qsTr("Unpin from Start") : qsTr("Pin to Start")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
        }
        MouseArea {
            width: parent.width
            height: Theme.touchTarget
            onClicked: {
                const app = listRoot.menuApp
                listRoot.hideMenu()
                if (!app)
                    return
                if (listRoot.menuPinned)
                    appsRoot.unpinRequested(app.appId)
                else
                    appsRoot.pinRequested(app.appId, app.name, app.icon || "")
            }
        }

        // second row: uninstall (tap twice, because the app's data goes too)
        Text {
            visible: listRoot.menuRemovable
            y: Theme.touchTarget
            height: Theme.touchTarget
            anchors.left: parent.left
            anchors.leftMargin: Theme.largeSpacing
            verticalAlignment: Text.AlignVCenter
            text: listRoot.confirmRemove ? qsTr("Tap again: delete app and data")
                                         : qsTr("Uninstall")
            color: listRoot.confirmRemove ? "#ff6b6b" : Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMedium
        }
        MouseArea {
            visible: listRoot.menuRemovable
            y: Theme.touchTarget
            width: parent.width
            height: Theme.touchTarget
            onClicked: {
                if (!listRoot.confirmRemove) {
                    listRoot.confirmRemove = true
                    return
                }
                const app = listRoot.menuApp
                listRoot.hideMenu()
                if (!app)
                    return
                appsRoot.unpinRequested(app.appId)
                AppLauncher.removeSdkApp(app.appId)
            }
        }
    }

    JumpList {
        id: jumpList
        anchors.fill: parent
        z: 50
        sections: appsRoot.sectionRows
        onLetterChosen: (row) => {
            listRoot.positionViewAtIndex(row, ListView.Beginning)
            jumpList.close()
        }
        onCloseRequested: jumpList.close()
    }
}
