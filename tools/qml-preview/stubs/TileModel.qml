// PREVIEW STUB of the C++ TileModel: a ListModel + the same first-fit packer.
import QtQuick

ListModel {
    id: root
    enum TileType { Small, Medium, Wide }

    property int columnUnits: 6
    property int unitSize: 60
    property int revision: 0
    property int maxBottomUnits: 0
    signal modified()
    onColumnUnitsChanged: reflow()

    function reflow() {
        const cols = columnUnits
        const occ = []
        function isFree(r, c, w, h) {
            for (let j = 0; j < h; ++j)
                for (let i = 0; i < w; ++i)
                    if (occ[r + j] && occ[r + j][c + i]) return false
            return true
        }
        let bottom = 0
        for (let n = 0; n < count; ++n) {
            if (!get(n).fixed) continue
            const t = get(n).tileType
            const w = Math.min([1, 2, 4][t], cols), h = [1, 2, 2][t]
            const c = Math.min(get(n).fixedCol, cols - w), r = get(n).fixedRow
            if (!isFree(r, c, w, h)) { setProperty(n, "fixed", false); continue }
            for (let j = 0; j < h; ++j) { occ[r + j] = occ[r + j] || []
                for (let i = 0; i < w; ++i) occ[r + j][c + i] = true }
            setProperty(n, "column", c); setProperty(n, "row", r)
            setProperty(n, "widthUnits", w); setProperty(n, "heightUnits", h)
            bottom = Math.max(bottom, r + h)
        }
        for (let n = 0; n < count; ++n) {
            if (get(n).fixed) continue
            const t = get(n).tileType
            const w = Math.min([1, 2, 4][t], cols), h = [1, 2, 2][t]
            let done = false
            for (let r = 0; !done; ++r)
                for (let c = 0; c + w <= cols && !done; ++c)
                    if (isFree(r, c, w, h)) {
                        for (let j = 0; j < h; ++j) {
                            occ[r + j] = occ[r + j] || []
                            for (let i = 0; i < w; ++i) occ[r + j][c + i] = true
                        }
                        setProperty(n, "column", c); setProperty(n, "row", r)
                        setProperty(n, "widthUnits", w); setProperty(n, "heightUnits", h)
                        bottom = Math.max(bottom, r + h)
                        done = true
                    }
        }
        maxBottomUnits = bottom
        revision++
    }
    function addTile(appId, name, icon, type, accent, group) {
        if (isPinned(appId)) return false
        append({ appId: appId, name: name, icon: icon, tileType: type,
                 accent: accent.toString(), column: 0, row: 0,
                 widthUnits: 1, heightUnits: 1, groupHeader: group || "", fixed: false, fixedRow: 0, fixedCol: 0 })
        reflow(); modified(); return true
    }
    function removeTile(appId) {
        for (let i = 0; i < count; ++i)
            if (get(i).appId === appId) { remove(i); reflow(); modified(); return true }
        return false
    }
    function moveTile(from, to) { move(from, to, 1); reflow(); modified(); return true }
    function setTileType(row, type) { setProperty(row, "tileType", type); reflow(); modified(); return true }
    function indexForPosition(row, col) {
        for (let i = 0; i < count; ++i) {
            const t = get(i)
            if (row >= t.row && row < t.row + t.heightUnits && col >= t.column && col < t.column + t.widthUnits)
                return i
        }
        return -1
    }
    function hasFixedTiles() { for (let i = 0; i < count; ++i) if (get(i).fixed) return true; return false }
    function autoArrange() { for (let i = 0; i < count; ++i) setProperty(i, "fixed", false); reflow(); modified() }
    function placeTile(index, row, col) {
        const t = get(index), w = Math.min([1, 2, 4][t.tileType], columnUnits), h = [1, 2, 2][t.tileType]
        col = Math.max(0, Math.min(col, columnUnits - w)); row = Math.max(0, Math.min(row, maxBottomUnits + 2))
        for (let i = 0; i < count; ++i) { if (i === index) continue
            const o = get(i)
            if (col < o.column + o.widthUnits && o.column < col + w && row < o.row + o.heightUnits && o.row < row + h) return false }
        for (let i = 0; i < count; ++i) { setProperty(i, "fixed", true); setProperty(i, "fixedRow", get(i).row); setProperty(i, "fixedCol", get(i).column) }
        setProperty(index, "fixedRow", row); setProperty(index, "fixedCol", col)
        reflow(); modified(); return true
    }
    function tileCount() { return count }
    function isPinned(appId) {
        for (let i = 0; i < count; ++i) if (get(i).appId === appId) return true
        return false
    }
    function save(path) { return true }
    // preview only: start with a nice mixed layout instead of an empty file
    function load(path) {
        const sample = [["phone",1],["chat",1],["mail",2],["calendar",1],["camera",1],
                        ["photos",2],["clock",1],["globe",1],["map",1],["music",1],
                        ["bag",2],["gear",1],["calc",1],["sun",1]]
        const names = { phone: "Phone", chat: "Messaging", mail: "Mail", calendar: "Calendar",
            camera: "Camera", photos: "Photos", clock: "Alarms & Clock", globe: "Edge", map: "Maps",
            music: "Groove Music", bag: "Store", gear: "Settings", calc: "Calculator", sun: "Weather" }
        const accent = "#0078d7"
        for (const s of sample)
            append({ appId: s[0] + ".desktop", name: names[s[0]], icon: s[0], tileType: s[1],
                     accent: accent, column: 0, row: 0, widthUnits: 1, heightUnits: 1, groupHeader: "", fixed: false, fixedRow: 0, fixedCol: 0 })
        reflow()
        return true
    }
}
