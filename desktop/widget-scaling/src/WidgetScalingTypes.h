#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantMap>

namespace zethropol::scaling {

enum class ScalingProfile {
    Auto,
    Compact,
    Standard
};

struct ScalingConfig {
    int schemaVersion = 1;
    ScalingProfile profile = ScalingProfile::Auto;
    int panelReservePx = 64;
    int compactWidthThreshold = 1366;
    int compactHeightThreshold = 768;

    QJsonObject toJson() const;
    static ScalingConfig fromJson(const QJsonObject &obj);
};

struct WidgetMetrics {
    QString widgetId;
    ScalingProfile requestedProfile = ScalingProfile::Auto;
    ScalingProfile effectiveProfile = ScalingProfile::Standard;
    bool isCompact = false;
    int screenWidth = 1920;
    int screenHeight = 1080;
    double scaleFactor = 1.0;
    int minWidth = 460;
    int minHeight = 360;
    int preferredWidth = 620;
    int preferredHeight = 480;
    int maxWidth = 1896;
    int maxHeight = 992;
    int cardPadding = 14;
    int itemSpacing = 10;
    int headerFontSize = 16;
    int bodyFontSize = 12;
    int gridColumns = 2;

    QVariantMap toVariantMap() const;
    QJsonObject toJson() const;
};

QString profileToString(ScalingProfile profile);
ScalingProfile profileFromString(const QString &value);

ScalingProfile resolveEffectiveProfile(ScalingProfile requested,
                                       int screenWidth,
                                       int screenHeight,
                                       int compactWidthThreshold = 1366,
                                       int compactHeightThreshold = 768);

WidgetMetrics computeWidgetMetrics(const QString &widgetId,
                                   int screenWidth,
                                   int screenHeight,
                                   const ScalingConfig &config);

} // namespace zethropol::scaling
