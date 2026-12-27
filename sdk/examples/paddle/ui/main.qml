import QtQuick
import Caspian

CaspianApp {
    id: app
    heading: "امتیاز: " + score + "   رکورد: " + best
    property int score: 0
    property int best: Storage.load("best", 0)
    property bool playing: false
    property real vx: 0
    property real vy: 0

    function start() {
        score = 0
        ball.x = field.width / 2
        ball.y = field.height / 4
        vx = field.width / 170 * (Math.random() < 0.5 ? -1 : 1)
        vy = field.height / 150
        playing = true
    }
    function step() {
        ball.x += vx
        ball.y += vy
        if (ball.x <= 0 || ball.x + ball.width >= field.width) {
            vx = -vx
            ball.x = Math.max(0, Math.min(field.width - ball.width, ball.x))
        }
        if (ball.y <= 0) {
            vy = Math.abs(vy)
        } else if (vy > 0 && ball.y + ball.height >= paddle.y) {
            if (ball.x + ball.width > paddle.x && ball.x < paddle.x + paddle.width) {
                vy = -Math.min(Math.abs(vy) * 1.05, field.height / 60)
                score += 1
            } else {
                playing = false
                if (score > best) {
                    best = score
                    Storage.save("best", best)
                }
            }
        }
    }

    // the game loop; it pauses by itself when the app is not in front
    Timer {
        interval: 16
        repeat: true
        running: app.playing && app.active
        onTriggered: app.step()
    }
    Rectangle {
        id: field
        anchors.fill: parent
        color: "transparent"
        border.color: "#808080"
        LayoutMirroring.enabled: false
        LayoutMirroring.childrenInherit: true
        Rectangle {
            id: ball
            width: app.u
            height: width
            radius: width / 2
            color: Ui.accent
            visible: app.playing
        }
        Rectangle {
            id: paddle
            width: field.width / 4
            height: app.u * 0.6
            x: (field.width - width) / 2
            y: field.height - height * 3
            color: Ui.accent
        }
        MouseArea {
            anchors.fill: parent
            function move(px) {
                paddle.x = Math.max(0, Math.min(field.width - paddle.width, px - paddle.width / 2))
            }
            onPressed: (m) => move(m.x)
            onPositionChanged: (m) => move(m.x)
        }
        Button {
            anchors.centerIn: parent
            visible: !app.playing
            primary: true
            text: "شروع"
            onClicked: app.start()
        }
    }
}
