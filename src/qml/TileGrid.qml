// TileGrid.qml - the live tile grid.
//
// Tiles are placed at the (row, col) the C++ packer assigned. Repacking on
// rotation only emits dataChanged; the Behavior on x/y animates the reflow.
// Long-press starts a drag; on release we ask the model which tile occupies
// the drop position and reorder, which repacks everything deterministically.
import QtQuick
import QtQuick.Controls
import caspian.shell

Flickable {
    id: gridRoot

    property var model: null
    // Edit mode: unpin / resize buttons on tiles, drag to reorder.
    property bool editMode: false
    // Size of one grid unit in px (from Shell: width / columns).
    property real unit: Theme.unit
    // Bump to replay the tile entrance animation (Start screen appearing).
    property int entranceSerial: 0
    signal launchRequested(string desktopId)
    // A folder tile was tapped: which row, its name and its apps
    signal folderOpened(int row, string name, var apps)
    signal allAppsRequested()
    // a button inside a widget was pressed: settings, network, phone, lock
    signal widgetAction(string action)

    readonly property real headerHeight: Theme.smallSpacing

    contentWidth: width
    contentHeight: model
        ? model.maxBottomUnits * unit + headerHeight + Theme.largeSpacing * 2
          + (editMode ? Theme.touchTarget * 2.5 : 0)   // room to drop below the last tile
        : 0
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    // tapping empty space leaves edit mode
    MouseArea {
        width: gridRoot.contentWidth
        height: Math.max(gridRoot.contentHeight, gridRoot.height)
        z: 0
        onClicked: gridRoot.editMode = false
    }

    // Shown instead of a black void when nothing is pinned.
    Label {
        anchors.centerIn: parent
        visible: gridRoot.model && gridRoot.model.maxBottomUnits === 0
        text: qsTr("No tiles yet.\nSwipe left, long-press an app and choose Pin to Start.")
        horizontalAlignment: Text.AlignHCenter
        color: Theme.textMuted
        font.pixelSize: Theme.fontMedium
        font.family: Theme.fontFamily
    }

    // edit mode: put every tile back into the automatic packed layout
    Text {
        visible: gridRoot.editMode && gridRoot.model && gridRoot.model.hasFixedTiles()
        x: Theme.largeSpacing
        y: gridRoot.headerHeight + (gridRoot.model ? gridRoot.model.maxBottomUnits : 0) * gridRoot.unit
           + Theme.largeSpacing
        text: qsTr("Auto-arrange tiles")
        color: Theme.accent
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontMedium
        TapHandler { onTapped: gridRoot.model.autoArrange() }
    }

    Repeater {
        id: tileRepeater
        model: gridRoot.model

        delegate: Tile {
            id: tileDelegate

            readonly property int gap: 2
            // Drag offset is a separate term so the x/y bindings to the
            // packer position are never broken by assignment.
            property real dragDx: 0
            property real dragDy: 0

            x: Theme.largeSpacing + model.column * gridRoot.unit + gap + dragDx
            y: gridRoot.headerHeight + model.row * gridRoot.unit + gap + dragDy
            width: model.widthUnits * gridRoot.unit - gap * 2
            height: model.heightUnits * gridRoot.unit - gap * 2

            accentColor: model.accent     // each pinned app keeps its own Caspian tile colour
            appId: model.appId
            // "widget:<kind>" is a built-in widget, "appwidget:<desktop id>"
            // is a widget declared by an app (its file is kept in model.icon).
            widgetKind: model.appId.indexOf("widget:") === 0 ? model.appId.slice(7) : ""
            widgetFile: model.appId.indexOf("appwidget:") === 0 ? model.icon : ""
            // an app may supply its own live face (app.json "live"); widgets have none
            liveFile: model.appId.indexOf("widget:") === 0 || model.appId.indexOf("appwidget:") === 0
                      ? "" : AppLauncher.liveFileFor(model.appId)
            onWidgetAction: (action) => gridRoot.widgetAction(action)
            entranceSerial: gridRoot.entranceSerial
            // A staggered entrance is pretty but it keeps every tile alive for
            // an extra ~600 ms; on low RAM they all arrive together.
            entranceDelay: Theme.richMotion ? model.row * 55 + model.column * 22 : 0
            tileName: model.name
            tileIcon: model.icon
            tileType: model.tileType
            folderApps: model.folderApps ? model.folderApps : []

            z: dragging ? 100 : 1
            scale: dragging ? 1.05 : 1.0

            // no easing while the finger is moving the tile
            Behavior on x { enabled: !tileDelegate.dragging
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on y { enabled: !tileDelegate.dragging
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 120 } }

            editMode: gridRoot.editMode
            onEditRequested: gridRoot.editMode = true
            onUnpinClicked: gridRoot.model.removeTile(model.appId)
            onResizeSelected: (tileSize) => gridRoot.model.setTileType(index, tileSize)

            // In edit mode a tap must not launch anything. A built-in widget
            // only reacts to its own buttons; an app widget opens its app.
            onLiveClicked: {
                if (gridRoot.editMode) return
                if (tileDelegate.isFolder) {
                    gridRoot.folderOpened(index, model.name, model.folderApps)
                    return
                }
                if (tileDelegate.widgetKind !== "") return
                if (model.appId.indexOf("appwidget:") === 0)
                    gridRoot.launchRequested(model.appId.slice(10))
                else
                    gridRoot.launchRequested(model.appId)
            }

            // Drag-to-reorder protocol from Tile.qml:
            //   dragPressed  -> freeze scrolling
            //   dragMoved    -> follow the finger (total offset since press)
            //   dragReleased -> ask the packer for the drop target and move
            onDragPressed: gridRoot.interactive = false
            onDragMoved: (dx, dy) => {
                tileDelegate.dragDx = dx
                tileDelegate.dragDy = dy
            }
            onDragReleased: {
                gridRoot.interactive = true
                // top-left cell of the dropped tile, in grid units
                const col = Math.round((tileDelegate.x - gap - Theme.largeSpacing) / gridRoot.unit)
                const row = Math.round((tileDelegate.y - gap - gridRoot.headerHeight) / gridRoot.unit)
                const cx = tileDelegate.x + tileDelegate.width / 2
                const cy = tileDelegate.y + tileDelegate.height / 2
                tileDelegate.dragDx = 0
                tileDelegate.dragDy = 0
                // free placement: any empty spot is fine
                if (gridRoot.model.placeTile(index, row, col))
                    return
                // Dropping on another tile reorders the stack, including
                // after the user has manually positioned tiles. The model
                // clears fixed coordinates when reordering so the new order
                // is reflected immediately instead of snapping back.
                const c = Math.max(0, Math.floor((cx - Theme.largeSpacing) / gridRoot.unit))
                const r = Math.max(0, Math.floor((cy - gridRoot.headerHeight) / gridRoot.unit))
                const target = gridRoot.model.indexForPosition(r, c)
                if (target < 0 || target === index)
                    return
                // Dropping the centre of a tile onto another tile makes a
                // folder; dropping near its edge only reorders.
                const tx = gridRoot.model.data(gridRoot.model.index(target, 0), TileModel.ColumnRole)
                const ty = gridRoot.model.data(gridRoot.model.index(target, 0), TileModel.RowRole)
                const tw = gridRoot.model.data(gridRoot.model.index(target, 0), TileModel.WidthUnitsRole)
                const th = gridRoot.model.data(gridRoot.model.index(target, 0), TileModel.HeightUnitsRole)
                const left = Theme.largeSpacing + tx * gridRoot.unit
                const top = gridRoot.headerHeight + ty * gridRoot.unit
                const inner = 0.25
                const centred = cx > left + tw * gridRoot.unit * inner
                                && cx < left + tw * gridRoot.unit * (1 - inner)
                                && cy > top + th * gridRoot.unit * inner
                                && cy < top + th * gridRoot.unit * (1 - inner)
                if (centred && gridRoot.model.mergeTiles(index, target))
                    return
                gridRoot.model.moveTile(index, target)
            }
        }
    }
}
