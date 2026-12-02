import QtQuick

QtObject {
    id: helper

    property string widgetId: "generic"
    property real availableWidth: 0
    property real availableHeight: 0
    property bool autoFit: true
    property real userScaleMultiplier: 1.0
    property real textScale: 1.0
    property real minScale: 0.40
    property real maxScale: 1.50

    readonly property int baseWidth: {
        if (widgetId === "notes") return 580
        if (widgetId === "quick-launch") return 520
        return 560
    }
    readonly property int baseHeight: {
        if (widgetId === "quick-launch") return 420
        return 440
    }

    readonly property int minWidth: {
        if (widgetId === "notes") return 200
        if (widgetId === "quick-launch") return 180
        return 190
    }
    readonly property int minHeight: {
        if (widgetId === "quick-launch") return 150
        return 160
    }

    readonly property real effectiveWidth: availableWidth > 0 ? availableWidth : baseWidth
    readonly property real effectiveHeight: availableHeight > 0 ? availableHeight : baseHeight

    readonly property real clampedUserMultiplier: Math.max(0.40, Math.min(1.50, userScaleMultiplier))
    readonly property real clampedTextScale: Math.max(0.40, Math.min(1.50, textScale))
    readonly property real containerRatio: Math.min(effectiveWidth / baseWidth, effectiveHeight / baseHeight)
    readonly property real effectiveScale: Math.max(
        minScale,
        Math.min(maxScale, autoFit ? (containerRatio * clampedUserMultiplier) : clampedUserMultiplier)
    )
    readonly property real effectiveTextScale: Math.max(0.40, Math.min(1.80, effectiveScale * clampedTextScale))

    readonly property int preferredWidth: Math.max(minWidth, Math.round(baseWidth * clampedUserMultiplier))
    readonly property int preferredHeight: Math.max(minHeight, Math.round(baseHeight * clampedUserMultiplier))
    readonly property int cardPadding: Math.max(3, Math.min(22, Math.round(14 * effectiveScale)))
    readonly property int itemSpacing: Math.max(2, Math.min(16, Math.round(10 * effectiveScale)))
    readonly property int headerFontSize: Math.max(8, Math.min(28, Math.round(16 * effectiveTextScale)))
    readonly property int bodyFontSize: Math.max(7, Math.min(22, Math.round(12 * effectiveTextScale)))
    readonly property int iconSize: Math.max(16, Math.min(48, Math.round(34 * effectiveScale)))
    readonly property int buttonHeight: Math.max(18, Math.min(44, Math.round(32 * effectiveScale)))
    readonly property int layoutColumns: effectiveWidth < Math.round(baseWidth * 0.68) ? 1 : 2
    readonly property bool needsScroll: effectiveWidth < baseWidth * 0.80 || effectiveHeight < baseHeight * 0.80

    function px(basePx, minPx) {
        const floor = (minPx !== undefined) ? minPx : 1
        return Math.max(floor, Math.round(basePx * effectiveScale))
    }

    function sp(basePx, minPx) {
        const floor = (minPx !== undefined) ? minPx : 7
        return Math.max(floor, Math.round(basePx * effectiveTextScale))
    }
}
