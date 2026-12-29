// GameLoop: a fixed-step game loop with keyboard and gamepad input.
//
//   GameLoop {
//       id: loop
//       anchors.fill: parent
//       onTick: function (dt) { if (loop.goLeft) box.x -= 200 * dt }
//   }
//
// tick(dt) runs at a fixed rate (60 times per second by default), so game speed
// does not depend on how fast the screen draws. Long pauses are capped, so a
// frozen app does not jump forward when it wakes up.
// Input: arrow keys or the gamepad's D-pad / left stick (goLeft, goRight, goUp, goDown),
// Space, Enter or gamepad button 0 (action), and the gamepad's buttons 1-3.
import QtQuick

Item {
    id: loop

    property real rate: 60              // ticks per second
    property real maxFrame: 0.25        // seconds; longer pauses are capped
    property bool running: true
    readonly property real dt: 1 / rate

    signal tick(real dt)

    // keyboard state
    property bool keyLeft: false
    property bool keyRight: false
    property bool keyUp: false
    property bool keyDown: false
    property bool keyAction: false

    // gamepad state (left stick and buttons)
    property real padX: 0
    property real padY: 0
    property bool padAction: false
    property bool padButton1: false
    property bool padButton2: false
    property bool padButton3: false

    // what the game reads
    readonly property bool goLeft: keyLeft || padX < -0.5
    readonly property bool goRight: keyRight || padX > 0.5
    readonly property bool goUp: keyUp || padY < -0.5
    readonly property bool goDown: keyDown || padY > 0.5
    readonly property bool action: keyAction || padAction
    readonly property bool button1: padButton1
    readonly property bool button2: padButton2
    readonly property bool button3: padButton3

    focus: true
    // take the keyboard as soon as the game is shown
    Component.onCompleted: forceActiveFocus()
    Keys.onPressed: function (event) { setKey(event.key, true); event.accepted = true }
    Keys.onReleased: function (event) { setKey(event.key, false); event.accepted = true }

    function setKey(key, down) {
        switch (key) {
        case Qt.Key_Left: keyLeft = down; break
        case Qt.Key_Right: keyRight = down; break
        case Qt.Key_Up: keyUp = down; break
        case Qt.Key_Down: keyDown = down; break
        case Qt.Key_Space:
        case Qt.Key_Return:
        case Qt.Key_Enter: keyAction = down; break
        }
    }

    Connections {
        target: typeof Gamepad !== "undefined" ? Gamepad : null
        function onButton(number, pressed) {
            if (number === 0) loop.padAction = pressed
            else if (number === 1) loop.padButton1 = pressed
            else if (number === 2) loop.padButton2 = pressed
            else if (number === 3) loop.padButton3 = pressed
        }
        function onAxis(number, value) {
            if (number === 0) loop.padX = value
            else if (number === 1) loop.padY = value
        }
    }

    FrameAnimation {
        id: frames
        running: loop.running && loop.visible
        property real last: 0
        property real acc: 0
        onRunningChanged: last = elapsedTime
        onTriggered: {
            const now = elapsedTime
            let frame = Math.min(now - last, loop.maxFrame)
            last = now
            acc += frame
            while (acc >= loop.dt) {
                loop.tick(loop.dt)
                acc -= loop.dt
            }
        }
    }
}
