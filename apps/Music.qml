// Music.qml - caspian-apps music: library, search, now-playing bar.
//
// Playback goes through MediaPlayerCore.qml (QtMultimedia) when the build has
// it. Without it the window still browses the library and hands a track to
// mpv / ffplay / xdg-open, so nothing is a dead end.
import QtQuick

AppBase {
    id: app
    heading: "ENTERTAINMENT"
    subtitle: engine.item && engine.item.hasMedia ? "now playing" : "music"
    maxContent: u * 40

    property var tracks: []
    property var filtered: []
    property string query: ""
    property int current: -1
    property bool engineNeeded: false
    property var pending: null
    readonly property string currentPath: current >= 0 && current < tracks.length ? tracks[current].path : ""
    property string notice: ""

    readonly property bool canPlay: Helper.mediaAvailable()
    readonly property var player: engine.item

    function reload() {
        tracks = Helper.mediaLibrary("music")
        refilter()
    }
    function refilter() {
        const out = []
        const q = query.toLowerCase()
        for (let i = 0; i < tracks.length; ++i) {
            const t = tracks[i]
            if (q.length === 0 || t.title.toLowerCase().indexOf(q) >= 0
                    || t.artist.toLowerCase().indexOf(q) >= 0)
                out.push(t)
        }
        filtered = out
    }
    function playAt(i) {
        if (i < 0 || i >= filtered.length)
            return
        const t = filtered[i]
        for (let k = 0; k < tracks.length; ++k)
            if (tracks[k].path === t.path)
                current = k
        notice = ""
        if (player) {
            player.play(t.url, t.title, t.artist)
        } else if (app.canPlay) {
            app.pending = t              // engine is still loading; play when ready
            app.engineNeeded = true
        } else {
            const used = Helper.openExternally(t.path)
            notice = used ? qsTr("Playing in %1").arg(used)
                          : qsTr("No audio player on this device")
        }
    }
    function next(delta) {
        if (filtered.length === 0)
            return
        let i = 0
        for (let k = 0; k < filtered.length; ++k)
            if (filtered[k].path === app.currentPath)
                i = k
        playAt((i + delta + filtered.length) % filtered.length)
    }
    function two(n) { return (n < 10 ? "0" : "") + n }
    function clock(ms) {
        const s = Math.max(0, Math.floor(ms / 1000))
        return two(Math.floor(s / 60)) + ":" + two(s % 60)
    }

    Component.onCompleted: reload()

    // ---- playback engine, only when the build has QtMultimedia
    // Created on the first tap, never at startup: an idle Music window must not
    // hold an audio pipeline (RAM) or initialise one that cannot work.
    Loader {
        id: engine
        active: app.canPlay && app.engineNeeded
        source: "MediaPlayerCore.qml"
        onLoaded: {
            item.finished.connect(() => app.next(1))
            if (app.pending) {
                item.play(app.pending.url, app.pending.title, app.pending.artist)
                app.pending = null
            }
        }
        onStatusChanged: if (status === Loader.Error) app.notice = qsTr("Audio engine unavailable")
    }

    // ---- search
    Rectangle {
        id: searchBox
        x: app.u; y: 0
        width: parent.width - app.u * 2
        height: app.u * 2.1
        color: app.panel
        radius: 2
        TextInput {
            id: field
            anchors.fill: parent
            anchors.leftMargin: app.u * 0.7
            anchors.rightMargin: app.u * 0.7
            verticalAlignment: TextInput.AlignVCenter
            color: app.fg
            font.pixelSize: app.u * 0.95
            selectByMouse: true
            onTextChanged: { app.query = text; app.refilter() }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: field.text.length === 0
                text: qsTr("Search songs and artists")
                color: app.muted
                font.pixelSize: app.u * 0.95
            }
        }
    }

    // ---- library
    ListView {
        id: list
        anchors.top: searchBox.bottom
        anchors.topMargin: app.u * 0.6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: nowBar.top
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        anchors.bottomMargin: app.u * 0.4
        clip: true
        spacing: 2
        model: app.filtered

        delegate: Rectangle {
            width: ListView.view.width
            height: Math.round(app.u * 3)
            color: index % 2 === 0 ? app.panel : "transparent"
            Rectangle {
                id: dot
                x: app.u * 0.3
                anchors.verticalCenter: parent.verticalCenter
                width: app.u * 1.6; height: width; radius: width / 2
                color: modelData.path === app.currentPath ? app.accent : app.key
                Text {
                    anchors.centerIn: parent
                    text: "♪"; color: app.fg; font.pixelSize: app.u * 0.85
                }
            }
            Column {
                anchors.left: dot.right
                anchors.leftMargin: app.u * 0.5
                anchors.right: parent.right
                anchors.rightMargin: app.u * 0.5
                anchors.verticalCenter: parent.verticalCenter
                spacing: 1
                Text {
                    width: parent.width
                    text: modelData.title
                    color: modelData.path === app.currentPath ? app.accent : app.fg
                    font.pixelSize: app.u * 0.95
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: modelData.artist.length > 0 ? modelData.artist : modelData.size
                    color: app.muted
                    font.pixelSize: app.u * 0.72
                    elide: Text.ElideRight
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: app.playAt(index)
            }
        }

        Text {
            anchors.centerIn: parent
            width: parent.width * 0.8
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: app.query.length > 0 ? qsTr("No song matches “%1”").arg(app.query)
                                       : qsTr("No music yet — put files in ~/Music and reopen this app")
            color: app.muted
            font.pixelSize: app.u * 0.9
            visible: app.filtered.length === 0
        }
    }

    // ---- now playing
    Rectangle {
        id: nowBar
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u * 0.3
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: app.u
        anchors.rightMargin: app.u
        height: app.u * 5.4
        color: app.panel
        visible: app.current >= 0 || app.notice.length > 0

        Column {
            id: info
            anchors.left: parent.left
            anchors.leftMargin: app.u * 0.5
            anchors.right: parent.right
            anchors.rightMargin: app.u * 0.5
            anchors.top: parent.top
            anchors.topMargin: app.u * 0.35
            spacing: 2
            Text {
                width: parent.width
                text: app.current >= 0 ? app.tracks[app.current].title : app.notice
                color: app.fg
                font.pixelSize: app.u * 1.05
                elide: Text.ElideRight
            }
            Text {
                width: parent.width
                text: app.current >= 0 ? app.tracks[app.current].artist : qsTr("External player")
                color: app.muted
                font.pixelSize: app.u * 0.75
                elide: Text.ElideRight
            }
        }

        // progress: a thin line, draggable, no extra chrome
        Rectangle {
            id: seek
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: controls.top
            anchors.bottomMargin: app.u * 0.2
            height: app.u * 0.5
            color: app.key
            visible: app.player !== null && app.player.duration > 0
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
            id: controls
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: app.u * 0.3
            spacing: app.u * 0.8
            Text {
                text: "⏮"; color: app.fg; font.pixelSize: app.u * 1.5
                MouseArea { anchors.fill: parent; anchors.margins: -app.u * 0.3; onClicked: app.next(-1) }
            }
            Rectangle {
                width: app.u * 4.4; height: app.u * 2.2
                color: app.accent
                Text {
                    anchors.centerIn: parent
                    text: app.player && app.player.playing ? "❚❚" : "▶"
                    color: "#ffffff"
                    font.pixelSize: app.u * 1.1
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (app.player)
                            app.player.toggle()
                        else if (app.current >= 0) {
                            for (let k = 0; k < app.filtered.length; ++k)
                                if (app.filtered[k].path === app.currentPath)
                                    app.playAt(k)
                        }
                    }
                }
            }
            Text {
                text: "⏭"; color: app.fg; font.pixelSize: app.u * 1.5
                MouseArea { anchors.fill: parent; anchors.margins: -app.u * 0.3; onClicked: app.next(1) }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: app.player ? app.clock(app.player.position) + " / " + app.clock(app.player.duration) : ""
                color: app.muted
                font.pixelSize: app.u * 0.72
                visible: app.player !== null && app.player.duration > 0
            }
        }
    }

    // Live tile: the shell shows the current track on this app's tile.
    readonly property string liveId: "caspian-music.desktop"
    function publishLive() {
        const p = engine.item
        const on = p !== null && p !== undefined && p.hasMedia && p.playing
        Helper.publishLive(liveId, on ? p.title : "", on ? p.subtitle : "", "Now playing")
    }
    Connections {
        target: engine.item
        ignoreUnknownSignals: true
        function onPlayingChanged() { app.publishLive() }
        function onTitleChanged() { app.publishLive() }
    }
    Timer {                       // heartbeat while playing: keeps the drop file fresh
        interval: 15000
        repeat: true
        running: app.publishedPlaying
        onTriggered: app.publishLive()
        Component.onDestruction: Helper.publishLive(app.liveId, "", "", "")
    }
    readonly property bool publishedPlaying: engine.item !== null && engine.item !== undefined && engine.item.playing
}
