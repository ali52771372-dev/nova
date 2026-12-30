// Racer3D: a simple 3D car on a road, built with the Caspian Scene3D component.
// Keys or gamepad steer left and right; the car drives forward by itself.
import QtQuick
import Caspian

CaspianApp {
    id: app
    title: "مسابقه‌ی ۳بعدی"

    property real carX: 0
    property real carZ: 0
    property real speed: 260           // units per second
    property real steer: 0
    property int score: 0
    property int crashes: 0
    property real invulnerable: 0
    property var obstacles: []
    readonly property real roadHalf: 180

    function spawnObstacles() {
        var list = []
        for (var i = 0; i < 12; i++) {
            list.push({ id: "o" + i, x: ((i * 37) % 3 - 1) * 150, y: 20,
                        z: -i * 300 - 400, sx: 90, sy: 60, sz: 90, color: "#ffcc33" })
        }
        obstacles = list
    }
    Component.onCompleted: spawnObstacles()

    // Fixed-step loop from the SDK (60 times per second)
    GameLoop {
        id: loop
        anchors.fill: parent
        onTick: function (dt) {
            var turn = (loop.goLeft ? -1 : 0) + (loop.goRight ? 1 : 0)
            app.steer = turn
            app.carX = Math.max(-roadHalf, Math.min(roadHalf, app.carX + turn * 220 * dt))
            app.carZ -= app.speed * dt
            app.score = Math.floor(-app.carZ / 10)
            if (app.invulnerable > 0) app.invulnerable -= dt

            // collide with obstacles (car is 60 wide and 90 long)
            var car = { x: app.carX, y: 20, z: app.carZ, sx: 60, sy: 40, sz: 90 }
            for (var i = 0; i < app.obstacles.length && app.invulnerable <= 0; i++) {
                if (scene.boxHit(car, app.obstacles[i])) {
                    app.crashes += 1
                    app.invulnerable = 1.0
                    app.speed = Math.max(120, app.speed - 40)
                }
            }
            // recycle the road: move obstacles behind the car forward
            if (app.carZ < -4000) {
                app.carZ = 0
                app.spawnObstacles()
            }
        }
    }

    Scene3D {
        id: scene
        anchors.fill: parent
        quality: "low"
        skyColor: "#87ceeb"
        cameraPos: Qt.vector3d(app.carX * 0.5, 170, app.carZ + 420)
        cameraLookAt: Qt.vector3d(app.carX * 0.5, 0, app.carZ - 200)
        models: [{ id: "road", x: 0, y: -10, z: -2000, sx: 440, sy: 5, sz: 8000, color: "#444950" },
                 { id: "car", x: app.carX, y: 20, z: app.carZ, sx: 60, sy: 40, sz: 90,
                   color: app.invulnerable > 0 ? "#ffffff" : "#e03030" }]
                .concat(app.obstacles.map(function (o) {
                    return { id: o.id, x: o.x, y: o.y, z: o.z, sx: o.sx, sy: o.sy, sz: o.sz, color: o.color }
                }))
    }

    Label {
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: 16
        text: "امتیاز " + app.score + "   برخورد " + app.crashes
    }
}
