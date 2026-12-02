#include "WidgetScalingTypes.h"

#include <QtMath>
#include <algorithm>

namespace zethropol::scaling {

namespace {

struct ReferenceBox {
    int baseW;
    int baseH;
    int minW;
    int minH;
};

ReferenceBox referenceForWidget(const QString &widgetId)
{
    const QString id = widgetId.trimmed().toLower();
    if (id == QStringLiteral("todo") || id == QStringLiteral("zethropol-todo")) {
        return {560, 440, 260, 220};
    }
    if (id == QStringLiteral("notes") || id == QStringLiteral("zethropol-notes-widget")) {
        return {580, 440, 280, 220};
    }
    if (id == QStringLiteral("quick-launch") || id == QStringLiteral("zethropol-quick-launch-widget")) {
        return {520, 420, 240, 200};
    }
    if (id == QStringLiteral("quick-access") || id == QStringLiteral("zethropol-quick-access-widget")) {
        return {560, 440, 260, 220};
    }
    return {540, 420, 240, 200};
}

} // namespace

QJsonObject ScalingConfig::toJson() const
{
    return QJsonObject{
        {QStringLiteral("schemaVersion"), schemaVersion},
        {QStringLiteral("autoFit"), autoFit},
        {QStringLiteral("userScaleMultiplier"), userScaleMultiplier},
        {QStringLiteral("minScale"), minScale},
        {QStringLiteral("maxScale"), maxScale}
    };
}

ScalingConfig ScalingConfig::fromJson(const QJsonObject &obj)
{
    ScalingConfig c;
    c.schemaVersion = obj.value(QStringLiteral("schemaVersion")).toInt(2);
    c.autoFit = obj.value(QStringLiteral("autoFit")).toBool(true);
    c.userScaleMultiplier = std::clamp(obj.value(QStringLiteral("userScaleMultiplier")).toDouble(1.0), 0.70, 1.50);
    c.minScale = std::clamp(obj.value(QStringLiteral("minScale")).toDouble(0.65), 0.50, 0.95);
    c.maxScale = std::clamp(obj.value(QStringLiteral("maxScale")).toDouble(1.45), 1.05, 2.00);
    return c;
}

WidgetMetrics computeDynamicMetrics(const QString &widgetId,
                                    int availableWidth,
                                    int availableHeight,
                                    const ScalingConfig &config)
{
    const ReferenceBox ref = referenceForWidget(widgetId);
    const int safeW = std::max(160, availableWidth);
    const int safeH = std::max(140, availableHeight);

    const double clampedUserMult = std::clamp(config.userScaleMultiplier, 0.70, 1.50);
    const double minS = std::clamp(config.minScale, 0.50, 0.95);
    const double maxS = std::clamp(config.maxScale, 1.05, 2.00);

    const double widthRatio = static_cast<double>(safeW) / static_cast<double>(ref.baseW);
    const double heightRatio = static_cast<double>(safeH) / static_cast<double>(ref.baseH);
    const double containerRatio = std::min(widthRatio, heightRatio);

    const double rawScale = config.autoFit ? (containerRatio * clampedUserMult) : clampedUserMult;
    const double scale = std::clamp(rawScale, minS, maxS);

    WidgetMetrics m;
    m.widgetId = widgetId.trimmed().isEmpty() ? QStringLiteral("generic") : widgetId.trimmed().toLower();
    m.autoFit = config.autoFit;
    m.userScaleMultiplier = clampedUserMult;
    m.availableWidth = safeW;
    m.availableHeight = safeH;
    m.baseWidth = ref.baseW;
    m.baseHeight = ref.baseH;
    m.minWidth = std::min(ref.minW, safeW);
    m.minHeight = std::min(ref.minH, safeH);
    m.effectiveScale = std::round(scale * 1000.0) / 1000.0;

    m.cardPadding = std::clamp(qRound(14.0 * scale), 5, 22);
    m.itemSpacing = std::clamp(qRound(10.0 * scale), 4, 16);
    m.headerFontSize = std::clamp(qRound(16.0 * scale), 11, 24);
    m.bodyFontSize = std::clamp(qRound(12.0 * scale), 9, 18);
    m.iconSize = std::clamp(qRound(34.0 * scale), 22, 48);
    m.buttonHeight = std::clamp(qRound(32.0 * scale), 24, 44);

    // Guarantee inner content box never exceeds container bounds
    m.contentWidth = std::max(1, safeW - 2 * m.cardPadding);
    m.contentHeight = std::max(1, safeH - 2 * m.cardPadding);

    const int singleColThreshold = qRound(ref.baseW * 0.68);
    const int tripleColThreshold = qRound(ref.baseW * 1.45);
    if (safeW < singleColThreshold) {
        m.layoutColumns = 1;
    } else if (safeW >= tripleColThreshold) {
        m.layoutColumns = 3;
    } else {
        m.layoutColumns = 2;
    }

    m.needsScroll = (safeW < qRound(ref.baseW * 0.80)) || (safeH < qRound(ref.baseH * 0.80));
    return m;
}

QVariantMap WidgetMetrics::toVariantMap() const
{
    return QVariantMap{
        {QStringLiteral("widgetId"), widgetId},
        {QStringLiteral("autoFit"), autoFit},
        {QStringLiteral("userScaleMultiplier"), userScaleMultiplier},
        {QStringLiteral("availableWidth"), availableWidth},
        {QStringLiteral("availableHeight"), availableHeight},
        {QStringLiteral("baseWidth"), baseWidth},
        {QStringLiteral("baseHeight"), baseHeight},
        {QStringLiteral("minWidth"), minWidth},
        {QStringLiteral("minHeight"), minHeight},
        {QStringLiteral("effectiveScale"), effectiveScale},
        {QStringLiteral("cardPadding"), cardPadding},
        {QStringLiteral("itemSpacing"), itemSpacing},
        {QStringLiteral("headerFontSize"), headerFontSize},
        {QStringLiteral("bodyFontSize"), bodyFontSize},
        {QStringLiteral("iconSize"), iconSize},
        {QStringLiteral("buttonHeight"), buttonHeight},
        {QStringLiteral("contentWidth"), contentWidth},
        {QStringLiteral("contentHeight"), contentHeight},
        {QStringLiteral("layoutColumns"), layoutColumns},
        {QStringLiteral("needsScroll"), needsScroll}
    };
}

QJsonObject WidgetMetrics::toJson() const
{
    return QJsonObject::fromVariantMap(toVariantMap());
}

} // namespace zethropol::scaling
