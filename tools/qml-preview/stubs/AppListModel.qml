// PREVIEW STUB of the C++ AppListModel.
import QtQuick

ListModel {
    function setApps(apps) {
        const a = apps.slice().sort(function (x, y) {
            return x.name.toLowerCase() < y.name.toLowerCase() ? -1 : 1 })
        clear()
        for (const e of a) {
            const f = e.name.charAt(0).toUpperCase()
            append({ appId: e.appId, name: e.name, icon: e.icon || "",
                     section: /[A-Z0-9]/.test(f) ? f : "#" })
        }
    }
    // ListModel.get() already returns {appId,name,icon,section}
}
