// Bounce: a ball you steer with the arrow keys or a gamepad.
// It plays a sound when it hits a wall, and background music.
import QtQuick
import Caspian

CaspianApp {
    id: app
    title: "Bounce"

    property real score: 0

    Rectangle {
        anchors.fill: parent
        color: "#101018"
    }

    Item {
        id: field
        anchors.fill: parent
        anchors.margins: app.u * 2
        anchors.topMargin: app.u * 6

        Rectangle {
            id: ball
            width: app.u * 4
            height: width
            radius: width / 2
            color: "#f5c542"
            x: (field.width - width) / 2
            y: (field.height - height) / 2
            property real vx: 160
            property real vy: 120
        }

        Label {
            anchors.top: parent.top
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Bounces: " + app.score
        }
    }

    GameLoop {
        id: loop
        anchors.fill: parent
        onTick: function (dt) {
            // steering: arrows, gamepad stick, or the action button for a speed boost
            const boost = loop.action ? 1.6 : 1.0
            if (loop.goLeft) ball.vx -= 300 * dt
            if (loop.goRight) ball.vx += 300 * dt
            if (loop.goUp) ball.vy -= 300 * dt
            if (loop.goDown) ball.vy += 300 * dt

            ball.x += ball.vx * boost * dt
            ball.y += ball.vy * boost * dt

            let hit = false
            if (ball.x < 0) { ball.x = 0; ball.vx = Math.abs(ball.vx); hit = true }
            if (ball.x > field.width - ball.width) { ball.x = field.width - ball.width; ball.vx = -Math.abs(ball.vx); hit = true }
            if (ball.y < 0) { ball.y = 0; ball.vy = Math.abs(ball.vy); hit = true }
            if (ball.y > field.height - ball.height) { ball.y = field.height - ball.height; ball.vy = -Math.abs(ball.vy); hit = true }

            if (hit) {
                app.score += 1
                Audio.playSound("sounds/bounce.wav", 0.8)
            }
        }
    }

    Component.onCompleted: {
        // music starts quietly; if the device has no audio, the call just returns false
        Audio.playMusic("sounds/loop.wav", true, 0.2)
    }
}
