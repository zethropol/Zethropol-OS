pragma Singleton
import QtQuick

QtObject {
    // Orbit Chrome – Neon Navy core surfaces
    readonly property color bgBase: "#050A18"
    readonly property color bgSurface: "#0B132B"
    readonly property color bgSurfaceSecondary: "#111D3E"
    readonly property color bgSurfaceHover: "#182854"
    readonly property color bgInput: "#070E22"
    readonly property color bgInputDisabled: "#0A1024"

    // Typography
    readonly property color textPrimary: "#F0F4FF"
    readonly property color textSecondary: "#8E9EC4"
    readonly property color textMuted: "#5F7199"
    readonly property color textOnChrome: "#050A18"
    readonly property color textOnChromeDisabled: "#C2CCE0"

    // Accents
    readonly property color accentPrimary: "#00E5FF"
    readonly property color accentPrimaryHover: "#4CF0FF"
    readonly property color accentPrimaryPressed: "#00B8D4"
    readonly property color accentCobalt: "#2979FF"
    readonly property color accentSecondary: "#7C4DFF"

    // Semantic status colors
    readonly property color success: "#00E676"
    readonly property color warning: "#FFEA00"
    readonly property color error: "#FF1744"
    readonly property color danger: "#FF1744"
    readonly property color dangerHover: "#FF4569"
    readonly property color dangerPressed: "#D5002F"
    readonly property color dangerGradBot: "#9E0B2C"
    readonly property color dangerDisabledTop: "#4A1E2A"
    readonly property color dangerDisabledBot: "#33141D"
    readonly property color dangerBg: "#2B0B17"
    readonly property color dangerBorder: "#8A1030"

    // Borders & controlled cyan glow
    readonly property color borderSubtle: "#1C2B52"
    readonly property color borderStrong: "#2C427A"
    readonly property color borderFocus: "#00E5FF"
    readonly property color cyanGlowSubtle: Qt.rgba(0.0, 0.898, 1.0, 0.18)
    readonly property color cyanGlowHover: Qt.rgba(0.0, 0.898, 1.0, 0.34)

    // Metallic surface tokens — Polished Chrome (Orbit white-chrome armor)
    readonly property color chromeTop: "#F8FBFF"
    readonly property color chromeMid: "#DCE6F5"
    readonly property color chromeBot: "#AEBFD9"
    readonly property color chromeHoverTop: "#FFFFFF"
    readonly property color chromeHoverMid: "#EAF3FF"
    readonly property color chromeHoverBot: "#C4D6EE"
    readonly property color chromePressedTop: "#C6D3E6"
    readonly property color chromePressedBot: "#95A8C4"
    readonly property color chromeDisabledTop: "#4B5670"
    readonly property color chromeDisabledBot: "#394257"
    readonly property color chromeHighlight: Qt.rgba(1.0, 1.0, 1.0, 0.85)

    // Metallic surface tokens — Brushed Silver
    readonly property color silverTop: "#D2DCEB"
    readonly property color silverBot: "#96A7C2"

    // Metallic surface tokens — Dark Chrome
    readonly property color darkChromeTop: "#1A284D"
    readonly property color darkChromeBot: "#0C1530"
    readonly property color darkChromeHoverTop: "#243769"
    readonly property color darkChromeHoverBot: "#122045"
    readonly property color darkChromePressedTop: "#0F1A38"
    readonly property color darkChromePressedBot: "#081024"
    readonly property color darkChromeDisabled: "#10172B"

    // Spacing & radii
    readonly property int radiusSm: 8
    readonly property int radiusMd: 10
    readonly property int radiusLg: 12
    readonly property int spacingXs: 6
    readonly property int spacingSm: 8
    readonly property int spacingMd: 12
    readonly property int spacingLg: 16
    readonly property int controlHeight: 34
}
