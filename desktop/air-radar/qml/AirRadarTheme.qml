pragma Singleton
import QtCore
import QtQuick

QtObject {
    id: themeRoot

    // Instant in-app theme mode: 0 = Neon Navy (default), 1 = Amber Night, 2 = Slate Mist
    property int themeMode: 0
    readonly property bool amberMode: themeMode === 1
    readonly property bool slateMode: themeMode === 2

    property Settings themeSettings: Settings {
        category: "Appearance"
        property alias themeMode: themeRoot.themeMode
    }

    readonly property color bgPrimary: slateMode ? "#2C3440" : (amberMode ? "#070606" : "#0B132B")
    readonly property color bgSurface: slateMode ? "#36404E" : (amberMode ? "#120E0D" : "#111D3E")
    readonly property color bgSurfaceElevated: slateMode ? "#252C36" : (amberMode ? "#1B1412" : "#1B2A4A")
    readonly property color accentCyan: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#00E5FF")
    readonly property color accentSoftCyan: slateMode ? "#6FB8C7" : (amberMode ? "#FBBF24" : "#72F1FF")
    readonly property color accentBlue: slateMode ? "#6E8EB8" : (amberMode ? "#D97706" : "#2979FF")
    readonly property color accentDeepBlue: slateMode ? "#485466" : (amberMode ? "#92400E" : "#1554C0")
    readonly property color accentViolet: slateMode ? "#8A80B8" : (amberMode ? "#B45309" : "#8055D9")
    readonly property color chromeSilver: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#DCE3EB")
    readonly property color chromeBorder: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color neonShadow: slateMode ? "#47141A22" : (amberMode ? "#55D97706" : "#4838BDF8")
    readonly property color textPrimary: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#F5F8FC")
    readonly property color textSecondary: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#AEB8C5")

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
