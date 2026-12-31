pragma Singleton
import QtQuick

QtObject {
    // Calming Neon Navy v0.2.0 glass surfaces
    readonly property color bgBase: "#070C18"
    readonly property color bgSurface: "#0E172A"
    readonly property color bgSurfaceSecondary: "#101D38"
    readonly property color bgSurfaceHover: "#16274B"
    readonly property color bgInput: "#091020"

    // Typography
    readonly property color textPrimary: "#F8FAFC"
    readonly property color textSecondary: "#94A3B8"
    readonly property color textMuted: "#64748B"
    readonly property color textOnChrome: "#F8FAFC"

    // Neon Accents
    readonly property color accentPrimary: "#38BDF8"
    readonly property color accentPrimaryHover: "#7DD3FC"
    readonly property color accentCobalt: "#2563EB"
    readonly property color accentDeepBlue: "#1D4ED8"
    readonly property color accentSecondary: "#8055D9"

    // Semantic status colors
    readonly property color success: "#10B981"
    readonly property color warning: "#F59E0B"
    readonly property color error: "#EF4444"
    readonly property color info: "#38BDF8"
    readonly property color disabled: "#64748B"

    // Borders & subtle neon drop-shadow tokens
    readonly property color borderSubtle: "#2B38BDF8"
    readonly property color borderStrong: "#4838BDF8"
    readonly property color borderFocus: "#38BDF8"
    readonly property color cyanGlowSubtle: Qt.rgba(0.22, 0.74, 0.97, 0.16)
    readonly property color neonShadow: "#4838BDF8"

    // Primary gradient tokens
    readonly property color chromeTop: "#0EA5E9"
    readonly property color chromeMid: "#0284C7"
    readonly property color chromeBot: "#1D4ED8"
    readonly property color chromeHoverTop: "#38BDF8"
    readonly property color chromeHoverBot: "#2563EB"

    // Dark glass button tokens
    readonly property color darkChromeTop: "#112244"
    readonly property color darkChromeBot: "#0B162E"
    readonly property color darkChromeHoverTop: "#1A356B"
    readonly property color darkChromeHoverBot: "#102348"

    readonly property int radiusSm: 8
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
}
