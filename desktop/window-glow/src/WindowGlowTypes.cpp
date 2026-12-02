#include "WindowGlowTypes.h"

#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace zethropol::windowglow {

QString animationModeToString(AnimationMode mode)
{
    switch (mode) {
    case AnimationMode::Static:
        return QStringLiteral("static");
    case AnimationMode::Breathe:
        return QStringLiteral("breathe");
    case AnimationMode::Flow:
        return QStringLiteral("flow");
    }
    return QStringLiteral("breathe");
}

AnimationMode animationModeFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("static") || v == QStringLiteral("statik") || v == QStringLiteral("sabit")) {
        return AnimationMode::Static;
    }
    if (v == QStringLiteral("flow") || v == QStringLiteral("akış") || v == QStringLiteral("akis")) {
        return AnimationMode::Flow;
    }
    return AnimationMode::Breathe;
}

QString fullscreenPolicyToString(FullscreenPolicy policy)
{
    switch (policy) {
    case FullscreenPolicy::Disable:
        return QStringLiteral("disable");
    case FullscreenPolicy::Dim:
        return QStringLiteral("dim");
    case FullscreenPolicy::Keep:
        return QStringLiteral("keep");
    }
    return QStringLiteral("disable");
}

FullscreenPolicy fullscreenPolicyFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("dim") || v == QStringLiteral("azalt")) {
        return FullscreenPolicy::Dim;
    }
    if (v == QStringLiteral("keep") || v == QStringLiteral("koru")) {
        return FullscreenPolicy::Keep;
    }
    return FullscreenPolicy::Disable;
}

bool isValidHexColor(const QString &color)
{
    static const QRegularExpression hexRe(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
    return hexRe.match(color.trimmed()).hasMatch();
}

WindowGlowConfig sanitizeConfig(const WindowGlowConfig &cfg)
{
    WindowGlowConfig out = cfg;
    out.schemaVersion = 2;
    out.intensity = std::round(std::clamp(cfg.intensity, 0.10, 1.00) * 100.0) / 100.0;
    out.thicknessPx = std::clamp(cfg.thicknessPx, 1, 12);
    out.speed = std::round(std::clamp(cfg.speed, 0.25, 3.00) * 100.0) / 100.0;
    out.primaryColor = isValidHexColor(cfg.primaryColor) ? cfg.primaryColor.trimmed().toUpper() : QStringLiteral("#00E5FF");
    out.secondaryColor = isValidHexColor(cfg.secondaryColor) ? cfg.secondaryColor.trimmed().toUpper() : QStringLiteral("#2979FF");
    out.accentColor = isValidHexColor(cfg.accentColor) ? cfg.accentColor.trimmed().toUpper() : QStringLiteral("#7C4DFF");
    return out;
}

QJsonObject WindowGlowConfig::toJson() const
{
    const WindowGlowConfig s = sanitizeConfig(*this);
    return QJsonObject{
        {QStringLiteral("schemaVersion"), s.schemaVersion},
        {QStringLiteral("enabled"), s.enabled},
        {QStringLiteral("mode"), animationModeToString(s.mode)},
        {QStringLiteral("intensity"), s.intensity},
        {QStringLiteral("thicknessPx"), s.thicknessPx},
        {QStringLiteral("speed"), s.speed},
        {QStringLiteral("fullscreenPolicy"), fullscreenPolicyToString(s.fullscreenPolicy)},
        {QStringLiteral("lowResourceMode"), s.lowResourceMode},
        {QStringLiteral("primaryColor"), s.primaryColor},
        {QStringLiteral("secondaryColor"), s.secondaryColor},
        {QStringLiteral("accentColor"), s.accentColor}
    };
}

WindowGlowConfig WindowGlowConfig::fromJson(const QJsonObject &obj)
{
    WindowGlowConfig c;
    c.schemaVersion = obj.value(QStringLiteral("schemaVersion")).toInt(1);
    c.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
    c.mode = animationModeFromString(obj.value(QStringLiteral("mode")).toString(QStringLiteral("breathe")));
    c.intensity = obj.value(QStringLiteral("intensity")).toDouble(0.78);
    c.thicknessPx = obj.value(QStringLiteral("thicknessPx")).toInt(3);
    c.speed = obj.value(QStringLiteral("speed")).toDouble(1.0);
    c.fullscreenPolicy = fullscreenPolicyFromString(obj.value(QStringLiteral("fullscreenPolicy")).toString(QStringLiteral("disable")));
    c.lowResourceMode = obj.value(QStringLiteral("lowResourceMode")).toBool(false);
    c.primaryColor = obj.value(QStringLiteral("primaryColor")).toString(QStringLiteral("#00E5FF"));
    c.secondaryColor = obj.value(QStringLiteral("secondaryColor")).toString(QStringLiteral("#2979FF"));
    c.accentColor = obj.value(QStringLiteral("accentColor")).toString(QStringLiteral("#7C4DFF"));
    return sanitizeConfig(c);
}

EffectiveGlowState evaluateWindowGlow(const WindowGlowConfig &rawCfg, const WindowStateInput &window)
{
    const WindowGlowConfig cfg = sanitizeConfig(rawCfg);
    EffectiveGlowState st;

    if (!cfg.enabled) {
        st.reason = QStringLiteral("Pencere çevresi ışıklandırma efekti kapalı.");
        return st;
    }
    if (!window.hasActiveWindow) {
        st.reason = QStringLiteral("Aktif pencere yok.");
        return st;
    }
    if (window.isDesktopOrDock) {
        st.reason = QStringLiteral("Masaüstü veya panel/dock penceresi hariç tutuldu.");
        return st;
    }
    if (window.isMinimized) {
        st.reason = QStringLiteral("Simge durumuna küçültülmüş pencere.");
        return st;
    }
    if (window.windowWidth < 80 || window.windowHeight < 60) {
        st.reason = QStringLiteral("Çok küçük yardımcı pencere hariç tutuldu.");
        return st;
    }

    if (window.isFullscreen) {
        if (cfg.fullscreenPolicy == FullscreenPolicy::Disable) {
            st.reason = QStringLiteral("Tam ekran pencere algılandı: efekt otomatik kapatıldı.");
            return st;
        }
        if (cfg.fullscreenPolicy == FullscreenPolicy::Dim) {
            st.visible = true;
            st.effectiveIntensity = std::round(std::clamp(cfg.intensity * 0.28, 0.08, 0.35) * 100.0) / 100.0;
            st.effectiveThicknessPx = std::min(cfg.thicknessPx, 2);
            st.effectiveMode = AnimationMode::Static;
            st.effectiveSpeed = 0.0;
            st.maxFps = 0;
            st.reason = QStringLiteral("Tam ekran pencere algılandı: ışık yoğunluğu azaltıldı ve statik moda alındı.");
            return st;
        }
    }

    const bool compactLowOverhead = cfg.lowResourceMode
        || (window.screenWidth > 0 && window.screenHeight > 0
            && (window.screenWidth <= 1366 || window.screenHeight <= 768));

    st.visible = true;
    st.effectiveIntensity = cfg.intensity;
    st.effectiveThicknessPx = compactLowOverhead ? std::min(cfg.thicknessPx, 4) : cfg.thicknessPx;
    st.effectiveMode = cfg.mode;
    st.effectiveSpeed = (cfg.mode == AnimationMode::Static) ? 0.0 : cfg.speed;
    st.maxFps = (cfg.mode == AnimationMode::Static) ? 0 : (compactLowOverhead ? 24 : 45);
    st.reason = compactLowOverhead
        ? QStringLiteral("Aktif pencere parıltısı etkin (düşük kaynak/kompakt sınır aktif, net kenar şeridi).")
        : QStringLiteral("Aktif pencere parıltısı etkin.");
    return st;
}

} // namespace zethropol::windowglow
