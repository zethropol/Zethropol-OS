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
            bgPrimary: "#070C18", bgSecondary: "#0E172A", panel: "#101D38", panelBorder: "#1F3256",
            cyan: "#38BDF8", blue: "#2979FF", purple: "#8055D9",
            textPrimary: "#F5F8FC", textMuted: "#94A3B8", neonShadow: "#5538BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgPrimary: "#140E08", bgSecondary: "#231910", panel: "#2B1F14", panelBorder: "#4A3522",
            cyan: "#F59E0B", blue: "#D97706", purple: "#B45309",
            textPrimary: "#FEF3C7", textMuted: "#D6B892", neonShadow: "#55F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgPrimary: "#2C3440", bgSecondary: "#36404E", panel: "#252C36", panelBorder: "#485466",
            cyan: "#5BA8B8", blue: "#6E8EB8", purple: "#8A80B8",
            textPrimary: "#E2E7EE", textMuted: "#A5B2C4", neonShadow: "#555BA8B8"
        }
    })

    readonly property var _p: _palettes[themeName] || _palettes["Neon Navy"]

    readonly property color gradTop: _p.gradTop
    readonly property color gradMid: _p.gradMid
    readonly property color gradBot: _p.gradBot
    readonly property color bgPrimary: _p.bgPrimary
    readonly property color bgSecondary: _p.bgSecondary
    readonly property color panel: _p.panel
    readonly property color panelBorder: _p.panelBorder
    readonly property color cyan: _p.cyan
    readonly property color blue: _p.blue
    readonly property color purple: _p.purple
    readonly property color textPrimary: _p.textPrimary
    readonly property color textMuted: _p.textMuted
    readonly property color neonShadow: _p.neonShadow
    readonly property color positive: "#20D6A0"
    readonly property color negative: "#FF5268"
    readonly property color warning: "#FFB547"
    readonly property color info: _p.cyan
    readonly property color disabled: "#657187"
}
