import QtQuick
import QtQuick.Window
import org.kde.kwin as KWin

Item {
    id: scriptRoot

    property bool glowEnabled: KWin.KWin.readConfig("enabled", true)
    property string glowMode: String(KWin.KWin.readConfig("mode", "breathe"))
    property real glowIntensity: Math.max(0.10, Math.min(1.0, Number(KWin.KWin.readConfig("intensity", 0.78))))
    property int glowThickness: Math.max(1, Math.min(8, Number(KWin.KWin.readConfig("thicknessPx", 3))))
    property real glowSpeed: Math.max(0.25, Math.min(3.0, Number(KWin.KWin.readConfig("speed", 1.0))))
    property string fullscreenPolicy: String(KWin.KWin.readConfig("fullscreenPolicy", "disable"))
    property bool lowResourceMode: Boolean(KWin.KWin.readConfig("lowResourceMode", false))

    property var trackedWindow: KWin.Workspace.activeWindow
    property real pulsePhase: 0.0

    readonly property bool isExcludedWindow: {
        if (!trackedWindow) return true
        if (trackedWindow.desktopWindow || trackedWindow.dock || trackedWindow.splash || trackedWindow.minimized)
            return true
        if (trackedWindow.width < 80 || trackedWindow.height < 60)
            return true
        return false
    }

    readonly property bool isFullscreen: trackedWindow ? Boolean(trackedWindow.fullScreen) : false
    readonly property bool shouldShow: {
        if (!glowEnabled || isExcludedWindow) return false
        if (isFullscreen && fullscreenPolicy === "disable") return false
        return true
    }

    readonly property int effectiveThickness: {
        if (isFullscreen && fullscreenPolicy === "dim") return Math.min(glowThickness, 2)
        if (lowResourceMode || Screen.width <= 1366 || Screen.height <= 768) return Math.min(glowThickness, 3)
        return glowThickness
    }

    readonly property real effectiveOpacity: {
        if (!shouldShow) return 0.0
        if (isFullscreen && fullscreenPolicy === "dim") return Math.max(0.08, Math.min(0.35, glowIntensity * 0.28))
        if (glowMode === "breathe") {
            return glowIntensity * (0.62 + 0.38 * (0.5 + 0.5 * Math.sin(pulsePhase)))
        }
        return glowIntensity
    }

    Connections {
        target: KWin.Workspace
        function onWindowActivated(win) {
            scriptRoot.trackedWindow = win
        }
    }

    Timer {
        interval: scriptRoot.lowResourceMode ? 48 : 33
        running: scriptRoot.shouldShow && scriptRoot.glowMode !== "static" && !(scriptRoot.isFullscreen && scriptRoot.fullscreenPolicy === "dim")
        repeat: true
        onTriggered: {
            scriptRoot.pulsePhase = (scriptRoot.pulsePhase + 0.08 * scriptRoot.glowSpeed) % (Math.PI * 2)
        }
    }

    Window {
        id: glowOverlay
        visible: scriptRoot.shouldShow && scriptRoot.trackedWindow !== null
        color: "transparent"
        flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowStaysOnTopHint | Qt.BypassWindowManagerHint | Qt.Tool

        readonly property int pad: scriptRoot.effectiveThickness + 2
        x: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.x - pad) : 0
        y: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.y - pad) : 0
        width: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.width + pad * 2) : 0
        height: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.height + pad * 2) : 0

        // Lightweight outer halo (no heavy Gaussian blur shader)
        Rectangle {
            anchors.fill: parent
            radius: 10
            color: "transparent"
            opacity: scriptRoot.effectiveOpacity * 0.45
            border.width: scriptRoot.effectiveThickness + 1
            border.color: scriptRoot.glowMode === "flow"
                ? (Math.sin(scriptRoot.pulsePhase) >= 0 ? "#00E5FF" : "#7C4DFF")
                : "#2979FF"
        }

        // Crisp Neon Navy inner edge strip
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: 8
            color: "transparent"
            opacity: scriptRoot.effectiveOpacity
            border.width: Math.max(1, scriptRoot.effectiveThickness - 1)
            border.color: scriptRoot.glowMode === "flow"
                ? (Math.cos(scriptRoot.pulsePhase) >= 0 ? "#00E5FF" : "#2979FF")
                : "#00E5FF"
        }
    }
}
