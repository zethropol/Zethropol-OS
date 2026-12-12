import QtQuick
import QtQuick3D

Item {
    id: sceneRoot
    objectName: "device3DScene"

    required property string deviceType
    required property bool isOnline

    property real targetYaw: -22
    property real targetPitch: 12
    property real cameraZ: 300

    View3D {
        id: view3d
        anchors.fill: parent
        camera: mainCamera

        environment: SceneEnvironment {
            clearColor: "#050818"
            backgroundMode: SceneEnvironment.Color
            antialiasingMode: SceneEnvironment.NoAA
        }

        PerspectiveCamera {
            id: mainCamera
            position: Qt.vector3d(0, 18, sceneRoot.cameraZ)
            eulerRotation.x: -4
            clipNear: 10
            clipFar: 1200
            Behavior on position.z {
                NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
            }
        }

        // Orbit Chrome – Neon Navy 3-point lighting
        DirectionalLight {
            eulerRotation: Qt.vector3d(-32, -28, 0)
            brightness: 1.35
            color: "#EAF2FF"
        }
        PointLight {
            position: Qt.vector3d(160, 70, 120)
            brightness: 2.2
            color: sceneRoot.isOnline ? "#00E5FF" : "#8055D9"
        }
        PointLight {
            position: Qt.vector3d(-150, -40, 110)
            brightness: 1.2
            color: "#2979FF"
        }

        // Shared PBR materials
        PrincipledMaterial {
            id: chromeBodyMat
            baseColor: "#C6D8F0"
            metalness: 0.90
            roughness: 0.22
        }
        PrincipledMaterial {
            id: darkFrameMat
            baseColor: "#141F47"
            metalness: 0.72
            roughness: 0.30
        }
        PrincipledMaterial {
            id: screenGlassMat
            baseColor: "#080E29"
            metalness: 0.15
            roughness: 0.08
            emissiveFactor: sceneRoot.isOnline ? Qt.vector3d(0.0, 0.22, 0.28) : Qt.vector3d(0.12, 0.06, 0.22)
        }
        PrincipledMaterial {
            id: lensMat
            baseColor: "#050818"
            metalness: 0.35
            roughness: 0.05
        }
        PrincipledMaterial {
            id: accentGlowMat
            baseColor: sceneRoot.isOnline ? "#00E5FF" : "#8055D9"
            metalness: 0.2
            roughness: 0.2
            emissiveFactor: sceneRoot.isOnline ? Qt.vector3d(0.0, 0.75, 0.9) : Qt.vector3d(0.45, 0.25, 0.75)
        }

        Node {
            id: deviceModelRoot
            eulerRotation.y: sceneRoot.targetYaw
            eulerRotation.x: sceneRoot.targetPitch

            Behavior on eulerRotation.y {
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
            }
            Behavior on eulerRotation.x {
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
            }

            // 1. PHONE (realistic 9:19.5 slim smartphone + camera module)
            Node {
                visible: sceneRoot.deviceType === "phone"
                Model {
                    source: "#Cube"
                    scale: Qt.vector3d(0.76, 1.62, 0.09)
                    materials: [chromeBodyMat]
                }
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, 0, 4.7)
                    scale: Qt.vector3d(0.70, 1.52, 0.01)
                    materials: [screenGlassMat]
                }
                // Camera island on rear
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(-18, 48, -5.5)
                    scale: Qt.vector3d(0.22, 0.36, 0.04)
                    materials: [darkFrameMat]
                }
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(-18, 56, -7.2)
                    eulerRotation.x: 90
                    scale: Qt.vector3d(0.11, 0.03, 0.11)
                    materials: [lensMat]
                }
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(-18, 40, -7.2)
                    eulerRotation.x: 90
                    scale: Qt.vector3d(0.11, 0.03, 0.11)
                    materials: [lensMat]
                }
            }

            // 2. TABLET (realistic 16:10 thin tablet)
            Node {
                visible: sceneRoot.deviceType === "tablet"
                Model {
                    source: "#Cube"
                    scale: Qt.vector3d(1.75, 1.18, 0.08)
                    materials: [chromeBodyMat]
                }
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, 0, 4.2)
                    scale: Qt.vector3d(1.63, 1.06, 0.01)
                    materials: [screenGlassMat]
                }
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(0, 55, 4.6)
                    eulerRotation.x: 90
                    scale: Qt.vector3d(0.03, 0.01, 0.03)
                    materials: [lensMat]
                }
            }

            // 3. LAPTOP (hinged ultrabook with display lid + keyboard deck)
            Node {
                visible: sceneRoot.deviceType === "laptop"
                // Base deck
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, -36, 18)
                    scale: Qt.vector3d(1.85, 0.08, 1.22)
                    materials: [chromeBodyMat]
                }
                // Keyboard recess
                Model {
                    source: "#Cube"
                    position: Qt.vector3d(0, -31.5, 10)
                    scale: Qt.vector3d(1.58, 0.01, 0.62)
                    materials: [darkFrameMat]
                }
                // Display lid
                Node {
                    position: Qt.vector3d(0, -32, -42)
                    eulerRotation.x: -14
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0, 56, 0)
                        scale: Qt.vector3d(1.85, 1.14, 0.06)
                        materials: [chromeBodyMat]
                    }
                    Model {
                        source: "#Cube"
                        position: Qt.vector3d(0, 56, 3.2)
                        scale: Qt.vector3d(1.73, 1.02, 0.01)
                        materials: [screenGlassMat]
                    }
                }
            }

            // 4. GENERIC (Orbit Chrome hardware node with cyan status ring)
            Node {
                visible: sceneRoot.deviceType !== "phone"
                         && sceneRoot.deviceType !== "tablet"
                         && sceneRoot.deviceType !== "laptop"
                Model {
                    source: "#Cube"
                    scale: Qt.vector3d(1.15, 0.85, 0.85)
                    materials: [chromeBodyMat]
                }
                Model {
                    source: "#Cylinder"
                    position: Qt.vector3d(0, 0, 43)
                    eulerRotation.x: 90
                    scale: Qt.vector3d(0.45, 0.03, 0.45)
                    materials: [accentGlowMat]
                }
            }
        }
    }

    // Controlled user drag rotation (no continuous idle animation!)
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.OpenHandCursor
        property real lastX: 0
        property real lastY: 0
        onPressed: (mouse) => {
            cursorShape = Qt.ClosedHandCursor
            lastX = mouse.x
            lastY = mouse.y
        }
        onPositionChanged: (mouse) => {
            if (!pressed) return
            sceneRoot.targetYaw += (mouse.x - lastX) * 0.55
            sceneRoot.targetPitch = Math.max(-35, Math.min(35, sceneRoot.targetPitch + (mouse.y - lastY) * 0.35))
            lastX = mouse.x
            lastY = mouse.y
        }
        onReleased: cursorShape = Qt.OpenHandCursor
    }

    // Clamped zoom
    WheelHandler {
        onWheel: (event) => {
            const delta = event.angleDelta.y > 0 ? -24 : 24
            sceneRoot.cameraZ = Math.max(210, Math.min(420, sceneRoot.cameraZ + delta))
        }
    }
}
