import QtQuick
import QtQuick.Window
import org.kde.kwin as KWin

Item {
    id: scriptRoot

    property bool glowEnabled: Boolean(KWin.KWin.readConfig("enabled", true))
    property string glowMode: String(KWin.KWin.readConfig("mode", "breathe"))
    property real glowIntensity: Math.max(0.10, Math.min(1.0, Number(KWin.KWin.readConfig("intensity", 0.90))))
    property int glowThickness: Math.max(1, Math.min(8, Number(KWin.KWin.readConfig("thicknessPx", 4))))
    property real glowSpeed: Math.max(0.25, Math.min(3.0, Number(KWin.KWin.readConfig("speed", 1.0))))
    property string fullscreenPolicy: String(KWin.KWin.readConfig("fullscreenPolicy", "disable"))
    property bool lowResourceMode: Boolean(KWin.KWin.readConfig("lowResourceMode", false))
    property string primaryColor: String(KWin.KWin.readConfig("primaryColor", "#00E5FF"))
    property string secondaryColor: String(KWin.KWin.readConfig("secondaryColor", "#2979FF"))
    property string accentColor: String(KWin.KWin.readConfig("accentColor", "#7C4DFF"))

    property var trackedWindow: KWin.Workspace.activeWindow
    property real pulsePhase: 0.0

    function reloadConfig() {
        glowEnabled = Boolean(KWin.KWin.readConfig("enabled", true))
        glowMode = String(KWin.KWin.readConfig("mode", "breathe"))
        glowIntensity = Math.max(0.10, Math.min(1.0, Number(KWin.KWin.readConfig("intensity", 0.90))))
        glowThickness = Math.max(1, Math.min(8, Number(KWin.KWin.readConfig("thicknessPx", 4))))
        glowSpeed = Math.max(0.25, Math.min(3.0, Number(KWin.KWin.readConfig("speed", 1.0))))
        fullscreenPolicy = String(KWin.KWin.readConfig("fullscreenPolicy", "disable"))
        lowResourceMode = Boolean(KWin.KWin.readConfig("lowResourceMode", false))
        primaryColor = String(KWin.KWin.readConfig("primaryColor", "#00E5FF"))
        secondaryColor = String(KWin.KWin.readConfig("secondaryColor", "#2979FF"))
        accentColor = String(KWin.KWin.readConfig("accentColor", "#7C4DFF"))
    }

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
        if (lowResourceMode || Screen.width <= 1366 || Screen.height <= 768) return Math.min(glowThickness, 4)
        return glowThickness
    }

    readonly property real effectiveOpacity: {
        if (!shouldShow) return 0.0
        if (isFullscreen && fullscreenPolicy === "dim") return Math.max(0.10, Math.min(0.35, glowIntensity * 0.28))
        if (glowMode === "breathe") {
            return Math.max(0.55, glowIntensity * (0.72 + 0.28 * (0.5 + 0.5 * Math.sin(pulsePhase))))
        }
        return glowIntensity
    }

    readonly property color activeInnerColor: glowMode === "flow"
        ? (Math.cos(pulsePhase) >= 0 ? primaryColor : secondaryColor)
        : primaryColor

    readonly property color activeOuterColor: glowMode === "flow"
        ? (Math.sin(pulsePhase) >= 0 ? secondaryColor : accentColor)
        : secondaryColor

    Connections {
        target: KWin.Workspace
        function onWindowActivated(win) {
            scriptRoot.trackedWindow = win
        }
    }

    Connections {
        target: KWin.Options
        ignoreUnknownSignals: true
        function onConfigChanged() {
            scriptRoot.reloadConfig()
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

        readonly property int pad: scriptRoot.effectiveThickness + 4
        x: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.x - pad) : 0
        y: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.y - pad) : 0
        width: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.width + pad * 2) : 0
        height: scriptRoot.trackedWindow ? Math.round(scriptRoot.trackedWindow.height + pad * 2) : 0

        // Layer 1: Wide soft ambient outer halo
        Rectangle {
            anchors.fill: parent
            radius: 12
            color: "transparent"
            opacity: scriptRoot.effectiveOpacity * 0.42
            border.width: scriptRoot.effectiveThickness + 3
            border.color: scriptRoot.activeOuterColor
        }

        // Layer 2: Mid-band neon glow ring
        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: 10
            color: "transparent"
            opacity: scriptRoot.effectiveOpacity * 0.78
            border.width: scriptRoot.effectiveThickness + 1
            border.color: scriptRoot.activeInnerColor
        }

        // Layer 3: Crisp unmistakable active border strip
        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            radius: 8
            color: "transparent"
            opacity: Math.min(1.0, scriptRoot.effectiveOpacity + 0.15)
            border.width: Math.max(2, scriptRoot.effectiveThickness)
            border.color: scriptRoot.activeInnerColor
        }
    }
}
