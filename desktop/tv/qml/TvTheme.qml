pragma Singleton
import QtQuick

QtObject {
    id: theme

    // 0: Neon Navy, 1: Amber Night, 2: Slate Mist
    property int themeIndex: 0
    readonly property var themeNames: ["Neon Navy", "Amber Night", "Slate Mist"]

    readonly property bool isAmber: themeIndex === 1
    readonly property bool isSlate: themeIndex === 2

    // Core backgrounds
    readonly property color bgBase: isSlate ? "#141B24" : (isAmber ? "#110C07" : "#070C18")
    readonly property color bgDeep: isSlate ? "#0F151C" : (isAmber ? "#0B0704" : "#050914")
    readonly property color bgSurface: isSlate ? "#1F2937" : (isAmber ? "#1C140C" : "#0E172A")
    readonly property color bgSurfaceAlt: isSlate ? "#263244" : (isAmber ? "#24190F" : "#101D38")
    readonly property color bgSurfaceHover: isSlate ? "#2F3E52" : (isAmber ? "#2F2114" : "#162646")
    readonly property color bgInput: isSlate ? "#131A22" : (isAmber ? "#120D08" : "#091022")

    // Borders
    readonly property color borderSubtle: isSlate ? "#334155" : (isAmber ? "#3A2817" : "#1E2E4E")
    readonly property color borderStrong: isSlate ? "#475569" : (isAmber ? "#573C22" : "#2D436E")

    // Typography
    readonly property color textPrimary: isSlate ? "#F1F5F9" : (isAmber ? "#FFF7ED" : "#F5F8FC")
    readonly property color textSecondary: isSlate ? "#94A3B8" : (isAmber ? "#D6B89C" : "#AEB8C5")
    readonly property color textMuted: isSlate ? "#64748B" : (isAmber ? "#9C7E63" : "#7F93B0")
    readonly property color textOnAccent: isSlate ? "#0F172A" : (isAmber ? "#140D07" : "#050A18")

    // Accents & Shadows
    readonly property color accentPrimary: isSlate ? "#7DD3FC" : (isAmber ? "#F59E0B" : "#38BDF8")
    readonly property color accentSecondary: isSlate ? "#38BDF8" : (isAmber ? "#FBBF24" : "#2979FF")
    readonly property color accentSoft: Qt.rgba(accentPrimary.r, accentPrimary.g, accentPrimary.b, 0.16)
    readonly property color shadowColor: Qt.rgba(accentPrimary.r, accentPrimary.g, accentPrimary.b, 0.28)

    // Semantic status colors (preserved across themes)
    readonly property color liveRed: "#EF4444"
    readonly property color dangerRed: "#FF5268"
    readonly property color warningAmber: "#FFB547"
    readonly property color successGreen: "#20D6A0"
}
