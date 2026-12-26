// MediaPlayerCore.qml - the one place caspian-apps touches QtMultimedia.
//
// It is loaded through a Loader and only shipped in builds that found
// QtMultimedia (see CMakeLists.txt / Helper.mediaAvailable()). On a device
// without the module the file is not in the resource at all, so the apps fall
// back to an external player instead of failing to import.
import QtQuick
import QtMultimedia

Item {
    id: core

    // true: show the picture (Video app). false: audio only (Music app).
    property bool video: false
    property bool hasMedia: false
    property string title: ""
    property string subtitle: ""
    property real volume: 1.0

    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState
    readonly property double position: player.position
    readonly property double duration: player.duration
    readonly property string errorText: player.errorString

    signal finished()
    signal failed(string message)

    function play(url, t, s) {
        core.title = t || ""
        core.subtitle = s || ""
        player.source = url
        core.hasMedia = true
        player.play()
    }
    function toggle() {
        if (!core.hasMedia)
            return
        if (core.playing)
            player.pause()
        else
            player.play()
    }
    function seek(ms) { player.setPosition(Math.max(0, Math.round(ms))) }
    function stop() { player.stop(); core.hasMedia = false }

    MediaPlayer {
        id: player
        audioOutput: AudioOutput { volume: core.volume }
        videoOutput: core.video ? videoOut : null
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.EndOfMedia)
                core.finished()
        }
        onErrorOccurred: (error, message) => core.failed(message)
    }

    VideoOutput {
        id: videoOut
        anchors.fill: parent
        visible: core.video && core.hasMedia
        fillMode: VideoOutput.PreserveAspectFit
    }
}
