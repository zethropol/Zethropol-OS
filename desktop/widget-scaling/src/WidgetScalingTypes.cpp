#include "WidgetScalingTypes.h"

#include <algorithm>

namespace zethropol::scaling {

namespace {

struct PresetDims {
    int stdMinW;
    int stdMinH;
    int stdPrefW;
    int stdPrefH;
    int cmpMinW;
    int cmpMinH;
    int cmpPrefW;
    int cmpPrefH;
};

PresetDims presetForWidget(const QString &widgetId)
{
    const QString id = widgetId.trimmed().toLower();
    if (id == QStringLiteral("todo") || id == QStringLiteral("zethropol-todo")) {
        return {460, 360, 620, 480, 340, 260, 440, 340};
    }
    if (id == QStringLiteral("notes") || id == QStringLiteral("zethropol-notes-widget")) {
        return {460, 360, 640, 460, 360, 260, 460, 340};
    }
    if (id == QStringLiteral("quick-launch") || id == QStringLiteral("zethropol-quick-launch-widget")) {
        return {420, 340, 560, 460, 320, 250, 420, 320};
    }
    if (id == QStringLiteral("quick-access") || id == QStringLiteral("zethropol-quick-access-widget")) {
        return {460, 360, 620, 480, 340, 260, 440, 340};
    }
    return {400, 320, 560, 440, 320, 240, 420, 320};
}

} // namespace

QString profileToString(ScalingProfile profile)
{
    switch (profile) {
    case ScalingProfile::Auto:
        return QStringLiteral("auto");
    case ScalingProfile::Compact:
        return QStringLiteral("compact");
    case ScalingProfile::Standard:
        return QStringLiteral("standard");
    }
    return QStringLiteral("auto");
}

ScalingProfile profileFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("compact") || v == QStringLiteral("768p") || v == QStringLiteral("small")) {
        return ScalingProfile::Compact;
    }
    if (v == QStringLiteral("standard") || v == QStringLiteral("normal") || v == QStringLiteral("1080p")) {
        return ScalingProfile::Standard;
    }
    return ScalingProfile::Auto;
}

QJsonObject ScalingConfig::toJson() const
{
    return QJsonObject{
        {QStringLiteral("schemaVersion"), schemaVersion},
        {QStringLiteral("profile"), profileToString(profile)},
        {QStringLiteral("panelReservePx"), panelReservePx},
        {QStringLiteral("compactWidthThreshold"), compactWidthThreshold},
        {QStringLiteral("compactHeightThreshold"), compactHeightThreshold}
    };
}

ScalingConfig ScalingConfig::fromJson(const QJsonObject &obj)
{
    ScalingConfig c;
    c.schemaVersion = obj.value(QStringLiteral("schemaVersion")).toInt(1);
    c.profile = profileFromString(obj.value(QStringLiteral("profile")).toString(QStringLiteral("auto")));
    c.panelReservePx = std::clamp(obj.value(QStringLiteral("panelReservePx")).toInt(64), 0, 200);
    c.compactWidthThreshold = std::clamp(obj.value(QStringLiteral("compactWidthThreshold")).toInt(1366), 800, 2560);
    c.compactHeightThreshold = std::clamp(obj.value(QStringLiteral("compactHeightThreshold")).toInt(768), 600, 1440);
    return c;
}

ScalingProfile resolveEffectiveProfile(ScalingProfile requested,
                                       int screenWidth,
                                       int screenHeight,
                                       int compactWidthThreshold,
                                       int compactHeightThreshold)
{
    if (requested == ScalingProfile::Compact) {
        return ScalingProfile::Compact;
    }
    if (requested == ScalingProfile::Standard) {
        return ScalingProfile::Standard;
    }
    if (screenWidth <= compactWidthThreshold || screenHeight <= compactHeightThreshold) {
        return ScalingProfile::Compact;
    }
    return ScalingProfile::Standard;
}

WidgetMetrics computeWidgetMetrics(const QString &widgetId,
                                   int screenWidth,
                                   int screenHeight,
                                   const ScalingConfig &config)
{
    const int safeW = std::max(320, screenWidth);
    const int safeH = std::max(240, screenHeight);
    const int edgeMargin = 24;
    const int usableMaxW = std::max(280, safeW - edgeMargin);
    const int usableMaxH = std::max(200, safeH - std::clamp(config.panelReservePx, 0, 200) - edgeMargin);

    const ScalingProfile eff = resolveEffectiveProfile(
        config.profile, safeW, safeH, config.compactWidthThreshold, config.compactHeightThreshold);
    const bool compact = (eff == ScalingProfile::Compact);
    const PresetDims p = presetForWidget(widgetId);

    WidgetMetrics m;
    m.widgetId = widgetId.trimmed().isEmpty() ? QStringLiteral("generic") : widgetId.trimmed().toLower();
    m.requestedProfile = config.profile;
    m.effectiveProfile = eff;
    m.isCompact = compact;
    m.screenWidth = safeW;
    m.screenHeight = safeH;
    m.scaleFactor = compact ? 0.84 : 1.0;

    m.maxWidth = usableMaxW;
    m.maxHeight = usableMaxH;

    const int rawMinW = compact ? p.cmpMinW : p.stdMinW;
    const int rawMinH = compact ? p.cmpMinH : p.stdMinH;
    const int rawPrefW = compact ? p.cmpPrefW : p.stdPrefW;
    const int rawPrefH = compact ? p.cmpPrefH : p.stdPrefH;

    m.minWidth = std::min(rawMinW, m.maxWidth);
    m.minHeight = std::min(rawMinH, m.maxHeight);
    m.preferredWidth = std::clamp(rawPrefW, m.minWidth, m.maxWidth);
    m.preferredHeight = std::clamp(rawPrefH, m.minHeight, m.maxHeight);

    m.cardPadding = compact ? 8 : 14;
    m.itemSpacing = compact ? 6 : 10;
    m.headerFontSize = compact ? 14 : 16;
    m.bodyFontSize = compact ? 11 : 12;
    m.gridColumns = (compact && m.preferredWidth < 460) ? 1 : 2;
    return m;
}

QVariantMap WidgetMetrics::toVariantMap() const
{
    return QVariantMap{
        {QStringLiteral("widgetId"), widgetId},
        {QStringLiteral("requestedProfile"), profileToString(requestedProfile)},
        {QStringLiteral("effectiveProfile"), profileToString(effectiveProfile)},
        {QStringLiteral("isCompact"), isCompact},
        {QStringLiteral("screenWidth"), screenWidth},
        {QStringLiteral("screenHeight"), screenHeight},
        {QStringLiteral("scaleFactor"), scaleFactor},
        {QStringLiteral("minWidth"), minWidth},
        {QStringLiteral("minHeight"), minHeight},
        {QStringLiteral("preferredWidth"), preferredWidth},
        {QStringLiteral("preferredHeight"), preferredHeight},
        {QStringLiteral("maxWidth"), maxWidth},
        {QStringLiteral("maxHeight"), maxHeight},
        {QStringLiteral("cardPadding"), cardPadding},
        {QStringLiteral("itemSpacing"), itemSpacing},
        {QStringLiteral("headerFontSize"), headerFontSize},
        {QStringLiteral("bodyFontSize"), bodyFontSize},
        {QStringLiteral("gridColumns"), gridColumns}
    };
}

QJsonObject WidgetMetrics::toJson() const
{
    return QJsonObject::fromVariantMap(toVariantMap());
}

} // namespace zethropol::scaling
