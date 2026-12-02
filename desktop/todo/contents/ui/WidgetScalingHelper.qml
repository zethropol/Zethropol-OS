import QtQuick

QtObject {
    id: helper

    property string widgetId: "generic"
    property string profile: "auto"
    property int panelReservePx: 64
    property int simulatedScreenWidth: 0
    property int simulatedScreenHeight: 0

    readonly property int screenWidth: simulatedScreenWidth > 0
        ? simulatedScreenWidth
        : (Screen.width > 0 ? Screen.width : 1366)
    readonly property int screenHeight: simulatedScreenHeight > 0
        ? simulatedScreenHeight
        : (Screen.height > 0 ? Screen.height : 768)

    readonly property bool isCompact: {
        const p = (profile || "auto").toLowerCase()
        if (p === "compact") return true
        if (p === "standard") return false
        return screenWidth <= 1366 || screenHeight <= 768
    }

    readonly property int maxWidth: Math.max(280, screenWidth - 24)
    readonly property int maxHeight: Math.max(200, screenHeight - panelReservePx - 24)

    readonly property int minWidth: {
        let raw = isCompact ? 340 : 460
        if (widgetId === "notes") raw = isCompact ? 360 : 460
        else if (widgetId === "quick-launch") raw = isCompact ? 320 : 420
        return Math.min(raw, maxWidth)
    }

    readonly property int minHeight: {
        let raw = isCompact ? 260 : 360
        if (widgetId === "quick-launch") raw = isCompact ? 250 : 340
        return Math.min(raw, maxHeight)
    }

    readonly property int preferredWidth: {
        let raw = isCompact ? 440 : 620
        if (widgetId === "notes") raw = isCompact ? 460 : 640
        else if (widgetId === "quick-launch") raw = isCompact ? 420 : 560
        return Math.max(minWidth, Math.min(raw, maxWidth))
    }

    readonly property int preferredHeight: {
        let raw = isCompact ? 340 : 480
        if (widgetId === "notes") raw = isCompact ? 340 : 460
        else if (widgetId === "quick-launch") raw = isCompact ? 320 : 460
        return Math.max(minHeight, Math.min(raw, maxHeight))
    }

    readonly property int cardPadding: isCompact ? 8 : 14
    readonly property int itemSpacing: isCompact ? 6 : 10
    readonly property int headerFontSize: isCompact ? 14 : 16
    readonly property int bodyFontSize: isCompact ? 11 : 12
}
