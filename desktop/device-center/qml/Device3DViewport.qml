import QtQuick

Rectangle {
    id: viewport
    objectName: "device3DViewport"

    required property string deviceType
    required property bool isOnline
    property bool active: true
    property bool quick3dEnabled: false

    readonly property bool use3D: active && visible && quick3dEnabled

    radius: 18
    color: "#050818"
    border.width: 2
    border.color: isOnline ? "#00E5FF" : "#8055D9"
    clip: true

    // Only instantiate View3D when active, visible, and hardware Quick3D is available.
    // Switching to multi-device view sets active=false and releases GPU resources immediately.
    Loader {
        id: sceneLoader
        objectName: "device3DSceneLoader"
        anchors.fill: parent
        active: viewport.use3D
        source: viewport.use3D ? "Device3DScene.qml" : ""
        onLoaded: {
            if (item) {
                item.deviceType = Qt.binding(function() { return viewport.deviceType })
                item.isOnline = Qt.binding(function() { return viewport.isOnline })
            }
        }
    }

    // Safe lightweight Orbit Chrome fallback when Quick3D is unavailable or software/offscreen
    Item {
        objectName: "device3DFallback"
        anchors.fill: parent
        visible: !viewport.use3D || sceneLoader.status !== Loader.Ready

        Rectangle {
            anchors.centerIn: parent
            width: viewport.deviceType === "phone" ? 44 : (viewport.deviceType === "tablet" ? 68 : 74)
            height: viewport.deviceType === "phone" ? 76 : (viewport.deviceType === "tablet" ? 50 : 48)
            radius: 8
            border.width: 2
            border.color: "#C6D8F0"
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#1A2B5E" }
                GradientStop { position: 1.0; color: "#080E29" }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: 4
                radius: 4
                color: "#050818"
                border.width: 1
                border.color: viewport.isOnline ? "#00E5FF" : "#8055D9"
            }
        }
    }
}
