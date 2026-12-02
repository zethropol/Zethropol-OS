#pragma once

#include "WindowGlowStore.h"
#include "WindowGlowTypes.h"

#include <QObject>
#include <QString>

namespace zethropol::windowglow {

class WindowGlowController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool enabled READ enabled NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)
    Q_PROPERTY(double intensity READ intensity NOTIFY stateChanged)
    Q_PROPERTY(int thicknessPx READ thicknessPx NOTIFY stateChanged)
    Q_PROPERTY(double speed READ speed NOTIFY stateChanged)
    Q_PROPERTY(QString fullscreenPolicy READ fullscreenPolicy NOTIFY stateChanged)
    Q_PROPERTY(bool lowResourceMode READ lowResourceMode NOTIFY stateChanged)
    Q_PROPERTY(QString primaryColor READ primaryColor NOTIFY stateChanged)
    Q_PROPERTY(QString secondaryColor READ secondaryColor NOTIFY stateChanged)
    Q_PROPERTY(QString accentColor READ accentColor NOTIFY stateChanged)
    Q_PROPERTY(QString configFilePath READ configFilePath CONSTANT)
    Q_PROPERTY(QString statusBanner READ statusBanner NOTIFY stateChanged)

public:
    explicit WindowGlowController(const QString &configDir = QString(), QObject *parent = nullptr);

    bool enabled() const { return m_config.enabled; }
    QString mode() const { return animationModeToString(m_config.mode); }
    double intensity() const { return m_config.intensity; }
    int thicknessPx() const { return m_config.thicknessPx; }
    double speed() const { return m_config.speed; }
    QString fullscreenPolicy() const { return fullscreenPolicyToString(m_config.fullscreenPolicy); }
    bool lowResourceMode() const { return m_config.lowResourceMode; }
    QString primaryColor() const { return m_config.primaryColor; }
    QString secondaryColor() const { return m_config.secondaryColor; }
    QString accentColor() const { return m_config.accentColor; }
    QString configFilePath() const { return m_store.configFilePath(); }
    QString statusBanner() const { return m_statusBanner; }

    const WindowGlowConfig &config() const { return m_config; }

    Q_INVOKABLE bool setEnabled(bool enabled);
    Q_INVOKABLE bool setMode(const QString &modeStr);
    Q_INVOKABLE bool setIntensity(double value);
    Q_INVOKABLE bool setThicknessPx(int px);
    Q_INVOKABLE bool setSpeed(double value);
    Q_INVOKABLE bool setFullscreenPolicy(const QString &policyStr);
    Q_INVOKABLE bool setLowResourceMode(bool lowRes);
    Q_INVOKABLE bool setPrimaryColor(const QString &hexColor);
    Q_INVOKABLE bool setSecondaryColor(const QString &hexColor);
    Q_INVOKABLE bool setAccentColor(const QString &hexColor);
    Q_INVOKABLE bool applyColorPreset(const QString &presetName);
    Q_INVOKABLE QVariantMap kwinConfigSnapshot() const;
    Q_INVOKABLE bool applyToKWin(bool dryRun = false);

signals:
    void stateChanged();

private:
    bool saveAndNotify(const QString &successMessage);

    WindowGlowStore m_store;
    WindowGlowConfig m_config;
    QString m_statusBanner;
};

} // namespace zethropol::windowglow
