import QtQuick

QtObject {
    id: helper

    property string widgetId: "generic"
    property real availableWidth: 0
    property real availableHeight: 0
    property bool autoFit: true
    property real userScaleMultiplier: 1.0
    property real minScale: 0.65
    property real maxScale: 1.45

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
        if (widgetId === "notes") return 280
        if (widgetId === "quick-launch") return 240
        return 260
    }
    readonly property int minHeight: {
        if (widgetId === "quick-launch") return 200
        return 220
    }

    readonly property real effectiveWidth: availableWidth > 0 ? availableWidth : baseWidth
    readonly property real effectiveHeight: availableHeight > 0 ? availableHeight : baseHeight

    readonly property real clampedUserMultiplier: Math.max(0.70, Math.min(1.50, userScaleMultiplier))
    readonly property real containerRatio: Math.min(effectiveWidth / baseWidth, effectiveHeight / baseHeight)
    readonly property real effectiveScale: Math.max(
        minScale,
        Math.min(maxScale, autoFit ? (containerRatio * clampedUserMultiplier) : clampedUserMultiplier)
    )

    readonly property int preferredWidth: Math.max(minWidth, Math.round(baseWidth * clampedUserMultiplier))
    readonly property int preferredHeight: Math.max(minHeight, Math.round(baseHeight * clampedUserMultiplier))
    readonly property int cardPadding: Math.max(5, Math.min(22, Math.round(14 * effectiveScale)))
    readonly property int itemSpacing: Math.max(4, Math.min(16, Math.round(10 * effectiveScale)))
    readonly property int headerFontSize: Math.max(11, Math.min(24, Math.round(16 * effectiveScale)))
    readonly property int bodyFontSize: Math.max(9, Math.min(18, Math.round(12 * effectiveScale)))
    readonly property int iconSize: Math.max(22, Math.min(48, Math.round(34 * effectiveScale)))
    readonly property int buttonHeight: Math.max(24, Math.min(44, Math.round(32 * effectiveScale)))
    readonly property int layoutColumns: effectiveWidth < Math.round(380 * Math.min(1.0, effectiveScale)) ? 1 : 2
    readonly property bool needsScroll: effectiveWidth < baseWidth * 0.80 || effectiveHeight < baseHeight * 0.80
}
