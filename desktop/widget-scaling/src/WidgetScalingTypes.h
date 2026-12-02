#pragma once

#include <QJsonObject>
#include <QString>
#include <QVariantMap>

namespace zethropol::scaling {

struct ScalingConfig {
    int schemaVersion = 3;
    bool autoFit = true;
    double userScaleMultiplier = 1.0;
    double textScale = 1.0;
    double minScale = 0.40;
    double maxScale = 1.50;

    QJsonObject toJson() const;
    static ScalingConfig fromJson(const QJsonObject &obj);
};

struct WidgetMetrics {
    QString widgetId;
    bool autoFit = true;
    double userScaleMultiplier = 1.0;
    double textScale = 1.0;
    int availableWidth = 560;
    int availableHeight = 440;
    int baseWidth = 560;
    int baseHeight = 440;
    int minWidth = 190;
    int minHeight = 160;
    double effectiveScale = 1.0;
    double effectiveTextScale = 1.0;
    int cardPadding = 14;
    int itemSpacing = 10;
    int headerFontSize = 16;
    int bodyFontSize = 12;
    int iconSize = 34;
    int buttonHeight = 32;
    int contentWidth = 532;
    int contentHeight = 412;
    int layoutColumns = 2;
    bool needsScroll = false;

    QVariantMap toVariantMap() const;
    QJsonObject toJson() const;
};

WidgetMetrics computeDynamicMetrics(const QString &widgetId,
                                    int availableWidth,
                                    int availableHeight,
                                    const ScalingConfig &config);

} // namespace zethropol::scaling
