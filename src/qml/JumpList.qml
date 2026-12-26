// JumpList.qml - the Caspian letter grid.
//
// Tap a section letter in the app list and this overlay shows every letter:
// letters that have apps are accent squares, the others are dark and
// disabled. Tapping an available letter jumps there.
import QtQuick
import caspian.shell

Rectangle {
    id: jump

    // [{section: "A", row: 0}, ...] - which letters exist and where
    property var sections: []
    signal letterChosen(int row)
    signal closeRequested()

    readonly property var letters: {
        const l = []
        const have = {}
        for (let i = 0; i < sections.length; ++i)
            have[sections[i].section] = sections[i].row
        const extra = []
        for (const k in have)
            if (!/^[A-Z]$/.test(k) && k !== "#") extra.push(k)
        extra.sort()
        if (have["#"] !== undefined || extra.length > 0)
            l.push({ ch: "#", row: have["#"] !== undefined ? have["#"] : (extra.length ? have[extra[0]] : -1) })
        for (let c = 65; c <= 90; ++c) {
            const ch = String.fromCharCode(c)
            l.push({ ch: ch, row: have[ch] !== undefined ? have[ch] : -1 })
        }
        return l
    }

    color: Qt.alpha(Theme.background, 0.94)
    opacity: 0
    visible: opacity > 0
    function open()  { opacity = 1 }
    function close() { opacity = 0 }
    Behavior on opacity { NumberAnimation { duration: 140 } }

    MouseArea { anchors.fill: parent; onClicked: jump.closeRequested() }

    Grid {
        id: grid
        anchors.centerIn: parent
        columns: 4
        spacing: 6
        readonly property real cell: Math.min(
            Math.floor((jump.width - Theme.largeSpacing * 2 - 6 * 3) / 4),
            Math.floor((jump.height - Theme.largeSpacing * 2 - 6 * 6) / 7))

        Repeater {
            model: jump.letters
            delegate: Rectangle {
                readonly property bool available: modelData.row >= 0
                width: grid.cell
                height: grid.cell
                color: available ? (cellTap.pressed ? Qt.lighter(Theme.accent, 1.25) : Theme.accent)
                                 : Theme.tileOff
                Text {
                    anchors.centerIn: parent
                    text: modelData.ch
                    color: available ? "#ffffff" : Theme.textMuted
                    font.family: Theme.fontFamily
                    font.weight: Font.Light
                    font.pixelSize: Math.round(grid.cell * 0.5)
                }
                TapHandler {
                    id: cellTap
                    enabled: available
                    onTapped: jump.letterChosen(modelData.row)
                }
            }
        }
    }
}
