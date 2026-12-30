// The QtQuick3D part of Scene3D. Loaded only when the module is installed.
import QtQuick
import QtQuick3D

View3D {
    id: view
    property Item owner: null

    environment: SceneEnvironment {
        clearColor: owner ? owner.skyColor : "#87ceeb"
        backgroundMode: SceneEnvironment.Color
        antialiasingMode: (owner && owner.quality === "high")
            ? SceneEnvironment.MSAA : SceneEnvironment.NoAA
        antialiasingQuality: SceneEnvironment.Medium
    }

    // The camera aims from cameraPos towards cameraLookAt. The angles are
    // computed here, so the aim is correct on every frame.
    readonly property vector3d camFrom: owner ? owner.cameraPos : Qt.vector3d(0, 0, 0)
    readonly property vector3d camTo: owner ? owner.cameraLookAt : Qt.vector3d(0, 0, -1)
    readonly property real camDx: camTo.x - camFrom.x
    readonly property real camDy: camTo.y - camFrom.y
    readonly property real camDz: camTo.z - camFrom.z
    readonly property real camHoriz: Math.sqrt(camDx * camDx + camDz * camDz)

    PerspectiveCamera {
        position: view.camFrom
        fieldOfView: owner ? owner.fieldOfView : 60
        // pitch: negative when looking down; yaw: turn towards the target on X
        eulerRotation.x: Math.atan2(view.camDy, view.camHoriz) * 180 / Math.PI
        eulerRotation.y: -Math.atan2(view.camDx, -view.camDz) * 180 / Math.PI
    }

    DirectionalLight {
        eulerRotation.x: -40
        eulerRotation.y: 30
        castsShadow: owner ? owner.quality === "high" : false
        brightness: 1.0
    }

    Repeater3D {
        model: owner ? owner.models : []
        Model {
            required property var modelData
            source: "#Cube"
            objectName: modelData.id
            position: Qt.vector3d(modelData.x, modelData.y, modelData.z)
            // sx, sy, sz are full sizes in world units; #Cube is 100 units wide
            scale: Qt.vector3d((modelData.sx || 100) / 100, (modelData.sy || 100) / 100, (modelData.sz || 100) / 100)
            materials: DefaultMaterial {
                diffuseColor: modelData.color || "#9a9a9a"
            }
        }
    }
}
