#pragma once

#include "WindowGlowStore.h"
#include "WindowGlowTypes.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>

namespace zethropol::windowglow {

class OverlayStateModel : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.zethropol.WindowGlow")

    Q_PROPERTY(bool visible READ visible NOTIFY stateChanged)
    Q_PROPERTY(int windowX READ windowX NOTIFY stateChanged)
    Q_PROPERTY(int windowY READ windowY NOTIFY stateChanged)
    Q_PROPERTY(int windowWidth READ windowWidth NOTIFY stateChanged)
    Q_PROPERTY(int windowHeight READ windowHeight NOTIFY stateChanged)
    Q_PROPERTY(int screenWidth READ screenWidth NOTIFY stateChanged)
    Q_PROPERTY(int screenHeight READ screenHeight NOTIFY stateChanged)
    Q_PROPERTY(int effectiveThicknessPx READ effectiveThicknessPx NOTIFY stateChanged)
    Q_PROPERTY(double effectiveIntensity READ effectiveIntensity NOTIFY stateChanged)
    Q_PROPERTY(QString effectiveMode READ effectiveMode NOTIFY stateChanged)
    Q_PROPERTY(double effectiveSpeed READ effectiveSpeed NOTIFY stateChanged)
    Q_PROPERTY(int maxFps READ maxFps NOTIFY stateChanged)
    Q_PROPERTY(QString primaryColor READ primaryColor NOTIFY stateChanged)
    Q_PROPERTY(QString secondaryColor READ secondaryColor NOTIFY stateChanged)
    Q_PROPERTY(QString accentColor READ accentColor NOTIFY stateChanged)

public:
    explicit OverlayStateModel(const QString &configDir = QString(), QObject *parent = nullptr);

    bool visible() const { return m_effective.visible; }
    int windowX() const { return m_windowX; }
    int windowY() const { return m_windowY; }
    int windowWidth() const { return m_windowState.windowWidth; }
    int windowHeight() const { return m_windowState.windowHeight; }
    int screenWidth() const { return m_windowState.screenWidth; }
    int screenHeight() const { return m_windowState.screenHeight; }
    int effectiveThicknessPx() const { return m_effective.effectiveThicknessPx; }
    double effectiveIntensity() const { return m_effective.effectiveIntensity; }
    QString effectiveMode() const { return animationModeToString(m_effective.effectiveMode); }
    double effectiveSpeed() const { return m_effective.effectiveSpeed; }
    int maxFps() const { return m_effective.maxFps; }
    QString primaryColor() const { return m_config.primaryColor; }
    QString secondaryColor() const { return m_config.secondaryColor; }
    QString accentColor() const { return m_config.accentColor; }

    void setScreenSize(int width, int height);

public slots:
    Q_SCRIPTABLE void updateActiveWindow(int x, int y, int width, int height,
                                         bool isFullscreen, bool isMinimized, bool isExcluded);
    Q_SCRIPTABLE void updateActiveWindow(double x, double y, double width, double height,
                                         bool isFullscreen, bool isMinimized, bool isExcluded);
    Q_SCRIPTABLE void clearActiveWindow();
    Q_SCRIPTABLE void reloadConfig();

signals:
    void stateChanged();

private:
    void ensureWatchPaths();
    void recompute();

    WindowGlowStore m_store;
    WindowGlowConfig m_config;
    WindowStateInput m_windowState;
    EffectiveGlowState m_effective;
    int m_windowX = 0;
    int m_windowY = 0;
    QFileSystemWatcher m_watcher;
};

} // namespace zethropol::windowglow
