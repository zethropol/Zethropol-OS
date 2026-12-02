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

    Q_PROPERTY(QString profile READ profile NOTIFY stateChanged)
    Q_PROPERTY(QString effectiveProfile READ effectiveProfile NOTIFY stateChanged)
    Q_PROPERTY(bool isCompact READ isCompact NOTIFY stateChanged)
    Q_PROPERTY(int screenWidth READ screenWidth NOTIFY stateChanged)
    Q_PROPERTY(int screenHeight READ screenHeight NOTIFY stateChanged)
    Q_PROPERTY(int panelReservePx READ panelReservePx NOTIFY stateChanged)
    Q_PROPERTY(double scaleFactor READ scaleFactor NOTIFY stateChanged)
    Q_PROPERTY(int maxWidgetWidth READ maxWidgetWidth NOTIFY stateChanged)
    Q_PROPERTY(int maxWidgetHeight READ maxWidgetHeight NOTIFY stateChanged)
    Q_PROPERTY(int cardPadding READ cardPadding NOTIFY stateChanged)
    Q_PROPERTY(int itemSpacing READ itemSpacing NOTIFY stateChanged)
    Q_PROPERTY(int headerFontSize READ headerFontSize NOTIFY stateChanged)
    Q_PROPERTY(int bodyFontSize READ bodyFontSize NOTIFY stateChanged)
    Q_PROPERTY(QString configFilePath READ configFilePath CONSTANT)
    Q_PROPERTY(QString statusBanner READ statusBanner NOTIFY stateChanged)

public:
    explicit WidgetScalingController(const QString &configDir = QString(), QObject *parent = nullptr);

    QString profile() const { return profileToString(m_config.profile); }
    QString effectiveProfile() const;
    bool isCompact() const;
    int screenWidth() const { return m_screenWidth; }
    int screenHeight() const { return m_screenHeight; }
    int panelReservePx() const { return m_config.panelReservePx; }
    double scaleFactor() const;
    int maxWidgetWidth() const;
    int maxWidgetHeight() const;
    int cardPadding() const;
    int itemSpacing() const;
    int headerFontSize() const;
    int bodyFontSize() const;
    QString configFilePath() const { return m_store.configFilePath(); }
    QString statusBanner() const { return m_statusBanner; }

    const ScalingConfig &config() const { return m_config; }

    Q_INVOKABLE QVariantMap metricsForWidget(const QString &widgetId) const;
    Q_INVOKABLE QVariantList allWidgetMetrics() const;
    Q_INVOKABLE bool setProfile(const QString &profileStr);
    Q_INVOKABLE bool setPanelReservePx(int px);
    Q_INVOKABLE void setSimulatedScreenSize(int width, int height);
    Q_INVOKABLE void resetToPrimaryScreen();

signals:
    void stateChanged();

private:
    void detectPrimaryScreen();
    WidgetMetrics currentGenericMetrics() const;

    ScalingStore m_store;
    ScalingConfig m_config;
    int m_screenWidth = 1366;
    int m_screenHeight = 768;
    QString m_statusBanner;
};

} // namespace zethropol::scaling
