#pragma once

#include <QJsonObject>
#include <QString>

namespace zethropol::windowglow {

enum class AnimationMode {
    Static,
    Breathe,
    Flow
};

enum class FullscreenPolicy {
    Disable,
    Dim,
    Keep
};

struct WindowGlowConfig {
    int schemaVersion = 2;
    bool enabled = true;
    AnimationMode mode = AnimationMode::Breathe;
    double intensity = 0.90;     // 0.10 .. 1.00
    int thicknessPx = 4;         // 1 .. 12
    double speed = 1.0;          // 0.25 .. 3.00
    FullscreenPolicy fullscreenPolicy = FullscreenPolicy::Disable;
    bool lowResourceMode = false;
    QString primaryColor = QStringLiteral("#00E5FF");
    QString secondaryColor = QStringLiteral("#2979FF");
    QString accentColor = QStringLiteral("#7C4DFF");

    QJsonObject toJson() const;
    static WindowGlowConfig fromJson(const QJsonObject &obj);
};

struct WindowStateInput {
    bool hasActiveWindow = true;
    bool isFullscreen = false;
    bool isDesktopOrDock = false;
    bool isMinimized = false;
    int windowWidth = 800;
    int windowHeight = 600;
    int screenWidth = 1366;
    int screenHeight = 768;
};

struct EffectiveGlowState {
    bool visible = false;
    double effectiveIntensity = 0.0;
    int effectiveThicknessPx = 0;
    AnimationMode effectiveMode = AnimationMode::Static;
    double effectiveSpeed = 0.0;
    int maxFps = 0;
    QString reason;
};

QString animationModeToString(AnimationMode mode);
AnimationMode animationModeFromString(const QString &value);

QString fullscreenPolicyToString(FullscreenPolicy policy);
FullscreenPolicy fullscreenPolicyFromString(const QString &value);

bool isValidHexColor(const QString &color);
WindowGlowConfig sanitizeConfig(const WindowGlowConfig &cfg);
EffectiveGlowState evaluateWindowGlow(const WindowGlowConfig &cfg, const WindowStateInput &window);

} // namespace zethropol::windowglow
