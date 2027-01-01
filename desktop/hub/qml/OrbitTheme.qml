pragma Singleton
import QtQuick
import QtCore

QtObject {
    id: theme

    property Settings _settings: Settings {
        category: "Appearance"
        property string themeName: "Neon Navy"
    }

    property string themeName: _settings.themeName
    onThemeNameChanged: {
        if (_settings.themeName !== themeName) _settings.themeName = themeName
    }

    readonly property var _palettes: ({
        "Neon Navy": {
            gradTop: "#070C18", gradMid: "#0B1326", gradBot: "#070D1B",
            bgBase: "#070C18", bgSurface: "#0E172A", bgSurfaceSecondary: "#101D38",
            bgSurfaceHover: "#16274B", bgInput: "#091020",
            textPrimary: "#F8FAFC", textSecondary: "#94A3B8", textMuted: "#64748B",
            accentPrimary: "#38BDF8", accentPrimaryHover: "#7DD3FC",
            borderSubtle: "#2B38BDF8", borderStrong: "#4838BDF8",
            neonShadow: "#5538BDF8", cyanGlowSubtle: Qt.rgba(0.22, 0.74, 0.97, 0.16),
            chromeTop: "#0EA5E9", chromeMid: "#0284C7", chromeBot: "#1D4ED8",
            chromeHoverTop: "#38BDF8", chromeHoverBot: "#2563EB",
            darkChromeTop: "#112244", darkChromeBot: "#0B162E",
            darkChromeHoverTop: "#1A356B", darkChromeHoverBot: "#102348"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgBase: "#140E08", bgSurface: "#231910", bgSurfaceSecondary: "#2B1F14",
            bgSurfaceHover: "#36271A", bgInput: "#19120B",
            textPrimary: "#FEF3C7", textSecondary: "#D6B892", textMuted: "#9A7E5C",
            accentPrimary: "#F59E0B", accentPrimaryHover: "#FBBF24",
            borderSubtle: "#33F59E0B", borderStrong: "#55F59E0B",
            neonShadow: "#55F59E0B", cyanGlowSubtle: Qt.rgba(0.96, 0.62, 0.04, 0.16),
            chromeTop: "#F59E0B", chromeMid: "#D97706", chromeBot: "#B45309",
            chromeHoverTop: "#FBBF24", chromeHoverBot: "#D97706",
            darkChromeTop: "#2E2115", darkChromeBot: "#21170E",
            darkChromeHoverTop: "#3D2B1B", darkChromeHoverBot: "#2B1E13"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgBase: "#2C3440", bgSurface: "#36404E", bgSurfaceSecondary: "#2E3744",
            bgSurfaceHover: "#3F4B5C", bgInput: "#252C36",
            textPrimary: "#E2E7EE", textSecondary: "#A5B2C4", textMuted: "#78869B",
            accentPrimary: "#5BA8B8", accentPrimaryHover: "#6FB8C7",
            borderSubtle: "#485466", borderStrong: "#5BA8B8",
            neonShadow: "#555BA8B8", cyanGlowSubtle: Qt.rgba(0.36, 0.66, 0.72, 0.18),
            chromeTop: "#5BA8B8", chromeMid: "#4C94A3", chromeBot: "#3D7B88",
            chromeHoverTop: "#6FB8C7", chromeHoverBot: "#4C94A3",
            darkChromeTop: "#3B4656", darkChromeBot: "#2E3744",
            darkChromeHoverTop: "#465366", darkChromeHoverBot: "#36404E"
        }
    })

    readonly property var _p: _palettes[themeName] || _palettes["Neon Navy"]

    readonly property color gradTop: _p.gradTop
    readonly property color gradMid: _p.gradMid
    readonly property color gradBot: _p.gradBot
    readonly property color bgBase: _p.bgBase
    readonly property color bgSurface: _p.bgSurface
    readonly property color bgSurfaceSecondary: _p.bgSurfaceSecondary
    readonly property color bgSurfaceHover: _p.bgSurfaceHover
    readonly property color bgInput: _p.bgInput

    readonly property color textPrimary: _p.textPrimary
    readonly property color textSecondary: _p.textSecondary
    readonly property color textMuted: _p.textMuted
    readonly property color textOnChrome: "#F8FAFC"

    readonly property color accentPrimary: _p.accentPrimary
    readonly property color accentPrimaryHover: _p.accentPrimaryHover
    readonly property color accentCobalt: "#2563EB"
    readonly property color accentDeepBlue: "#1D4ED8"
    readonly property color accentSecondary: "#8055D9"

    readonly property color success: "#10B981"
    readonly property color warning: "#F59E0B"
    readonly property color error: "#EF4444"
    readonly property color info: _p.accentPrimary
    readonly property color disabled: "#64748B"

    readonly property color borderSubtle: _p.borderSubtle
    readonly property color borderStrong: _p.borderStrong
    readonly property color borderFocus: _p.accentPrimary
    readonly property color cyanGlowSubtle: _p.cyanGlowSubtle
    readonly property color neonShadow: _p.neonShadow

    readonly property color chromeTop: _p.chromeTop
    readonly property color chromeMid: _p.chromeMid
    readonly property color chromeBot: _p.chromeBot
    readonly property color chromeHoverTop: _p.chromeHoverTop
    readonly property color chromeHoverBot: _p.chromeHoverBot

    readonly property color darkChromeTop: _p.darkChromeTop
    readonly property color darkChromeBot: _p.darkChromeBot
    readonly property color darkChromeHoverTop: _p.darkChromeHoverTop
    readonly property color darkChromeHoverBot: _p.darkChromeHoverBot

    readonly property int radiusSm: 8
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
}
