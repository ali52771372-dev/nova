// GameSprite: a moving item for games. Put your visuals inside it.
//
//   GameSprite {
//       id: ball
//       width: 24; height: 24
//       vx: 180; vy: -120
//       bounds: Qt.rect(0, 0, arena.width, arena.height)
//       Rectangle { anchors.fill: parent; color: "white"; radius: 12 }
//   }
//
//   GameLoop { onTick: function (dt) { ball.step(dt) } }
//
// step(dt) moves the sprite by its velocity (pixels per second). When
// bounce is true it reflects off the edges of bounds. overlaps(other) checks
// whether two sprites touch (rectangles, cheap and fine for a few hundred).
import QtQuick

Item {
    id: sprite

    property real vx: 0          // pixels per second
    property real vy: 0
    property bool bounce: true
    property rect bounds: Qt.rect(0, 0, 0, 0)   // empty means no edges

    function step(dt) {
        x += vx * dt
        y += vy * dt
        if (bounds.width <= 0 || bounds.height <= 0 || !bounce) return
        if (x < bounds.x) { x = bounds.x; vx = Math.abs(vx) }
        if (x + width > bounds.x + bounds.width) { x = bounds.x + bounds.width - width; vx = -Math.abs(vx) }
        if (y < bounds.y) { y = bounds.y; vy = Math.abs(vy) }
        if (y + height > bounds.y + bounds.height) { y = bounds.y + bounds.height - height; vy = -Math.abs(vy) }
    }

    function overlaps(other) {
        return x < other.x + other.width && other.x < x + width
            && y < other.y + other.height && other.y < y + height
    }
}
