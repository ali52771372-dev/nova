// StartMenu.qml - the Start screen.
//
// Page 0: live tiles and widgets, mixed in one grid like Android (no header,
//         no search box - like CASPIAN) with the round "all apps" arrow under
//         the last tile.
// Page 1: alphabetical app list with a search box on top (swipe left or
//         tap the arrow / the Search button).
import QtQuick
import QtQuick.Controls
import caspian.shell

Item {
    id: startMenuRoot

    // Tiles and widgets use the full width on every layout.
    property bool wide: false
    property real tileAreaWidth: width
    signal settingsRequested()
    signal lockRequested()
    signal networkRequested()
    signal phoneRequested()

    property var tilesModel: null
    property var appsModel: null
    property real tileUnit: Theme.unit
    // bump to replay the tile entrance animation
    property int entranceSerial: 0
    signal launchRequested(string desktopId)
    signal pinRequested(string appId, string name, string icon)
    signal unpinRequested(string appId)

    property alias editMode: tileGrid.editMode
    readonly property int page: pivot.currentIndex
    onVisibleChanged: if (!visible) tileGrid.editMode = false

    property real topPadding: 0
    property real bottomPadding: 0

    function openSearch() {
        pivot.currentIndex = 1
        searchField.forceActiveFocus()
    }
    function openAllApps() { pivot.currentIndex = 1 }
    readonly property bool jumpVisible: appsPage.jumpVisible
    function closeJumpList() { appsPage.closeJumpList() }
    function openJumpList() { pivot.currentIndex = 1; appsPage.openJumpList() }

    // "Home": back to the tile page, clear the search, scroll to top.
    function goHome() {
        searchField.text = ""
        searchField.focus = false
        pivot.currentIndex = 0
        tileGrid.contentY = 0
    }

    Rectangle { anchors.fill: parent; color: Theme.background }

    // ---- wallpaper (decoded at screen size only: cheap on small devices)
    // Parallax: the picture is 20 % taller than the screen and moves at a
    // fraction of the tile scroll speed (Caspian Start background).
    Image {
        x: 0
        width: parent.width
        height: Math.round(parent.height * 1.2)
        // Parallax costs a full-screen repaint per scroll step; on a 2 GB
        // board it is the first thing to go (Theme.richMotion is false there).
        y: Theme.richMotion ? -Math.min(tileGrid.contentY * 0.12, parent.height * 0.2) : 0
        visible: ShellSettings.hasWallpaper && status === Image.Ready
        source: ShellSettings.wallpaperUrl
        sourceSize.width: Math.max(1, Math.round(startMenuRoot.width))
        sourceSize.height: Math.max(1, Math.round(startMenuRoot.height * 1.2))
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: false
    }
    Rectangle {
        anchors.fill: parent
        visible: ShellSettings.hasWallpaper
        color: "#000000"
        opacity: ShellSettings.wallpaperDim
    }

    SwipeView {
        id: pivot
        anchors.fill: parent
        anchors.topMargin: startMenuRoot.topPadding
        anchors.bottomMargin: startMenuRoot.bottomPadding
        interactive: true
        clip: true

        Item {
            id: homePage

            TileGrid {
                id: tileGrid
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: startMenuRoot.wide ? startMenuRoot.tileAreaWidth : parent.width
                model: startMenuRoot.tilesModel
                unit: startMenuRoot.tileUnit
                entranceSerial: startMenuRoot.entranceSerial
                onLaunchRequested: (desktopId) => startMenuRoot.launchRequested(desktopId)
                onAllAppsRequested: pivot.currentIndex = 1
                onFolderOpened: (row, name, apps) => folderPopup.open(row)
                // buttons inside widgets (quick actions) use the Shell's signals
                onWidgetAction: (action) => {
                    if (action === "settings") startMenuRoot.settingsRequested()
                    else if (action === "network") startMenuRoot.networkRequested()
                    else if (action === "phone") startMenuRoot.phoneRequested()
                    else if (action === "lock") startMenuRoot.lockRequested()
                }
            }

        }

        Item {
            id: appsPageHolder

            // page title in the pivot style: lowercase, light, oversized
            Text {
                id: pageTitle
                x: Theme.largeSpacing * 1.3
                y: Theme.smallSpacing
                text: qsTr("apps")
                color: Theme.text
                font.family: Theme.fontFamily
                font.weight: Font.Light
                font.pixelSize: Math.round(Theme.fontLarge * 1.45)
            }

            TextField {
                id: searchField
                anchors.top: pageTitle.bottom
                anchors.topMargin: Theme.smallSpacing
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: Theme.largeSpacing
                anchors.rightMargin: Theme.largeSpacing
                height: Math.max(Theme.touchTarget, Math.ceil(Theme.fontMedium * 2.4))
                placeholderText: qsTr("search")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMedium
                color: Theme.text
                placeholderTextColor: Theme.textMuted
                verticalAlignment: TextInput.AlignVCenter
                topPadding: 2
                bottomPadding: 2
                leftPadding: Math.round(Theme.touchTarget * 0.95)
                // A grey field with a magnifier inside it - the Windows Phone
                // search box, dark-theme variant.
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: searchField.activeFocus
                           ? (Theme.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.08))
                           : (Theme.dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.05))
                    border.width: searchField.activeFocus ? 1 : 0
                    border.color: Theme.accent

                    Canvas {
                        id: searchGlyph
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.smallSpacing * 2
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.round(Theme.fontMedium * 1.05)
                        height: width
                        opacity: 0.65
                        onPaint: {
                            const c = getContext("2d")
                            c.reset()
                            c.strokeStyle = Theme.text
                            c.lineWidth = 1.6
                            c.beginPath()
                            c.arc(width * 0.44, height * 0.42, width * 0.3, 0, Math.PI * 2)
                            c.stroke()
                            c.beginPath()
                            c.moveTo(width * 0.66, height * 0.64)
                            c.lineTo(width * 0.86, height * 0.86)
                            c.stroke()
                        }
                    }
                }
            }

            AllAppsList {
                id: appsPage
                anchors.top: searchField.bottom
                anchors.topMargin: Theme.smallSpacing
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                appsModel: startMenuRoot.appsModel
                tilesModel: startMenuRoot.tilesModel
                searchQuery: searchField.text
                onPinRequested: (appId, name, icon) =>
                    startMenuRoot.pinRequested(appId, name, icon)
                onUnpinRequested: (appId) => startMenuRoot.unpinRequested(appId)
                onLaunchRequested: (desktopId) => startMenuRoot.launchRequested(desktopId)
            }
        }
    }

    function openFolder(row) {
        pivot.currentIndex = 0
        folderPopup.open(row)
    }

    // Open folder: sits above the Start pages
    FolderPopup {
        id: folderPopup
        anchors.fill: parent
        z: 50
        model: startMenuRoot.tilesModel
        onLaunch: (desktopId) => startMenuRoot.launchRequested(desktopId)
    }
}
