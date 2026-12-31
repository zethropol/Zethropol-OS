pragma Singleton
import QtCore
import QtQuick

QtObject {
    id: themeRoot

    // Instant in-app theme toggle: false = Neon Navy (default), true = Amber Night
    property bool amberMode: false

    property Settings themeSettings: Settings {
        category: "Appearance"
        property alias amberMode: themeRoot.amberMode
    }

    readonly property color bgPrimary: amberMode ? "#070606" : "#0B132B"
    readonly property color bgSurface: amberMode ? "#120E0D" : "#111D3E"
    readonly property color bgSurfaceElevated: amberMode ? "#1B1412" : "#1B2A4A"
    readonly property color accentCyan: amberMode ? "#F59E0B" : "#00E5FF"
    readonly property color accentSoftCyan: amberMode ? "#FBBF24" : "#72F1FF"
    readonly property color accentBlue: amberMode ? "#D97706" : "#2979FF"
    readonly property color accentDeepBlue: amberMode ? "#92400E" : "#1554C0"
    readonly property color accentViolet: amberMode ? "#B45309" : "#8055D9"
    readonly property color chromeSilver: amberMode ? "#E7D5C9" : "#DCE3EB"
    readonly property color chromeBorder: amberMode ? "#55D97706" : "#4438BDF8"
    readonly property color neonShadow: amberMode ? "#55D97706" : "#4838BDF8"
    readonly property color textPrimary: amberMode ? "#E7D5C9" : "#F5F8FC"
    readonly property color textSecondary: amberMode ? "#9C8577" : "#AEB8C5"

    // Semantic status colors
    readonly property color statusLive: "#20D6A0"
    readonly property color statusStale: "#FFB547"
    readonly property color statusError: "#FF5268"
    readonly property color statusInfo: "#48A8FF"
    readonly property color statusDisabled: "#657187"

    // Retro Green Circular Radar palette
    readonly property color radarBg: "#031008"
    readonly property color radarGrid: "#124A24"
    readonly property color radarPhosphor: "#00FF66"
    readonly property color radarDim: "#0C7A38"
}
