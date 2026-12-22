pragma Singleton
import QtQuick

QtObject {
    // Orbit Chrome – Neon Navy core surfaces (Ana pencere #0B132B, İkincil panel #111D3E)
    readonly property color bgBase: "#0B132B"
    readonly property color bgSurface: "#111D3E"
    readonly property color bgSurfaceSecondary: "#1B2A4A"
    readonly property color bgSurfaceHover: "#253653"
    readonly property color bgInput: "#050A18"

    // Typography (Orbit Chrome)
    readonly property color textPrimary: "#F5F8FC"
    readonly property color textSecondary: "#AEB8C5"
    readonly property color textMuted: "#8995A5"
    readonly property color textOnChrome: "#050A18"

    // Neon Accents
    readonly property color accentPrimary: "#00E5FF"
    readonly property color accentPrimaryHover: "#72F1FF"
    readonly property color accentCobalt: "#2979FF"
    readonly property color accentDeepBlue: "#1554C0"
    readonly property color accentSecondary: "#8055D9"

    // Semantic status colors
    readonly property color success: "#20D6A0"
    readonly property color warning: "#FFB547"
    readonly property color error: "#FF5268"
    readonly property color info: "#48A8FF"
    readonly property color disabled: "#657187"

    // Borders & controlled cyan glow
    readonly property color borderSubtle: "#253653"
    readonly property color borderStrong: "#515D6D"
    readonly property color borderFocus: "#00E5FF"
    readonly property color cyanGlowSubtle: Qt.rgba(0.0, 0.898, 1.0, 0.16)

    // Metallic surface tokens — Polished Chrome (Orbit Chrome)
    readonly property color chromeTop: "#F5F8FC"
    readonly property color chromeMid: "#DCE3EB"
    readonly property color chromeBot: "#AEB8C5"
    readonly property color chromeHoverTop: "#F5F8FC"
    readonly property color chromeHoverBot: "#C2CBD6"

    // Metallic surface tokens — Dark Chrome
    readonly property color darkChromeTop: "#1B2A4A"
    readonly property color darkChromeBot: "#0B132B"
    readonly property color darkChromeHoverTop: "#253653"
    readonly property color darkChromeHoverBot: "#111D3E"

    readonly property int radiusSm: 8
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
}
