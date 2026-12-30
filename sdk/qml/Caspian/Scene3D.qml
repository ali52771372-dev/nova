// Scene3D: a small 3D scene with a camera, a light and simple boxes.
//
//   Scene3D {
//       anchors.fill: parent
//       quality: "low"                       // "low" on Raspberry Pi 3, "high" on phones
//       cameraPos: Qt.vector3d(0, 180, car.z + 420)
//       cameraLookAt: Qt.vector3d(0, 0, car.z)
//       models: [
//           { id: "road", x: 0, y: -10, z: -800, sx: 220, sy: 5, sz: 4000, color: "#444950" },
//           { id: "car",  x: 0, y: 20, z: car.z, sx: 60, sy: 40, sz: 90, color: "#e03030" }
//       ]
//   // sx, sy, sz are full sizes in world units (a 100-unit box is one cube).
//   }
//
// The same QML runs on every device; `quality` only changes how much work the
// renderer does. Needs the qt6-qtquick3d package. If it is missing, a short
// message is shown instead of breaking the whole app.
import QtQuick

Item {
    id: scene

    property string quality: "low"          // "low" or "high"
    property var models: []                 // { id, x, y, z, sx, sy, sz, color }, sizes in world units
    property vector3d cameraPos: Qt.vector3d(0, 200, 400)
    property vector3d cameraLookAt: Qt.vector3d(0, 0, 0)
    property real fieldOfView: 60
    property color skyColor: "#87ceeb"
    readonly property bool unavailable: loader.status === Loader.Error

    // Overlap test for two boxes. Each box is { x, y, z, sx, sy, sz } where
    // sx, sy, sz are full sizes. Use it for car-vs-obstacle checks.
    function boxHit(a, b) {
        return Math.abs(a.x - b.x) * 2 < (a.sx + b.sx)
            && Math.abs(a.y - b.y) * 2 < (a.sy + b.sy)
            && Math.abs(a.z - b.z) * 2 < (a.sz + b.sz)
    }

    Loader {
        id: loader
        anchors.fill: parent
        source: "Scene3DView.qml"
        onLoaded: {
            item.owner = scene
        }
    }

    Text {
        anchors.centerIn: parent
        visible: scene.unavailable
        color: "#333"
        text: "3D graphics are not available on this system"
    }
}
