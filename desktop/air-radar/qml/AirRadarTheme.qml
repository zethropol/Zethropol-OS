pragma Singleton
import QtQuick

QtObject {
    id: themeRoot

    property SystemPalette sysPal: SystemPalette {
        colorGroup: SystemPalette.Active
    }

    // Dynamic system-theme-aware palette (adapts automatically to Neon Navy, Amber Night, etc.)
    readonly property color bgPrimary: sysPal.window
    readonly property color bgSurface: sysPal.alternateBase
    readonly property color bgSurfaceElevated: sysPal.button
    readonly property color accentCyan: sysPal.highlight
    readonly property color accentSoftCyan: Qt.lighter(sysPal.highlight, 1.25)
    readonly property color accentBlue: sysPal.highlight
    readonly property color accentDeepBlue: Qt.darker(sysPal.highlight, 1.35)
    readonly property color accentViolet: Qt.darker(sysPal.highlight, 1.15)
    readonly property color chromeSilver: sysPal.windowText
    readonly property color chromeBorder: Qt.rgba(sysPal.highlight.r, sysPal.highlight.g, sysPal.highlight.b, 0.35)
    readonly property color neonShadow: Qt.rgba(sysPal.highlight.r, sysPal.highlight.g, sysPal.highlight.b, 0.32)
    readonly property color textPrimary: sysPal.windowText
    readonly property color textSecondary: sysPal.placeholderText

    // Semantic status colors (kept constant for universal meaning)
    readonly property color statusLive: "#20D6A0"
    readonly property color statusStale: "#FFB547"
    readonly property color statusError: "#FF5268"
    readonly property color statusInfo: "#48A8FF"
    readonly property color statusDisabled: "#657187"

    // Retro Green Circular Radar palette (semantic phosphor radar)
    readonly property color radarBg: "#031008"
    readonly property color radarGrid: "#124A24"
    readonly property color radarPhosphor: "#00FF66"
    readonly property color radarDim: "#0C7A38"
}
