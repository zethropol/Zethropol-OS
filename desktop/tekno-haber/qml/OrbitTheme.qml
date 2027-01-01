pragma Singleton
import QtQuick

QtObject {
    id: theme

    // 0: Neon Navy, 1: Amber Night, 2: Slate Mist
    property int themeIndex: 0
    readonly property var themeNames: ["Neon Navy", "Amber Night", "Slate Mist"]

    readonly property bool isAmber: themeIndex === 1
    readonly property bool isSlate: themeIndex === 2

    // Background gradients & surfaces
    readonly property color bgGradTop: isSlate ? "#1A222D" : (isAmber ? "#16100A" : "#070C18")
    readonly property color bgBase: isSlate ? "#141B24" : (isAmber ? "#110C07" : "#0B1326")
    readonly property color bgGradBot: isSlate ? "#0F151C" : (isAmber ? "#0B0704" : "#070D1B")

    readonly property color bgSurface: isSlate ? "#1F2937" : (isAmber ? "#1C140C" : "#0E172A")
    readonly property color bgSurfaceSecondary: isSlate ? "#263244" : (isAmber ? "#24190F" : "#101D38")
    readonly property color bgSurfaceHover: isSlate ? "#2F3E52" : (isAmber ? "#2F2114" : "#162646")
    readonly property color bgInput: isSlate ? "#131A22" : (isAmber ? "#120D08" : "#091022")

    // Typography
    readonly property color textPrimary: isSlate ? "#F1F5F9" : (isAmber ? "#FFF7ED" : "#F5F8FC")
    readonly property color textSecondary: isSlate ? "#94A3B8" : (isAmber ? "#D6B89C" : "#AEB8C5")
    readonly property color textMuted: isSlate ? "#64748B" : (isAmber ? "#9C7E63" : "#8995A5")
    readonly property color textOnChrome: isSlate ? "#0F172A" : (isAmber ? "#140D07" : "#050A18")

    // Accents & Status
    readonly property color accentPrimary: isSlate ? "#7DD3FC" : (isAmber ? "#F59E0B" : "#38BDF8")
    readonly property color accentPrimaryHover: isSlate ? "#BAE6FD" : (isAmber ? "#FBBF24" : "#7DD3FC")
    readonly property color success: "#20D6A0"
    readonly property color warning: "#FFB547"
    readonly property color error: "#FF5268"
    readonly property color info: "#48A8FF"

    readonly property color borderSubtle: isSlate ? "#334155" : (isAmber ? "#3A2817" : "#1E2E4E")
    readonly property color borderStrong: isSlate ? "#475569" : (isAmber ? "#573C22" : "#2D436E")
    readonly property color cyanGlowSubtle: Qt.rgba(accentPrimary.r, accentPrimary.g, accentPrimary.b, 0.16)
    readonly property color shadowColor: Qt.rgba(accentPrimary.r, accentPrimary.g, accentPrimary.b, 0.27)

    // Button surfaces
    readonly property color chromeTop: accentPrimaryHover
    readonly property color chromeBot: accentPrimary
    readonly property color chromeHoverTop: textPrimary
    readonly property color chromeHoverBot: accentPrimaryHover
    readonly property color btnPrimaryBorder: accentPrimaryHover

    readonly property color darkChromeTop: bgSurfaceSecondary
    readonly property color darkChromeBot: bgSurface
    readonly property color darkChromeHoverTop: bgSurfaceHover
    readonly property color darkChromeHoverBot: bgSurfaceSecondary
}
