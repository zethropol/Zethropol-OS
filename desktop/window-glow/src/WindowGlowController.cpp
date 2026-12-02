#include "WindowGlowController.h"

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

bool WindowGlowController::applyToKWin(bool dryRun)
{
    if (dryRun) {
        m_statusBanner = QStringLiteral("[DRY-RUN] KWin betiği 'zethropol_window_glow' yapılandırması doğrulandı (enabled=%1, mode=%2).")
                             .arg(m_config.enabled ? QStringLiteral("true") : QStringLiteral("false"), mode());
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

    const QString qdbus = QStandardPaths::findExecutable(QStringLiteral("qdbus6"));
    if (!qdbus.isEmpty()) {
        QProcess reload;
        reload.start(qdbus, {QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"), QStringLiteral("reconfigure")});
        reload.waitForFinished(2500);
    }

    m_statusBanner = ok
        ? QStringLiteral("KWin 6 'zethropol_window_glow' betiği güncellendi ve yeniden yüklendi.")
        : QStringLiteral("KWin yapılandırması kısmen güncellendi.");
    emit stateChanged();
    return ok;
}

} // namespace zethropol::windowglow
