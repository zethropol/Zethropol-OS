#include "WindowGlowController.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QProcess>
#include <QStandardPaths>

namespace zethropol::windowglow {

WindowGlowController::WindowGlowController(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_store(configDir)
{
    m_store.load(&m_config, nullptr);
    m_statusBanner = m_config.enabled
        ? QStringLiteral("Pencere çevresi ışıklandırma etkin (%1, %2px, %%3).")
              .arg(mode())
              .arg(m_config.thicknessPx)
              .arg(qRound(m_config.intensity * 100.0))
        : QStringLiteral("Pencere çevresi ışıklandırma kapalı.");
}

bool WindowGlowController::saveAndNotify(const QString &successMessage)
{
    m_config = sanitizeConfig(m_config);
    QString err;
    if (!m_store.save(m_config, &err)) {
        m_statusBanner = QStringLiteral("Kayıt hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = successMessage;
    emit stateChanged();

    // Notify running overlay daemon over session D-Bus for instant live update
    if (QDBusConnection::sessionBus().isConnected()) {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            QStringLiteral("org.zethropol.WindowGlow"),
            QStringLiteral("/WindowGlow"),
            QStringLiteral("org.zethropol.WindowGlow"),
            QStringLiteral("reloadConfig"));
        QDBusConnection::sessionBus().send(msg);
    }
    return true;
}

bool WindowGlowController::setEnabled(bool enabled)
{
    m_config.enabled = enabled;
    return saveAndNotify(enabled
                             ? QStringLiteral("Pencere çevresi ışıklandırma açıldı (atomik kaydedildi).")
                             : QStringLiteral("Pencere çevresi ışıklandırma kapatıldı (atomik kaydedildi)."));
}

bool WindowGlowController::setMode(const QString &modeStr)
{
    m_config.mode = animationModeFromString(modeStr);
    return saveAndNotify(QStringLiteral("Animasyon modu '%1' olarak kaydedildi.").arg(mode()));
}

bool WindowGlowController::setIntensity(double value)
{
    m_config.intensity = value;
    m_config = sanitizeConfig(m_config);
    return saveAndNotify(QStringLiteral("Işık yoğunluğu %%1 olarak kaydedildi.").arg(qRound(m_config.intensity * 100.0)));
}

bool WindowGlowController::setThicknessPx(int px)
{
    m_config.thicknessPx = px;
    m_config = sanitizeConfig(m_config);
    return saveAndNotify(QStringLiteral("Kenar ışık kalınlığı %1 px olarak kaydedildi.").arg(m_config.thicknessPx));
}

bool WindowGlowController::setSpeed(double value)
{
    m_config.speed = value;
    m_config = sanitizeConfig(m_config);
    return saveAndNotify(QStringLiteral("Animasyon hızı %1x olarak kaydedildi.").arg(m_config.speed, 0, 'f', 2));
}

bool WindowGlowController::setFullscreenPolicy(const QString &policyStr)
{
    m_config.fullscreenPolicy = fullscreenPolicyFromString(policyStr);
    return saveAndNotify(QStringLiteral("Tam ekran politikası '%1' olarak kaydedildi.").arg(fullscreenPolicy()));
}

bool WindowGlowController::setLowResourceMode(bool lowRes)
{
    m_config.lowResourceMode = lowRes;
    return saveAndNotify(lowRes
                             ? QStringLiteral("Düşük kaynak / kompakt ekran koruma modu açıldı.")
                             : QStringLiteral("Düşük kaynak koruma modu kapatıldı."));
}

bool WindowGlowController::setPrimaryColor(const QString &hexColor)
{
    if (!isValidHexColor(hexColor)) {
        m_statusBanner = QStringLiteral("Geçersiz ana renk kodu: '%1' (#RRGGBB biçimi kullanın).").arg(hexColor);
        emit stateChanged();
        return false;
    }
    m_config.primaryColor = hexColor.trimmed().toUpper();
    return saveAndNotify(QStringLiteral("Ana kenar rengi %1 olarak atomik kaydedildi.").arg(m_config.primaryColor));
}

bool WindowGlowController::setSecondaryColor(const QString &hexColor)
{
    if (!isValidHexColor(hexColor)) {
        m_statusBanner = QStringLiteral("Geçersiz ikincil renk kodu: '%1' (#RRGGBB biçimi kullanın).").arg(hexColor);
        emit stateChanged();
        return false;
    }
    m_config.secondaryColor = hexColor.trimmed().toUpper();
    return saveAndNotify(QStringLiteral("İkincil parıltı rengi %1 olarak atomik kaydedildi.").arg(m_config.secondaryColor));
}

bool WindowGlowController::setAccentColor(const QString &hexColor)
{
    if (!isValidHexColor(hexColor)) {
        m_statusBanner = QStringLiteral("Geçersiz vurgu renk kodu: '%1' (#RRGGBB biçimi kullanın).").arg(hexColor);
        emit stateChanged();
        return false;
    }
    m_config.accentColor = hexColor.trimmed().toUpper();
    return saveAndNotify(QStringLiteral("Vurgu rengi %1 olarak atomik kaydedildi.").arg(m_config.accentColor));
}

bool WindowGlowController::applyColorPreset(const QString &presetName)
{
    const QString p = presetName.trimmed().toLower();
    if (p == QStringLiteral("cyan") || p == QStringLiteral("neon-cyan") || p == QStringLiteral("camgobegi")) {
        m_config.primaryColor = QStringLiteral("#00E5FF");
        m_config.secondaryColor = QStringLiteral("#2979FF");
        m_config.accentColor = QStringLiteral("#7C4DFF");
    } else if (p == QStringLiteral("violet") || p == QStringLiteral("mor")) {
        m_config.primaryColor = QStringLiteral("#7C4DFF");
        m_config.secondaryColor = QStringLiteral("#2979FF");
        m_config.accentColor = QStringLiteral("#00E5FF");
    } else if (p == QStringLiteral("emerald") || p == QStringLiteral("zumrut") || p == QStringLiteral("green")) {
        m_config.primaryColor = QStringLiteral("#00E676");
        m_config.secondaryColor = QStringLiteral("#00B0FF");
        m_config.accentColor = QStringLiteral("#00E5FF");
    } else if (p == QStringLiteral("crimson") || p == QStringLiteral("kizil") || p == QStringLiteral("red")) {
        m_config.primaryColor = QStringLiteral("#FF1744");
        m_config.secondaryColor = QStringLiteral("#FF5252");
        m_config.accentColor = QStringLiteral("#FF9100");
    } else if (p == QStringLiteral("amber") || p == QStringLiteral("kehribar") || p == QStringLiteral("gold")) {
        m_config.primaryColor = QStringLiteral("#FFB300");
        m_config.secondaryColor = QStringLiteral("#FF6D00");
        m_config.accentColor = QStringLiteral("#FFD54F");
    } else if (p == QStringLiteral("white") || p == QStringLiteral("beyaz") || p == QStringLiteral("ice")) {
        m_config.primaryColor = QStringLiteral("#FFFFFF");
        m_config.secondaryColor = QStringLiteral("#00E5FF");
        m_config.accentColor = QStringLiteral("#2979FF");
    } else {
        m_statusBanner = QStringLiteral("Bilinmeyen renk paleti: '%1'.").arg(presetName);
        emit stateChanged();
        return false;
    }
    return saveAndNotify(QStringLiteral("Renk paleti '%1' (%2 / %3) atomik kaydedildi.")
                             .arg(p, m_config.primaryColor, m_config.secondaryColor));
}

QVariantMap WindowGlowController::kwinConfigSnapshot() const
{
    return QVariantMap{
        {QStringLiteral("zethropol_window_glowEnabled"), m_config.enabled},
        {QStringLiteral("enabled"), m_config.enabled},
        {QStringLiteral("mode"), mode()},
        {QStringLiteral("intensity"), m_config.intensity},
        {QStringLiteral("thicknessPx"), m_config.thicknessPx},
        {QStringLiteral("speed"), m_config.speed},
        {QStringLiteral("fullscreenPolicy"), fullscreenPolicy()},
        {QStringLiteral("lowResourceMode"), m_config.lowResourceMode},
        {QStringLiteral("primaryColor"), m_config.primaryColor},
        {QStringLiteral("secondaryColor"), m_config.secondaryColor},
        {QStringLiteral("accentColor"), m_config.accentColor}
    };
}

bool WindowGlowController::applyToKWin(bool dryRun)
{
    if (dryRun) {
        m_statusBanner = QStringLiteral("[DRY-RUN] KWin betiği 'zethropol_window_glow' hazır (enabled=%1, mode=%2, colors=%3/%4).")
                             .arg(m_config.enabled ? QStringLiteral("true") : QStringLiteral("false"),
                                  mode(), m_config.primaryColor, m_config.secondaryColor);
        emit stateChanged();
        return true;
    }

    const QString kwrite = QStandardPaths::findExecutable(QStringLiteral("kwriteconfig6"));
    if (kwrite.isEmpty()) {
        m_statusBanner = QStringLiteral("kwriteconfig6 bulunamadı; ayarlar JSON dosyasına kaydedildi.");
        emit stateChanged();
        return false;
    }

    auto writeKey = [&kwrite](const QString &group, const QString &key, const QString &val) {
        QProcess proc;
        proc.start(kwrite, {
            QStringLiteral("--file"), QStringLiteral("kwinrc"),
            QStringLiteral("--group"), group,
            QStringLiteral("--key"), key, val
        });
        proc.waitForFinished(2500);
        return proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0;
    };

    bool ok = true;
    ok = writeKey(QStringLiteral("Plugins"), QStringLiteral("zethropol_window_glowEnabled"),
                  m_config.enabled ? QStringLiteral("true") : QStringLiteral("false")) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("enabled"),
                  m_config.enabled ? QStringLiteral("true") : QStringLiteral("false")) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("mode"), mode()) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("intensity"),
                  QString::number(m_config.intensity, 'f', 2)) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("thicknessPx"),
                  QString::number(m_config.thicknessPx)) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("speed"),
                  QString::number(m_config.speed, 'f', 2)) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("fullscreenPolicy"),
                  fullscreenPolicy()) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("lowResourceMode"),
                  m_config.lowResourceMode ? QStringLiteral("true") : QStringLiteral("false")) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("primaryColor"),
                  m_config.primaryColor) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("secondaryColor"),
                  m_config.secondaryColor) && ok;
    ok = writeKey(QStringLiteral("Script-zethropol_window_glow"), QStringLiteral("accentColor"),
                  m_config.accentColor) && ok;

    // Ensure the LayerShellQt overlay user daemon matches the enabled state (fixes fresh installs where the service was never started)
    const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    if (!systemctl.isEmpty()) {
        QProcess svc;
        if (m_config.enabled) {
            svc.start(systemctl, {QStringLiteral("--user"), QStringLiteral("enable"), QStringLiteral("--now"),
                                  QStringLiteral("zethropol-window-glow.service")});
            svc.waitForFinished(3000);
        } else {
            svc.start(systemctl, {QStringLiteral("--user"), QStringLiteral("stop"),
                                  QStringLiteral("zethropol-window-glow.service")});
            svc.waitForFinished(3000);
        }
    }

    const QString qdbus = QStandardPaths::findExecutable(QStringLiteral("qdbus6"));
    if (!qdbus.isEmpty()) {
        QProcess reload;
        reload.start(qdbus, {QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"), QStringLiteral("reconfigure")});
        reload.waitForFinished(2500);
    }

    // Explicitly reload KWin 6 script via org.kde.kwin.Scripting over session D-Bus
    if (QDBusConnection::sessionBus().isConnected()) {
        QDBusConnection bus = QDBusConnection::sessionBus();
        QDBusMessage unloadMsg = QDBusMessage::createMethodCall(
            QStringLiteral("org.kde.KWin"),
            QStringLiteral("/Scripting"),
            QStringLiteral("org.kde.kwin.Scripting"),
            QStringLiteral("unloadScript"));
        unloadMsg << QStringLiteral("zethropol_window_glow");
        bus.call(unloadMsg, QDBus::Block, 2000);

        if (m_config.enabled) {
            QDBusMessage loadMsg = QDBusMessage::createMethodCall(
                QStringLiteral("org.kde.KWin"),
                QStringLiteral("/Scripting"),
                QStringLiteral("org.kde.kwin.Scripting"),
                QStringLiteral("loadScript"));
            loadMsg << QStringLiteral("/usr/share/kwin/scripts/zethropol_window_glow/contents/code/main.js")
                    << QStringLiteral("zethropol_window_glow");
            const QDBusMessage loadReply = bus.call(loadMsg, QDBus::Block, 2000);
            if (loadReply.type() == QDBusMessage::ErrorMessage
                || (!loadReply.arguments().isEmpty() && loadReply.arguments().first().toInt() < 0)) {
                QDBusMessage fallbackLoad = QDBusMessage::createMethodCall(
                    QStringLiteral("org.kde.KWin"),
                    QStringLiteral("/Scripting"),
                    QStringLiteral("org.kde.kwin.Scripting"),
                    QStringLiteral("loadScript"));
                fallbackLoad << QStringLiteral("/usr/share/kwin/scripts/zethropol_window_glow")
                             << QStringLiteral("zethropol_window_glow");
                bus.call(fallbackLoad, QDBus::Block, 2000);
            }

            QDBusMessage startMsg = QDBusMessage::createMethodCall(
                QStringLiteral("org.kde.KWin"),
                QStringLiteral("/Scripting"),
                QStringLiteral("org.kde.kwin.Scripting"),
                QStringLiteral("start"));
            bus.call(startMsg, QDBus::Block, 2000);
        }
    }

    m_statusBanner = ok
        ? QStringLiteral("KWin 6 'zethropol_window_glow' güncellendi (%1 / %2) ve yeniden yüklendi.")
              .arg(m_config.primaryColor, m_config.secondaryColor)
        : QStringLiteral("KWin yapılandırması kısmen güncellendi.");
    emit stateChanged();
    return ok;
}

} // namespace zethropol::windowglow
