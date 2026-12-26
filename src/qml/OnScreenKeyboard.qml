// OnScreenKeyboard.qml - touch keyboard for the shell and for Wayland clients.
//
// Layouts: English (QWERTY), Persian (standard Iranian layout) and a shared
// symbols page. Every key is described by the evdev scancode of the PHYSICAL
// key (US layout positions); InputInjector sends that scancode and the
// compositor's XKB keymap turns it into a character. That is why `keymapCode`
// exists: Main.qml feeds it into the compositor seat keymap ("us" or "ir").
//   - English / symbols page -> keymap "us"
//   - Persian page           -> keymap "ir"
// Shell-local text fields ignore the keymap and use the key's `text` instead.
import QtQuick
import caspian.shell

Rectangle {
    id: kb

    color: Theme.panel

    // 0 = off, 1 = one letter, 2 = caps lock
    property int shiftState: 0
    property bool symbols: false
    property int layoutIndex: 0

    readonly property var layoutList: ShellSettings.keyboardLayouts
    readonly property string layoutName:
        layoutList.length > 0 ? layoutList[layoutIndex % layoutList.length] : "en"
    // keymap the compositor must use while this page is shown
    readonly property string keymapCode:
        (!symbols && layoutName === "fa") ? "ir" : "us"

    readonly property real keyH: Math.round(Theme.touchTarget * 1.2)
    readonly property real gap: 4
    readonly property var rows: buildRows(layoutName, symbols, shiftState)

    height: rows.length * keyH + (rows.length + 1) * gap

    onLayoutListChanged: if (layoutIndex >= layoutList.length) layoutIndex = 0

    // swallow stray touches between the keys
    MouseArea { anchors.fill: parent }

    // ------------------------------------------------------------ key data
    function ch(code, label, text, shift) {
        return { kind: "char", code: code, label: label, text: text, shift: shift, w: 1 }
    }
    function sp(kind, label, w, code) {
        return { kind: kind, code: code || 0, label: label, text: "", shift: false, w: w }
    }

    function buildRows(layout, sym, shiftSt) {
        const up = shiftSt > 0
        const out = []

        // ---- number row (KEY_1 = 2 ... KEY_0 = 11)
        const enDigits = "1234567890"
        const enShifted = "!@#$%^&*()"
        const faDigits = "۱۲۳۴۵۶۷۸۹۰"
        const num = []
        for (let i = 0; i < 10; ++i) {
            const code = 2 + i
            if (sym || (layout !== "fa" && !up))
                num.push(ch(code, enDigits[i], enDigits[i], false))
            else if (layout === "fa")
                num.push(ch(code, faDigits[i], faDigits[i], false))
            else
                num.push(ch(code, enShifted[i], enShifted[i], true))
        }
        out.push(num)

        if (sym) {
            // [label, evdev code, needs shift]
            const r1 = [["@",3,true],["#",4,true],["$",5,true],["%",6,true],["&",8,true],
                        ["-",12,false],["+",13,true],["(",10,true],[")",11,true],["/",53,false]]
            const r2 = [["*",9,true],["\"",40,true],["'",40,false],[":",39,true],[";",39,false],
                        ["!",2,true],["?",53,true],["_",12,true],["=",13,false],["~",41,true]]
            const r3 = [["^",7,true],["[",26,false],["]",27,false],["{",26,true],["}",27,true],
                        ["<",51,true],[">",52,true],["|",43,true],["\\",43,false],["`",41,false]]
            for (const r of [r1, r2, r3]) {
                const row = r.map(function (k) { return ch(k[1], k[0], k[0], k[2]) })
                if (r === r3) row.push(sp("back", "⌫", 1.5, 14))
                out.push(row)
            }
            out.push([sp("sym", "ABC", 1.4), ch(51, ",", ",", false), sp("space", "", 4, 57),
                      ch(52, ".", ".", false), sp("enter", "↵", 1.5, 28)])
            return out
        }

        if (layout === "fa") {
            // [evdev code, base char, shifted char or ""]
            const f1 = [[16,"ض",""],[17,"ص",""],[18,"ث",""],[19,"ق",""],[20,"ف",""],[21,"غ",""],
                        [22,"ع",""],[23,"ه",""],[24,"خ",""],[25,"ح",""],[26,"ج",""],[27,"چ",""]]
            const f2 = [[30,"ش","ؤ"],[31,"س","ئ"],[32,"ی",""],[33,"ب","إ"],[34,"ل","أ"],[35,"ا","آ"],
                        [36,"ت","ة"],[37,"ن",""],[38,"م",""],[39,"ک",""],[40,"گ",""]]
            const f3 = [[44,"ظ",""],[45,"ط",""],[46,"ز","ژ"],[47,"ر",""],[48,"ذ",""],[49,"د","ء"],
                        [50,"پ",""],[51,"و",""]]
            const conv = function (k) {
                const useShift = up && k[2] !== ""
                const c = useShift ? k[2] : k[1]
                return ch(k[0], c, c, useShift)
            }
            out.push(f1.map(conv))
            out.push(f2.map(conv))
            const r3 = [sp("shift", "⇧", 1.4)].concat(f3.map(conv))
            r3.push(sp("back", "⌫", 1.4, 14))
            out.push(r3)
            out.push([sp("sym", "123", 1.3), sp("lang", "FA", 1.1),
                      sp("zwnj", "‌ZWNJ", 1.1, 57), sp("space", "", 3.4, 57),
                      ch(52, ".", ".", false), sp("enter", "↵", 1.4, 28)])
            return out
        }

        // ---- English
        const e1 = "qwertyuiop", e2 = "asdfghjkl", e3 = "zxcvbnm"
        const mk = function (str, first) {
            const row = []
            for (let i = 0; i < str.length; ++i) {
                const c = up ? str[i].toUpperCase() : str[i]
                row.push(ch(first + i, c, c, up))
            }
            return row
        }
        out.push(mk(e1, 16))
        out.push(mk(e2, 30))
        out.push([sp("shift", "⇧", 1.5)].concat(mk(e3, 44)).concat([sp("back", "⌫", 1.5, 14)]))
        out.push([sp("sym", "?123", 1.4), sp("lang", "EN", 1.1), ch(51, ",", ",", false),
                  sp("space", "", 4, 57), ch(52, ".", ".", false), sp("enter", "↵", 1.5, 28)])
        return out
    }

    function pressKey(k) {
        switch (k.kind) {
        case "char":
            InputInjector.tap(k.code, 0, k.text, k.shift)
            if (kb.shiftState === 1) kb.shiftState = 0
            break
        case "space":
            InputInjector.tap(57, Qt.Key_Space, " ", false)
            break
        case "zwnj":
            // XKB Persian: Shift+Space = zero-width non-joiner
            InputInjector.tap(57, Qt.Key_Space, "\u200c", true)
            break
        case "enter":
            InputInjector.tap(28, Qt.Key_Return, "\r", false)
            break
        case "back":
            InputInjector.tap(14, Qt.Key_Backspace, "\b", false)
            break
        case "shift":
            kb.shiftState = kb.shiftState === 0 ? 1 : (kb.shiftState === 1 ? 2 : 0)
            break
        case "sym":
            kb.symbols = !kb.symbols
            kb.shiftState = 0
            break
        case "lang":
            if (kb.layoutList.length > 1)
                kb.layoutIndex = (kb.layoutIndex + 1) % kb.layoutList.length
            kb.symbols = false
            kb.shiftState = 0
            break
        }
    }

    // ------------------------------------------------------------ drawing
    Column {
        x: kb.gap
        y: kb.gap
        width: kb.width - kb.gap * 2
        spacing: kb.gap

        Repeater {
            model: kb.rows
            delegate: Item {
                id: rowItem
                property var keys: modelData
                width: parent.width
                height: kb.keyH
                readonly property real totalW: {
                    let t = 0
                    for (let i = 0; i < keys.length; ++i) t += keys[i].w
                    return t
                }
                readonly property real unitW:
                    (width - (keys.length - 1) * kb.gap) / totalW

                Row {
                    spacing: kb.gap
                    Repeater {
                        model: rowItem.keys
                        delegate: Rectangle {
                            id: cap
                            property var keyData: modelData
                            readonly property bool special: keyData.kind !== "char"
                                                           && keyData.kind !== "space"
                            width: rowItem.unitW * keyData.w
                            height: kb.keyH
                            color: th.pressed ? Theme.accent
                                 : (keyData.kind === "shift" && kb.shiftState > 0) ? Theme.accent
                                 : special ? Theme.border : Theme.tileOff

                            Text {
                                anchors.centerIn: parent
                                text: cap.keyData.kind === "space"
                                      ? kb.layoutName.toUpperCase()
                                      : (cap.keyData.kind === "shift" && kb.shiftState === 2
                                         ? "⇪" : cap.keyData.label)
                                color: cap.keyData.kind === "space" ? Theme.textMuted : Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: cap.special
                                    ? Math.round(Theme.fontMedium * 0.95)
                                    : Math.round(Theme.fontMedium * 1.2)
                            }
                            TapHandler {
                                id: th
                                onPressedChanged: if (pressed) kb.pressKey(cap.keyData)
                            }
                            // hold backspace to repeat
                            Timer {
                                property int ticks: 0
                                running: th.pressed && cap.keyData.kind === "back"
                                interval: 70
                                repeat: true
                                onRunningChanged: if (!running) ticks = 0
                                onTriggered: {
                                    ticks++
                                    if (ticks > 5) kb.pressKey(cap.keyData)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
