#pragma once

#include "ScalingStore.h"
#include "WidgetScalingTypes.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace zethropol::scaling {

class WidgetScalingController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool autoFit READ autoFit NOTIFY stateChanged)
    Q_PROPERTY(double userScaleMultiplier READ userScaleMultiplier NOTIFY stateChanged)
    Q_PROPERTY(double textScale READ textScale NOTIFY stateChanged)
    Q_PROPERTY(int containerWidth READ containerWidth NOTIFY stateChanged)
    Q_PROPERTY(int containerHeight READ containerHeight NOTIFY stateChanged)
    Q_PROPERTY(double effectiveScale READ effectiveScale NOTIFY stateChanged)
    Q_PROPERTY(double effectiveTextScale READ effectiveTextScale NOTIFY stateChanged)
    Q_PROPERTY(int cardPadding READ cardPadding NOTIFY stateChanged)
    Q_PROPERTY(int itemSpacing READ itemSpacing NOTIFY stateChanged)
    Q_PROPERTY(int headerFontSize READ headerFontSize NOTIFY stateChanged)
    Q_PROPERTY(int bodyFontSize READ bodyFontSize NOTIFY stateChanged)
    Q_PROPERTY(int iconSize READ iconSize NOTIFY stateChanged)
    Q_PROPERTY(int buttonHeight READ buttonHeight NOTIFY stateChanged)
    Q_PROPERTY(int layoutColumns READ layoutColumns NOTIFY stateChanged)
    Q_PROPERTY(bool needsScroll READ needsScroll NOTIFY stateChanged)
    Q_PROPERTY(QString configFilePath READ configFilePath CONSTANT)
    Q_PROPERTY(QString statusBanner READ statusBanner NOTIFY stateChanged)

public:
    explicit WidgetScalingController(const QString &configDir = QString(), QObject *parent = nullptr);

    bool autoFit() const { return m_config.autoFit; }
    double userScaleMultiplier() const { return m_config.userScaleMultiplier; }
    double textScale() const { return m_config.textScale; }
    int containerWidth() const { return m_containerWidth; }
    int containerHeight() const { return m_containerHeight; }
    double effectiveScale() const { return currentMetrics().effectiveScale; }
    double effectiveTextScale() const { return currentMetrics().effectiveTextScale; }
    int cardPadding() const { return currentMetrics().cardPadding; }
    int itemSpacing() const { return currentMetrics().itemSpacing; }
    int headerFontSize() const { return currentMetrics().headerFontSize; }
    int bodyFontSize() const { return currentMetrics().bodyFontSize; }
    int iconSize() const { return currentMetrics().iconSize; }
    int buttonHeight() const { return currentMetrics().buttonHeight; }
    int layoutColumns() const { return currentMetrics().layoutColumns; }
    bool needsScroll() const { return currentMetrics().needsScroll; }
    QString configFilePath() const { return m_store.configFilePath(); }
    QString statusBanner() const { return m_statusBanner; }

    const ScalingConfig &config() const { return m_config; }

    Q_INVOKABLE QVariantMap metricsForContainer(const QString &widgetId, int width, int height) const;
    Q_INVOKABLE QVariantList allWidgetMetrics() const;
    Q_INVOKABLE int px(int basePx, int minPx = 1) const;
    Q_INVOKABLE int sp(int basePx, int minPx = 7) const;
    Q_INVOKABLE bool setAutoFit(bool enabled);
    Q_INVOKABLE bool setUserScaleMultiplier(double multiplier);
    Q_INVOKABLE bool setTextScale(double scale);
    Q_INVOKABLE void setContainerSize(int width, int height);

signals:
    void stateChanged();

private:
    WidgetMetrics currentMetrics() const;

    ScalingStore m_store;
    ScalingConfig m_config;
    int m_containerWidth = 540;
    int m_containerHeight = 420;
    QString m_statusBanner;
};

} // namespace zethropol::scaling
