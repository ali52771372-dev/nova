// Video.qml - caspian-apps video: library grid and a full-window player.
//
// Same rule as Music: QtMultimedia when the build has it, otherwise the file
// is handed to an external player (mpv/ffplay/xdg-open) and we say so.
import QtQuick

AppBase {
    id: app
    backHandler: function () {
        if (playing) { close(); return true }
        return false
    }
    heading: "ENTERTAINMENT"
    subtitle: playing ? "now playing" : "video"
    maxContent: u * 46

    property var videos: []
    property string query: ""
    property var filtered: []
    property bool playing: false
    property bool engineNeeded: false
    property var pending: null
    property string notice: ""

    readonly property bool canPlay: Helper.mediaAvailable()
    readonly property var player: engine.item
    readonly property int columns: Math.max(2, Math.floor((width - u * 2) / (u * 9)))

    function reload() {
        videos = Helper.mediaLibrary("video")
        refilter()
    }
    function refilter() {
        const out = []
        const q = query.toLowerCase()
        for (let i = 0; i < videos.length; ++i)
            if (q.length === 0 || videos[i].title.toLowerCase().indexOf(q) >= 0)
                out.push(videos[i])
        filtered = out
    }
    function open(i) {
        if (i < 0 || i >= filtered.length)
            return
        const v = filtered[i]
        notice = ""
        // mpv decodes in hardware on the Pi; the built-in player does not
        if (Helper.hasMpv()) {
            Helper.openExternally(v.path)
        } else if (player) {
            player.play(v.url, v.title, v.size)
            playing = true
        } else if (app.canPlay) {
            app.pending = v
            app.playing = true
            app.engineNeeded = true
        } else {
            const used = Helper.openExternally(v.path)
            notice = used ? qsTr("Opened in %1").arg(used)
                          : qsTr("No video player on this device")
        }
    }
    function close() {
        if (player)
            player.stop()
        playing = false
    }

    Component.onCompleted: reload()

    // ---------------- player view
    Item {
        id: playerView
        anchors.fill: parent
        visible: app.playing
        z: 5

        Rectangle { anchors.fill: parent; color: "#000000" }

        // the engine lives exactly where the picture goes
        Loader {
            id: engine
            anchors.fill: parent
            anchors.bottomMargin: app.u * 6
            active: app.canPlay && app.engineNeeded
            source: "MediaPlayerCore.qml"
            onLoaded: {
                item.video = true
                if (app.pending) {
                    item.play(app.pending.url, app.pending.title, app.pending.size)
                    app.pending = null
                }
                item.finished.connect(() => app.playing = false)
                item.failed.connect((m) => { app.notice = m; app.playing = false })
            }
            onStatusChanged: if (status === Loader.Error && app.playing) {
                app.notice = qsTr("Video engine unavailable")
                app.playing = false
            }
        }

        // tap to show / hide the controls
        property bool controlsVisible: true
        MouseArea {
            anchors.fill: parent
            onClicked: playerView.controlsVisible = !playerView.controlsVisible
        }

        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: app.u * 1.2
            spacing: app.u * 0.5
            opacity: playerView.controlsVisible ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Math.round(160 * 1) } }

            Rectangle {
                width: Math.min(app.width - app.u * 4, app.u * 34)
                height: app.u * 0.6
                color: "#333333"
                Rectangle {
                    height: parent.height
                    color: app.accent
                    width: parent.width * (app.player && app.player.duration > 0
                                           ? app.player.position / app.player.duration : 0)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: (m) => {
                        if (app.player && app.player.duration > 0)
                            app.player.seek(m.x / width * app.player.duration)
                    }
                }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: app.u
                CapButton {
                    width: app.u * 5; height: app.u * 2.6
                    label: app.player && app.player.playing ? "❚❚" : "▶"
                    fill: app.accent; fontSize: app.u
                    onClicked: if (app.player) app.player.toggle()
                }
                CapButton {
                    width: app.u * 5; height: app.u * 2.6
                    label: qsTr("Close"); fill: "#222222"; ink: "#ffffff"; fontSize: app.u * 0.9
                    onClicked: app.close()
                }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: app.player && app.player.duration > 0
                      ? fmt(app.player.position) + " / " + fmt(app.player.duration) : ""
                color: "#bbbbbb"
                font.pixelSize: app.u * 0.75
            }
        }
    }

    function fmt(ms) {
        const s = Math.max(0, Math.floor(ms / 1000))
        return (s < 600 ? "0" : "") + Math.floor(s / 60) + ":" + (s % 60 < 10 ? "0" : "") + (s % 60)
    }

    // ---------------- library
    Rectangle {
        id: searchBox
        x: app.u; y: 0
        width: parent.width - app.u * 2
        height: app.u * 2.1
        color: app.panel
        visible: !app.playing
        TextInput {
            id: field
            anchors.fill: parent
            anchors.leftMargin: app.u * 0.7
            anchors.rightMargin: app.u * 0.7
            verticalAlignment: TextInput.AlignVCenter
            color: app.fg
            font.pixelSize: app.u * 0.95
            onTextChanged: { app.query = text; app.refilter() }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: field.text.length === 0
                text: qsTr("Search videos")
                color: app.muted
                font.pixelSize: app.u * 0.95
            }
        }
    }

    GridView {
        id: grid
        anchors.top: searchBox.bottom
        anchors.topMargin: app.u * 0.6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        visible: !app.playing
        clip: true
        cellWidth: Math.floor((width) / app.columns)
        cellHeight: Math.round(cellWidth * 0.72)
        model: app.filtered

        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight
            Rectangle {
                anchors.fill: parent
                anchors.margins: app.u * 0.2
                color: app.panel
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 1
                    color: "transparent"
                    border.width: 2
                    border.color: app.accent
                    opacity: 0
                }
                Text {
                    anchors.centerIn: parent
                    text: "▶"
                    color: app.accent
                    font.pixelSize: app.u * 1.6
                }
                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: app.u * 0.3
                    text: modelData.title
                    color: app.fg
                    font.pixelSize: app.u * 0.75
                    elide: Text.ElideMiddle
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: app.open(index)
                }
            }
        }

        Text {
            anchors.centerIn: parent
            width: parent.width * 0.8
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: app.notice.length > 0 ? app.notice
                  : qsTr("No videos yet — put files in ~/Videos and reopen this app")
            color: app.muted
            font.pixelSize: app.u * 0.9
            visible: app.filtered.length === 0
        }
    }
}
