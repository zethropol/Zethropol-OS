pragma Singleton
import QtQuick

QtObject {
    // Orbit Chrome – Neon Navy core surfaces
    readonly property color bgBase: "#050A18"
    readonly property color bgSurface: "#0B132B"
    readonly property color bgSurfaceSecondary: "#111D3E"
    readonly property color bgSurfaceHover: "#182854"
    readonly property color bgInput: "#070E22"

    // Typography
    readonly property color textPrimary: "#F0F4FF"
    readonly property color textSecondary: "#8E9EC4"
    readonly property color textMuted: "#5F7199"
    readonly property color textOnChrome: "#050A18"

    // Accents
    readonly property color accentPrimary: "#00E5FF"
    readonly property color accentPrimaryHover: "#4CF0FF"
    readonly property color accentCobalt: "#2979FF"
    readonly property color accentSecondary: "#7C4DFF"

    // Semantic status colors
    readonly property color success: "#00E676"
    readonly property color warning: "#FFEA00"
    readonly property color error: "#FF1744"

    // Borders & controlled cyan glow
    readonly property color borderSubtle: "#1C2B52"
    readonly property color borderStrong: "#2C427A"
    readonly property color borderFocus: "#00E5FF"
    readonly property color cyanGlowSubtle: Qt.rgba(0.0, 0.898, 1.0, 0.16)

    // Metallic surface tokens — Polished Chrome (Orbit white-chrome)
    readonly property color chromeTop: "#F8FBFF"
    readonly property color chromeMid: "#DCE6F5"
    readonly property color chromeBot: "#AEBFD9"
    readonly property color chromeHoverTop: "#FFFFFF"
    readonly property color chromeHoverBot: "#C4D6EE"

    // Metallic surface tokens — Dark Chrome
    readonly property color darkChromeTop: "#1A284D"
    readonly property color darkChromeBot: "#0C1530"
    readonly property color darkChromeHoverTop: "#243769"
    readonly property color darkChromeHoverBot: "#122045"

    readonly property int radiusSm: 8
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
}
