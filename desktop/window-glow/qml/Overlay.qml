import QtQuick
import QtQuick.Window

Window {
    id: overlayRoot
    objectName: "windowGlowOverlayRoot"

    // Must remain false until daemon_main attaches LayerShellQt::Window and calls show() once
    visible: false
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus | Qt.Tool

    property real pulsePhase: 0.0

    readonly property int thickness: Math.max(1, OverlayState.effectiveThicknessPx)
    readonly property int pad: thickness + 4

    readonly property real animatedOpacity: {
        if (!OverlayState.visible) return 0.0
        if (OverlayState.effectiveMode === "breathe") {
            return Math.max(0.55, OverlayState.effectiveIntensity * (0.72 + 0.28 * (0.5 + 0.5 * Math.sin(pulsePhase))))
        }
        return OverlayState.effectiveIntensity
    }

    readonly property color activeInnerColor: OverlayState.effectiveMode === "flow"
        ? (Math.cos(pulsePhase) >= 0 ? OverlayState.primaryColor : OverlayState.secondaryColor)
        : OverlayState.primaryColor

    readonly property color activeOuterColor: OverlayState.effectiveMode === "flow"
        ? (Math.sin(pulsePhase) >= 0 ? OverlayState.secondaryColor : OverlayState.accentColor)
        : OverlayState.secondaryColor

    Timer {
        interval: OverlayState.maxFps > 0 ? Math.max(16, Math.round(1000 / OverlayState.maxFps)) : 48
        running: OverlayState.visible && OverlayState.effectiveMode !== "static" && OverlayState.effectiveSpeed > 0
        repeat: true
        onTriggered: {
            overlayRoot.pulsePhase = (overlayRoot.pulsePhase + 0.08 * OverlayState.effectiveSpeed) % (Math.PI * 2)
        }
    }

    Item {
        id: glowFrame
        objectName: "windowGlowActiveFrame"
        visible: OverlayState.visible
        x: OverlayState.windowX - overlayRoot.pad
        y: OverlayState.windowY - overlayRoot.pad
        width: OverlayState.windowWidth + overlayRoot.pad * 2
        height: OverlayState.windowHeight + overlayRoot.pad * 2

        // Layer 1: Wide soft ambient outer halo
        Rectangle {
            objectName: "glowOuterLayer"
            anchors.fill: parent
            radius: 12
            color: "transparent"
            opacity: overlayRoot.animatedOpacity * 0.42
            border.width: overlayRoot.thickness + 3
            border.color: overlayRoot.activeOuterColor
        }

        // Layer 2: Mid-band neon glow ring
        Rectangle {
            objectName: "glowMidLayer"
            anchors.fill: parent
            anchors.margins: 2
            radius: 10
            color: "transparent"
            opacity: overlayRoot.animatedOpacity * 0.78
            border.width: overlayRoot.thickness + 1
            border.color: overlayRoot.activeInnerColor
        }

        // Layer 3: Crisp solid active border strip
        Rectangle {
            objectName: "glowInnerLayer"
            anchors.fill: parent
            anchors.margins: 4
            radius: 8
            color: "transparent"
            opacity: Math.min(1.0, overlayRoot.animatedOpacity + 0.15)
            border.width: Math.max(2, overlayRoot.thickness)
            border.color: overlayRoot.activeInnerColor
        }
    }
}
