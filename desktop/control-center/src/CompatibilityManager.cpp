#include "CompatibilityManager.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {

const QRegularExpression &profileNameRegex()
{
    static const QRegularExpression re(QStringLiteral("^[a-z0-9][a-z0-9_-]{0,47}$"));
    return re;
}

QString extractErrorText(const QByteArray &stderrBytes, const QByteArray &stdoutBytes, int exitCode)
{
    const QString err = QString::fromUtf8(stderrBytes).trimmed();
    if (!err.isEmpty())
        return err.left(400);
    const QString out = QString::fromUtf8(stdoutBytes).trimmed();
    if (!out.isEmpty())
        return out.left(400);
    return QStringLiteral("Komut %1 çıkış koduyla başarısız oldu.").arg(exitCode);
}

} // namespace

CompatibilityManager::CompatibilityManager(QObject *parent)
    : QObject(parent)
{
    m_initialRefreshTimer.setSingleShot(true);
    m_initialRefreshTimer.setInterval(0);
    connect(&m_initialRefreshTimer, &QTimer::timeout, this, &CompatibilityManager::refresh);

    m_opTimeoutTimer.setSingleShot(true);
    connect(&m_opTimeoutTimer, &QTimer::timeout, this, &CompatibilityManager::handleActiveProcessTimeout);

    m_initialRefreshTimer.start();
}

CompatibilityManager::~CompatibilityManager()
{
    m_initialRefreshTimer.stop();
    m_opTimeoutTimer.stop();

    if (m_activeProcess) {
        m_activeProcess->disconnect(this);
        if (m_activeProcess->state() != QProcess::NotRunning) {
            m_activeProcess->terminate();
            if (!m_activeProcess->waitForFinished(1000)) {
                m_activeProcess->kill();
                m_activeProcess->waitForFinished(500);
            }
        }
        delete m_activeProcess;
    }

    for (const QPointer<QProcess> &proc : std::as_const(m_launchedProcesses)) {
        if (!proc)
            continue;
        proc->disconnect(this);
        if (proc->state() != QProcess::NotRunning) {
            proc->terminate();
            if (!proc->waitForFinished(500)) {
                proc->kill();
                proc->waitForFinished(500);
            }
        }
        delete proc;
    }
    m_launchedProcesses.clear();
}

bool CompatibilityManager::available() const { return m_available; }
bool CompatibilityManager::busy() const { return m_busy; }
bool CompatibilityManager::launching() const { return m_launching; }
QString CompatibilityManager::statusMessage() const { return m_statusMessage; }
QString CompatibilityManager::lastError() const { return m_lastError; }

QString CompatibilityManager::wineVersion() const { return m_wineVersion; }
QString CompatibilityManager::wineMode() const { return m_wineMode; }
bool CompatibilityManager::vulkanAvailable() const { return m_vulkanAvailable; }
bool CompatibilityManager::hardwareVulkan13() const { return m_hardwareVulkan13; }
QString CompatibilityManager::vulkanGpuName() const { return m_vulkanGpuName; }
QString CompatibilityManager::vulkanApiVersion() const { return m_vulkanApiVersion; }
QString CompatibilityManager::vulkanReason() const { return m_vulkanReason; }
bool CompatibilityManager::dxvkAvailable() const { return m_dxvkAvailable; }
QString CompatibilityManager::dxvkSource() const { return m_dxvkSource; }
bool CompatibilityManager::vkd3dAvailable() const { return m_vkd3dAvailable; }
bool CompatibilityManager::bwrapAvailable() const { return m_bwrapAvailable; }
QString CompatibilityManager::bwrapPath() const { return m_bwrapPath; }
QString CompatibilityManager::gpuTierLabel() const { return m_gpuTierLabel; }
QStringList CompatibilityManager::gpuLimitations() const { return m_gpuLimitations; }
QString CompatibilityManager::anticheatNotice() const { return m_anticheatNotice; }

QVariantList CompatibilityManager::profiles() const { return m_profiles; }
int CompatibilityManager::profileCount() const { return m_profiles.size(); }
QVariantMap CompatibilityManager::lastDryRunPlan() const { return m_lastDryRunPlan; }
QVariantList CompatibilityManager::runtimeComponents() const { return m_runtimeComponents; }
QString CompatibilityManager::runtimeActiveProfile() const { return m_runtimeActiveProfile; }
bool CompatibilityManager::winetricksAvailable() const { return m_winetricksAvailable; }
QString CompatibilityManager::winetricksVersion() const { return m_winetricksVersion; }
QString CompatibilityManager::runtimeLastLog() const { return m_runtimeLastLog; }
QVariantMap CompatibilityManager::pendingRuntimePlan() const { return m_pendingRuntimePlan; }
QVariantList CompatibilityManager::installedApps() const { return m_installedApps; }
QString CompatibilityManager::appsActiveProfile() const { return m_appsActiveProfile; }
QString CompatibilityManager::appsLastLog() const { return m_appsLastLog; }
QString CompatibilityManager::tweaksActiveProfile() const { return m_tweaksActiveProfile; }
QString CompatibilityManager::tweaksWinVersion() const { return m_tweaksWinVersion; }
int CompatibilityManager::tweaksDpi() const { return m_tweaksDpi; }
QVariantList CompatibilityManager::tweaksDllOverrides() const { return m_tweaksDllOverrides; }
QString CompatibilityManager::tweaksLastLog() const { return m_tweaksLastLog; }
bool CompatibilityManager::steamInstalled() const { return m_steamInstalled; }
QString CompatibilityManager::steamStatusMessage() const { return m_steamStatusMessage; }
QVariantList CompatibilityManager::steamLibraries() const { return m_steamLibraries; }
QVariantList CompatibilityManager::protonVersions() const { return m_protonVersions; }
QVariantList CompatibilityManager::steamGames() const { return m_steamGames; }
QVariantList CompatibilityManager::steamRealGames() const { return m_steamRealGames; }
QVariantList CompatibilityManager::steamCompatibilityTools() const { return m_steamCompatibilityTools; }
QVariantList CompatibilityManager::steamRuntimeComponents() const { return m_steamRuntimeComponents; }
QString CompatibilityManager::steamLastLog() const { return m_steamLastLog; }
QString CompatibilityManager::installLastLog() const { return m_installLastLog; }
QVariantMap CompatibilityManager::pendingInstallPlan() const { return m_pendingInstallPlan; }
QVariantMap CompatibilityManager::lastInstallResult() const { return m_lastInstallResult; }
QVariantList CompatibilityManager::compatToolMappings() const { return m_compatToolMappings; }
QVariantMap CompatibilityManager::compatDefaultTool() const { return m_compatDefaultTool; }
QVariantList CompatibilityManager::geProtonReleases() const { return m_geProtonReleases; }
QString CompatibilityManager::protonLastLog() const { return m_protonLastLog; }

void CompatibilityManager::setPrefixCtlPath(const QString &path)
{
    m_initialRefreshTimer.stop();
    m_customPrefixCtl = path.trimmed();
}

void CompatibilityManager::setWineRunPath(const QString &path)
{
    m_initialRefreshTimer.stop();
    m_customWineRun = path.trimmed();
}

void CompatibilityManager::setProcessEnvironment(const QProcessEnvironment &env)
{
    m_initialRefreshTimer.stop();
    m_hasCustomEnv = true;
    m_customEnv = env;
}

void CompatibilityManager::setCommandTimeoutMs(int timeoutMs)
{
    if (timeoutMs >= 50)
        m_commandTimeoutMs = timeoutMs;
}

void CompatibilityManager::setInitTimeoutMs(int timeoutMs)
{
    if (timeoutMs >= 50)
        m_initTimeoutMs = timeoutMs;
}

bool CompatibilityManager::isValidProfileName(const QString &name)
{
    return profileNameRegex().match(name).hasMatch();
}

bool CompatibilityManager::isValidTemplate(const QString &templateName)
{
    return templateName == QStringLiteral("default-win64")
        || templateName == QStringLiteral("classic-win32");
}

bool CompatibilityManager::isValidRenderer(const QString &renderer)
{
    return renderer == QStringLiteral("auto")
        || renderer == QStringLiteral("dxvk")
        || renderer == QStringLiteral("wined3d");
}

bool CompatibilityManager::isSupportedTargetPath(const QString &filePath)
{
    if (filePath.isEmpty())
        return false;
    const QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile())
        return false;
    const QString suffix = fi.suffix().toLower();
    return suffix == QStringLiteral("exe")
        || suffix == QStringLiteral("msi")
        || suffix == QStringLiteral("lnk");
}

QString CompatibilityManager::localPathFromUrl(const QUrl &url) const
{
    if (url.isLocalFile())
        return url.toLocalFile();
    return url.toString();
}

QString CompatibilityManager::resolvePrefixCtl() const
{
    if (!m_customPrefixCtl.isEmpty()) {
        const QFileInfo fi(m_customPrefixCtl);
        return (fi.exists() && fi.isExecutable()) ? fi.absoluteFilePath() : QString();
    }
    return QStandardPaths::findExecutable(QStringLiteral("zethropol-prefix-ctl"));
}

QString CompatibilityManager::resolveWineRun() const
{
    if (!m_customWineRun.isEmpty()) {
        const QFileInfo fi(m_customWineRun);
        return (fi.exists() && fi.isExecutable()) ? fi.absoluteFilePath() : QString();
    }
    return QStandardPaths::findExecutable(QStringLiteral("zethropol-wine-run"));
}

QString CompatibilityManager::normalizeTargetPath(const QString &targetPathOrUrl) const
{
    const QString trimmed = targetPathOrUrl.trimmed();
    if (trimmed.isEmpty())
        return {};
    if (trimmed.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QUrl url(trimmed);
        if (url.isLocalFile())
            return url.toLocalFile();
    }
    return trimmed;
}

QProcessEnvironment CompatibilityManager::effectiveEnvironment() const
{
    if (m_hasCustomEnv)
        return m_customEnv;
    return QProcessEnvironment::systemEnvironment();
}

void CompatibilityManager::refresh()
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        return;
    }

    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_busy = false;
        m_lastError.clear();
        m_wineVersion = QStringLiteral("Bilinmiyor");
        m_wineMode = QStringLiteral("unknown");
        m_vulkanAvailable = false;
        m_hardwareVulkan13 = false;
        m_vulkanGpuName = QStringLiteral("Bilinmiyor");
        m_vulkanApiVersion = QStringLiteral("N/A");
        m_vulkanReason = QStringLiteral("zethropol-compatibility paketi kurulu değil.");
        m_dxvkAvailable = false;
        m_dxvkSource = QStringLiteral("none");
        m_vkd3dAvailable = false;
        m_bwrapAvailable = false;
        m_bwrapPath = QStringLiteral("not-installed");
        m_profiles.clear();
        m_statusMessage = QStringLiteral("zethropol-compatibility paketi kurulu değil.");
        emit stateChanged();
        emit refreshFinished(false);
        return;
    }

    m_lastError.clear();
    m_pendingAuditProfiles.clear();
    m_statusMessage = QStringLiteral("Wine, Vulkan ve profil durumu yenileniyor...");
    startCommand(ActiveOp::RefreshProbe, ctl, {QStringLiteral("probe"), QStringLiteral("--json")}, m_commandTimeoutMs);
}

void CompatibilityManager::initProfile(const QString &profile,
                                       const QString &templateName,
                                       const QString &renderer,
                                       bool sandboxEnabled,
                                       bool force)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("init"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı: yalnızca küçük harf, rakam, '-' ve '_' kullanılabilir.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("init"), false, m_lastError);
        return;
    }
    if (!isValidTemplate(templateName)) {
        m_lastError = QStringLiteral("Desteklenmeyen profil şablonu: %1").arg(templateName);
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("init"), false, m_lastError);
        return;
    }
    if (!isValidRenderer(renderer)) {
        m_lastError = QStringLiteral("Desteklenmeyen grafik motoru: %1").arg(renderer);
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("init"), false, m_lastError);
        return;
    }

    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("init"), false, m_lastError);
        return;
    }

    QStringList args = {
        QStringLiteral("init"),
        profile,
        QStringLiteral("--template"),
        templateName,
        QStringLiteral("--renderer"),
        renderer,
        QStringLiteral("--json")
    };
    if (!sandboxEnabled)
        args.append(QStringLiteral("--no-sandbox"));
    if (force)
        args.append(QStringLiteral("--force"));

    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profili oluşturuluyor (%2)...").arg(profile, templateName);
    startCommand(ActiveOp::InitProfile, ctl, args, m_initTimeoutMs, profile);
}

void CompatibilityManager::auditProfile(const QString &profile, bool fix)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("audit"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("audit"), false, m_lastError);
        return;
    }

    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("audit"), false, m_lastError);
        return;
    }

    QStringList args = {QStringLiteral("audit"), profile, QStringLiteral("--json")};
    if (fix)
        args.append(QStringLiteral("--fix"));

    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profili denetleniyor...").arg(profile);
    startCommand(ActiveOp::AuditProfile, ctl, args, m_commandTimeoutMs, profile);
}

void CompatibilityManager::syncShortcuts(const QString &profile)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("sync-shortcuts"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("sync-shortcuts"), false, m_lastError);
        return;
    }

    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("sync-shortcuts"), false, m_lastError);
        return;
    }

    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profilindeki .lnk kısayolları eşitleniyor...").arg(profile);
    startCommand(ActiveOp::SyncShortcuts, ctl,
                 {QStringLiteral("sync-shortcuts"), profile, QStringLiteral("--json")},
                 m_commandTimeoutMs, profile);
}

void CompatibilityManager::installGamingLayers(const QString &profile,
                                               bool includeVkd3d,
                                               bool noticeAccepted)
{
    m_initialRefreshTimer.stop();
    if (!noticeAccepted) {
        m_lastError = QStringLiteral("Anti-cheat / EULA uyarısı açıkça onaylanmadan DXVK/VKD3D kurulamaz.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("install-dxvk"), false, m_lastError);
        return;
    }
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("install-dxvk"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("install-dxvk"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("install-dxvk"), false, m_lastError);
        return;
    }

    QStringList args = {
        QStringLiteral("install-dxvk"),
        profile,
        QStringLiteral("--accept-notice"),
        QStringLiteral("--json")
    };
    if (includeVkd3d)
        args.append(QStringLiteral("--with-vkd3d"));

    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profiline izole DXVK%2 kuruluyor...")
                          .arg(profile, includeVkd3d ? QStringLiteral("/VKD3D") : QString());
    startCommand(ActiveOp::InstallGamingLayers, ctl, args, m_commandTimeoutMs, profile);
}

void CompatibilityManager::removeGamingLayers(const QString &profile)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove-dxvk"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove-dxvk"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove-dxvk"), false, m_lastError);
        return;
    }

    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profilinden DXVK/VKD3D kaldırılıyor...").arg(profile);
    startCommand(ActiveOp::RemoveGamingLayers, ctl,
                 {QStringLiteral("remove-dxvk"), profile, QStringLiteral("--json")},
                 m_commandTimeoutMs, profile);
}

void CompatibilityManager::removeProfile(const QString &profile, bool userConfirmed)
{
    m_initialRefreshTimer.stop();
    if (!userConfirmed) {
        m_lastError = QStringLiteral("Profil silme işlemi için açık kullanıcı onayı gereklidir.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove"), false, m_lastError);
        return;
    }
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove"), false, m_lastError);
        return;
    }

    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("remove"), false, m_lastError);
        return;
    }

    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profili siliniyor...").arg(profile);
    startCommand(ActiveOp::RemoveProfile, ctl,
                 {QStringLiteral("remove"), profile, QStringLiteral("--yes"), QStringLiteral("--json")},
                 m_commandTimeoutMs, profile);
}

void CompatibilityManager::previewLaunch(const QString &targetPathOrUrl,
                                         const QString &profile,
                                         const QString &renderer,
                                         bool sandboxEnabled)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit dryRunCompleted(false, {});
        return;
    }
    const QString target = normalizeTargetPath(targetPathOrUrl);
    if (!isSupportedTargetPath(target)) {
        m_lastError = QStringLiteral("Geçerli bir .exe, .msi veya .lnk dosyası seçin.");
        m_statusMessage = m_lastError;
        m_lastDryRunPlan.clear();
        emit stateChanged();
        emit dryRunCompleted(false, {});
        return;
    }
    if (!isValidProfileName(profile) || !isValidRenderer(renderer)) {
        m_lastError = QStringLiteral("Geçersiz profil adı veya grafik motoru.");
        m_statusMessage = m_lastError;
        m_lastDryRunPlan.clear();
        emit stateChanged();
        emit dryRunCompleted(false, {});
        return;
    }

    const QString runner = resolveWineRun();
    if (runner.isEmpty()) {
        m_lastError = QStringLiteral("zethropol-wine-run bulunamadı.");
        m_statusMessage = m_lastError;
        m_lastDryRunPlan.clear();
        emit stateChanged();
        emit dryRunCompleted(false, {});
        return;
    }

    QStringList args = {
        QStringLiteral("--profile"), profile,
        QStringLiteral("--renderer"), renderer,
        QStringLiteral("--dry-run"),
        QStringLiteral("--json")
    };
    if (!sandboxEnabled)
        args.append(QStringLiteral("--no-sandbox"));
    args.append(QStringLiteral("--"));
    args.append(target);

    m_lastError.clear();
    m_statusMessage = QStringLiteral("Çalıştırma planı önizleniyor...");
    startCommand(ActiveOp::DryRun, runner, args, m_commandTimeoutMs, profile);
}

void CompatibilityManager::launchTarget(const QString &targetPathOrUrl,
                                        const QString &profile,
                                        const QString &renderer,
                                        bool sandboxEnabled)
{
    m_initialRefreshTimer.stop();
    const QString target = normalizeTargetPath(targetPathOrUrl);
    if (!isSupportedTargetPath(target)) {
        m_lastError = QStringLiteral("Geçerli bir .exe, .msi veya .lnk dosyası seçin.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit launchFinished(target, -1, m_lastError);
        return;
    }
    if (!isValidProfileName(profile) || !isValidRenderer(renderer)) {
        m_lastError = QStringLiteral("Geçersiz profil adı veya grafik motoru.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit launchFinished(target, -1, m_lastError);
        return;
    }

    const QString runner = resolveWineRun();
    if (runner.isEmpty()) {
        m_lastError = QStringLiteral("zethropol-wine-run bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit launchFinished(target, -1, m_lastError);
        return;
    }

    QStringList args = {
        QStringLiteral("--profile"), profile,
        QStringLiteral("--renderer"), renderer
    };
    if (!sandboxEnabled)
        args.append(QStringLiteral("--no-sandbox"));
    args.append(QStringLiteral("--"));
    args.append(target);

    auto *proc = new QProcess(this);
    proc->setProcessEnvironment(effectiveEnvironment());
    m_launchedProcesses.append(proc);

    m_launching = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' başlatılıyor (%2 / %3)...")
                          .arg(QFileInfo(target).fileName(), profile, renderer);
    emit stateChanged();

    connect(proc, &QProcess::finished, this,
            [this, proc, target](int exitCode, QProcess::ExitStatus exitStatus) {
                const QString stderrText = QString::fromUtf8(proc->readAllStandardError()).trimmed();
                m_launchedProcesses.removeAll(proc);
                proc->deleteLater();
                m_launching = !m_launchedProcesses.isEmpty();

                const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
                if (ok) {
                    m_lastError.clear();
                    m_statusMessage = QStringLiteral("'%1' başarıyla sonlandı.").arg(QFileInfo(target).fileName());
                } else {
                    m_lastError = stderrText.isEmpty()
                        ? QStringLiteral("'%1' %2 çıkış koduyla sonlandı.").arg(QFileInfo(target).fileName()).arg(exitCode)
                        : stderrText.left(400);
                    m_statusMessage = m_lastError;
                }
                emit stateChanged();
                emit launchFinished(target, exitCode, m_statusMessage);
            });

    connect(proc, &QProcess::errorOccurred, this,
            [this, proc, target](QProcess::ProcessError) {
                if (proc->state() != QProcess::NotRunning)
                    return;
                m_launchedProcesses.removeAll(proc);
                proc->deleteLater();
                m_launching = !m_launchedProcesses.isEmpty();
                m_lastError = QStringLiteral("'%1' başlatılamadı.").arg(QFileInfo(target).fileName());
                m_statusMessage = m_lastError;
                emit stateChanged();
                emit launchFinished(target, -1, m_lastError);
            });

    proc->start(runner, args);
}

void CompatibilityManager::startCommand(ActiveOp op,
                                        const QString &program,
                                        const QStringList &args,
                                        int timeoutMs,
                                        const QString &contextProfile)
{
    m_activeOp = op;
    m_activeContextProfile = contextProfile;
    m_activeTimedOut = false;
    m_busy = true;

    auto *proc = new QProcess(this);
    proc->setProcessEnvironment(effectiveEnvironment());
    m_activeProcess = proc;

    connect(proc, &QProcess::finished, this, &CompatibilityManager::handleActiveProcessFinished);
    connect(proc, &QProcess::errorOccurred, this, &CompatibilityManager::handleActiveProcessError);

    m_opTimeoutTimer.start(timeoutMs);
    emit stateChanged();
    proc->start(program, args);
}

void CompatibilityManager::handleActiveProcessTimeout()
{
    if (!m_activeProcess)
        return;
    m_activeTimedOut = true;
    m_activeProcess->terminate();
    QTimer::singleShot(1000, this, [proc = m_activeProcess]() {
        if (proc && proc->state() != QProcess::NotRunning)
            proc->kill();
    });
}

void CompatibilityManager::handleActiveProcessError(QProcess::ProcessError error)
{
    if (!m_activeProcess)
        return;
    if (error != QProcess::FailedToStart)
        return;

    m_opTimeoutTimer.stop();
    const ActiveOp op = m_activeOp;
    QProcess *proc = m_activeProcess;
    m_activeProcess = nullptr;
    m_activeOp = ActiveOp::None;
    proc->disconnect(this);
    proc->deleteLater();

    const QString msg = QStringLiteral("Uyumluluk yardımcı aracı başlatılamadı.");
    if (op == ActiveOp::RefreshProbe || op == ActiveOp::RefreshList || op == ActiveOp::RefreshAudit) {
        m_available = false;
        m_busy = false;
        m_lastError = msg;
        m_statusMessage = msg;
        emit stateChanged();
        emit refreshFinished(false);
    } else if (op == ActiveOp::DryRun) {
        m_busy = false;
        m_lastError = msg;
        m_statusMessage = msg;
        m_lastDryRunPlan.clear();
        emit stateChanged();
        emit dryRunCompleted(false, {});
    } else {
        finishActiveOp(false, QStringLiteral("operation"), msg, msg);
    }
}

void CompatibilityManager::handleActiveProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    m_opTimeoutTimer.stop();
    QProcess *proc = m_activeProcess;
    if (!proc)
        return;

    const QByteArray stdoutBytes = proc->readAllStandardOutput();
    const QByteArray stderrBytes = proc->readAllStandardError();
    const ActiveOp op = m_activeOp;
    const QString ctxProfile = m_activeContextProfile;
    const bool timedOut = m_activeTimedOut;

    m_activeProcess = nullptr;
    m_activeOp = ActiveOp::None;
    m_activeContextProfile.clear();
    m_activeTimedOut = false;
    proc->disconnect(this);
    proc->deleteLater();

    if (timedOut) {
        const QString msg = QStringLiteral("İşlem zaman aşımına uğradı.");
        if (op == ActiveOp::RefreshProbe || op == ActiveOp::RefreshList || op == ActiveOp::RefreshAudit) {
            m_busy = false;
            m_lastError = msg;
            m_statusMessage = msg;
            emit stateChanged();
            emit refreshFinished(false);
        } else if (op == ActiveOp::DryRun) {
            m_busy = false;
            m_lastError = msg;
            m_statusMessage = msg;
            m_lastDryRunPlan.clear();
            emit stateChanged();
            emit dryRunCompleted(false, {});
        } else {
            finishActiveOp(false, QStringLiteral("timeout"), msg, msg);
        }
        return;
    }

    const bool normalZero = (exitStatus == QProcess::NormalExit && exitCode == 0);
    QString parseErr;

    switch (op) {
    case ActiveOp::RefreshProbe:
        if (!normalZero || !parseProbeJson(stdoutBytes, &parseErr)) {
            m_available = false;
            m_busy = false;
            m_lastError = parseErr.isEmpty() ? extractErrorText(stderrBytes, stdoutBytes, exitCode) : parseErr;
            m_statusMessage = m_lastError;
            emit stateChanged();
            emit refreshFinished(false);
            return;
        }
        m_available = true;
        startCommand(ActiveOp::RefreshList, resolvePrefixCtl(),
                     {QStringLiteral("list"), QStringLiteral("--json")}, m_commandTimeoutMs);
        return;

    case ActiveOp::RefreshList:
        if (!normalZero || !parseListJson(stdoutBytes, &parseErr)) {
            m_busy = false;
            m_lastError = parseErr.isEmpty() ? extractErrorText(stderrBytes, stdoutBytes, exitCode) : parseErr;
            m_statusMessage = m_lastError;
            emit stateChanged();
            emit refreshFinished(false);
            return;
        }
        startNextAuditInRefresh();
        return;

    case ActiveOp::RefreshAudit:
        // Note: `audit --json` exits 1 when an audit check fails, while still emitting valid JSON.
        if (!applyAuditJson(ctxProfile, stdoutBytes, &parseErr)) {
            // Keep profile visible with audit unknown/failed detail
            for (int i = 0; i < m_profiles.size(); ++i) {
                QVariantMap item = m_profiles[i].toMap();
                if (item.value(QStringLiteral("profile")).toString() == ctxProfile) {
                    item.insert(QStringLiteral("auditPassed"), false);
                    item.insert(QStringLiteral("auditError"), parseErr);
                    m_profiles[i] = item;
                    break;
                }
            }
        }
        startNextAuditInRefresh();
        return;

    case ActiveOp::InitProfile: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            finishActiveOp(false, QStringLiteral("init"), err, err);
            return;
        }
        const QString msg = QStringLiteral("'%1' profili başarıyla oluşturuldu ve doğrulandı.").arg(ctxProfile);
        finishActiveOp(true, QStringLiteral("init"), msg);
        refresh();
        return;
    }

    case ActiveOp::AuditProfile: {
        if (!applyAuditJson(ctxProfile, stdoutBytes, &parseErr)) {
            const QString err = parseErr.isEmpty() ? extractErrorText(stderrBytes, stdoutBytes, exitCode) : parseErr;
            finishActiveOp(false, QStringLiteral("audit"), err, err);
            return;
        }
        const QString msg = normalZero
            ? QStringLiteral("'%1' profili izolasyon denetiminden geçti (PASS).").arg(ctxProfile)
            : QStringLiteral("'%1' profili denetiminde düzeltme gereken bulgular var.").arg(ctxProfile);
        finishActiveOp(normalZero, QStringLiteral("audit"), msg, normalZero ? QString() : msg);
        return;
    }

    case ActiveOp::SyncShortcuts: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            finishActiveOp(false, QStringLiteral("sync-shortcuts"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        const int conv = obj.value(QStringLiteral("converted")).toArray().size();
        const int skip = obj.value(QStringLiteral("skipped")).toArray().size();
        const QString msg = QStringLiteral("'%1' kısayolları eşitlendi: %2 dönüştürüldü, %3 atlandı.")
                                .arg(ctxProfile).arg(conv).arg(skip);
        finishActiveOp(true, QStringLiteral("sync-shortcuts"), msg);
        return;
    }

    case ActiveOp::InstallGamingLayers: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            finishActiveOp(false, QStringLiteral("install-dxvk"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        const int dxvkCount = obj.value(QStringLiteral("dxvk_files")).toArray().size();
        const int vkd3dCount = obj.value(QStringLiteral("vkd3d_files")).toArray().size();
        const QString msg = QStringLiteral("'%1' profiline izole DXVK/VKD3D kuruldu (DXVK: %2, VKD3D: %3 dosya).")
                                .arg(ctxProfile).arg(dxvkCount).arg(vkd3dCount);
        finishActiveOp(true, QStringLiteral("install-dxvk"), msg);
        return;
    }

    case ActiveOp::RemoveGamingLayers: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            finishActiveOp(false, QStringLiteral("remove-dxvk"), err, err);
            return;
        }
        const int removedCount = doc.object().value(QStringLiteral("removed_files")).toArray().size();
        const QString msg = QStringLiteral("'%1' profilinden %2 yönetilen DXVK/VKD3D dosyası kaldırıldı.")
                                .arg(ctxProfile).arg(removedCount);
        finishActiveOp(true, QStringLiteral("remove-dxvk"), msg);
        return;
    }

    case ActiveOp::RemoveProfile: {
        if (!normalZero) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            finishActiveOp(false, QStringLiteral("remove"), err, err);
            return;
        }
        const QString msg = QStringLiteral("'%1' profili kaldırıldı.").arg(ctxProfile);
        finishActiveOp(true, QStringLiteral("remove"), msg);
        refresh();
        return;
    }

    case ActiveOp::DryRun: {
        if (!normalZero || !parseDryRunJson(stdoutBytes, &parseErr)) {
            m_busy = false;
            m_lastError = parseErr.isEmpty() ? extractErrorText(stderrBytes, stdoutBytes, exitCode) : parseErr;
            m_statusMessage = m_lastError;
            m_lastDryRunPlan.clear();
            emit stateChanged();
            emit dryRunCompleted(false, {});
            return;
        }
        m_busy = false;
        m_lastError.clear();
        m_statusMessage = QStringLiteral("Önizleme hazır: motor=%1, sandbox=%2")
                              .arg(m_lastDryRunPlan.value(QStringLiteral("effectiveRenderer")).toString(),
                                   m_lastDryRunPlan.value(QStringLiteral("sandboxEnabled")).toBool()
                                       ? QStringLiteral("aktif")
                                       : QStringLiteral("kapalı"));
        emit stateChanged();
        emit dryRunCompleted(true, m_lastDryRunPlan);
        return;
    }

    case ActiveOp::RuntimeStatus: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            finishActiveOp(false, QStringLiteral("runtime-status"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_runtimeActiveProfile = obj.value(QStringLiteral("profile")).toString(ctxProfile);
        const QJsonObject wt = obj.value(QStringLiteral("winetricks")).toObject();
        m_winetricksAvailable = wt.value(QStringLiteral("available")).toBool(false);
        m_winetricksVersion = wt.value(QStringLiteral("version")).toString();
        m_runtimeComponents = obj.value(QStringLiteral("components")).toArray().toVariantList();
        const QJsonObject lastOp = obj.value(QStringLiteral("last_operation")).toObject();
        if (!lastOp.isEmpty()) {
            const QString errTxt = lastOp.value(QStringLiteral("error")).toString();
            const QString compId = lastOp.value(QStringLiteral("component_id")).toString();
            const bool okOp = lastOp.value(QStringLiteral("success")).toBool(false);
            m_runtimeLastLog = okOp
                ? QStringLiteral("Son işlem: '%1' başarıyla kuruldu.").arg(compId)
                : QStringLiteral("Son işlem hatası (%1): %2").arg(compId, errTxt);
        }
        finishActiveOp(true, QStringLiteral("runtime-status"),
                       QStringLiteral("'%1' profili için runtime durumu yüklendi.").arg(m_runtimeActiveProfile));
        return;
    }

    case ActiveOp::RuntimePlan: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_pendingRuntimePlan.clear();
            finishActiveOp(false, QStringLiteral("runtime-plan"), err, err);
            return;
        }
        m_pendingRuntimePlan = doc.object().toVariantMap();
        const bool supported = m_pendingRuntimePlan.value(QStringLiteral("supported")).toBool();
        const QString reason = m_pendingRuntimePlan.value(QStringLiteral("reason")).toString();
        finishActiveOp(supported, QStringLiteral("runtime-plan"),
                       supported ? QStringLiteral("Runtime kurulum planı hazır.") : reason,
                       supported ? QString() : reason);
        return;
    }

    case ActiveOp::RuntimeInstall: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_runtimeLastLog = err;
            finishActiveOp(false, QStringLiteral("runtime-install"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        const QJsonObject opObj = obj.value(QStringLiteral("operation")).toObject();
        const QJsonObject statusObj = obj.value(QStringLiteral("status")).toObject();
        if (!statusObj.isEmpty()) {
            m_runtimeComponents = statusObj.value(QStringLiteral("components")).toArray().toVariantList();
        }
        const bool okOp = opObj.value(QStringLiteral("success")).toBool(false);
        const QString compId = opObj.value(QStringLiteral("component_id")).toString();
        const bool auditOk = opObj.value(QStringLiteral("post_audit_passed")).toBool(false);
        const QString errTxt = opObj.value(QStringLiteral("error")).toString();
        const QString stderrTail = opObj.value(QStringLiteral("stderr_tail")).toString();
        if (okOp) {
            m_runtimeLastLog = QStringLiteral("'%1' başarıyla kuruldu. Prefix bütünlük denetimi: %2")
                                   .arg(compId, auditOk ? QStringLiteral("GEÇTİ") : QStringLiteral("UYARI"));
            finishActiveOp(true, QStringLiteral("runtime-install"), m_runtimeLastLog);
        } else {
            m_runtimeLastLog = QStringLiteral("'%1' kurulumu başarısız: %2\nPrefix bütünlük denetimi: %3 (otomatik geri alma yapılmadı)%4")
                                   .arg(compId,
                                        errTxt,
                                        auditOk ? QStringLiteral("GEÇTİ") : QStringLiteral("BOZULMA/UYARI"),
                                        stderrTail.isEmpty() ? QString() : QStringLiteral("\n") + stderrTail.left(400));
            finishActiveOp(false, QStringLiteral("runtime-install"), m_runtimeLastLog, errTxt);
        }
        return;
    }

    case ActiveOp::AppsList: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_appsLastLog = err;
            finishActiveOp(false, QStringLiteral("apps-list"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_appsActiveProfile = obj.value(QStringLiteral("profile")).toString(ctxProfile);
        m_installedApps = obj.value(QStringLiteral("apps")).toArray().toVariantList();
        m_appsLastLog = QStringLiteral("'%1' profilinde %2 Windows uygulaması bulundu.")
                            .arg(m_appsActiveProfile)
                            .arg(m_installedApps.size());
        finishActiveOp(true, QStringLiteral("apps-list"), m_appsLastLog);
        return;
    }

    case ActiveOp::AppLaunch: {
        if (!normalZero) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_appsLastLog = QStringLiteral("Uygulama başlatılamadı: %1").arg(err);
            finishActiveOp(false, QStringLiteral("app-launch"), m_appsLastLog, err);
            return;
        }
        m_appsLastLog = QStringLiteral("Uygulama '%1' profilinde başlatıldı.").arg(ctxProfile);
        finishActiveOp(true, QStringLiteral("app-launch"), m_appsLastLog);
        return;
    }

    case ActiveOp::AppUninstall: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_appsLastLog = err;
            finishActiveOp(false, QStringLiteral("app-uninstall"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        const QJsonObject invObj = obj.value(QStringLiteral("inventory")).toObject();
        if (!invObj.isEmpty()) {
            m_installedApps = invObj.value(QStringLiteral("apps")).toArray().toVariantList();
        }
        const bool okOp = obj.value(QStringLiteral("success")).toBool(false);
        const bool stillPresent = obj.value(QStringLiteral("still_present")).toBool(true);
        const QString appName = obj.value(QStringLiteral("app_name")).toString();
        const QString stderrTail = obj.value(QStringLiteral("stderr_tail")).toString();
        if (okOp) {
            m_appsLastLog = QStringLiteral("'%1' başarıyla kaldırıldı ve envanter güncellendi.").arg(appName);
            finishActiveOp(true, QStringLiteral("app-uninstall"), m_appsLastLog);
        } else {
            m_appsLastLog = QStringLiteral("'%1' kaldırma işlemi tamamlanamadı (envanterde hâlâ mevcut: %2).%3")
                                .arg(appName,
                                     stillPresent ? QStringLiteral("evet") : QStringLiteral("hayır"),
                                     stderrTail.isEmpty() ? QString() : QStringLiteral("\n") + stderrTail.left(300));
            finishActiveOp(false, QStringLiteral("app-uninstall"), m_appsLastLog, m_appsLastLog);
        }
        return;
    }

    case ActiveOp::TweaksStatus:
    case ActiveOp::TweaksApply: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_tweaksLastLog = err;
            finishActiveOp(false, QStringLiteral("tweaks"), err, err);
            return;
        }
        const QJsonObject rootObj = doc.object();
        const QJsonObject tw = (op == ActiveOp::TweaksApply && rootObj.contains(QStringLiteral("tweaks")))
            ? rootObj.value(QStringLiteral("tweaks")).toObject()
            : rootObj;
        m_tweaksActiveProfile = tw.value(QStringLiteral("profile")).toString(ctxProfile);
        m_tweaksWinVersion = tw.value(QStringLiteral("windows_version")).toString(QStringLiteral("win10"));
        m_tweaksDpi = tw.value(QStringLiteral("dpi")).toInt(96);
        m_tweaksDllOverrides = tw.value(QStringLiteral("dll_overrides")).toArray().toVariantList();
        const QString warn = rootObj.value(QStringLiteral("warning")).toString();
        m_tweaksLastLog = (op == ActiveOp::TweaksApply)
            ? QStringLiteral("Ayarlar '%1' profiline uygulandı (Sürüm: %2, DPI: %3).%4")
                  .arg(m_tweaksActiveProfile, m_tweaksWinVersion)
                  .arg(m_tweaksDpi)
                  .arg(warn.isEmpty() ? QString() : QStringLiteral("\n") + warn)
            : QStringLiteral("'%1' profili ince ayarları yüklendi (Sürüm: %2, DPI: %3, Override: %4).")
                  .arg(m_tweaksActiveProfile, m_tweaksWinVersion)
                  .arg(m_tweaksDpi)
                  .arg(m_tweaksDllOverrides.size());
        finishActiveOp(true, QStringLiteral("tweaks"), m_tweaksLastLog);
        return;
    }

    case ActiveOp::SteamStatus: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_steamLastLog = err;
            finishActiveOp(false, QStringLiteral("steam-status"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        const QJsonObject st = obj.value(QStringLiteral("steam")).toObject();
        m_steamInstalled = st.value(QStringLiteral("installed")).toBool(false);
        m_steamStatusMessage = st.value(QStringLiteral("status_message")).toString();
        m_steamLibraries = st.value(QStringLiteral("libraries")).toArray().toVariantList();
        m_protonVersions = obj.value(QStringLiteral("proton_versions")).toArray().toVariantList();
        m_steamGames = obj.value(QStringLiteral("games")).toArray().toVariantList();
        m_steamRealGames = obj.value(QStringLiteral("real_games")).toArray().toVariantList();
        m_steamCompatibilityTools = obj.value(QStringLiteral("compatibility_tools")).toArray().toVariantList();
        m_steamRuntimeComponents = obj.value(QStringLiteral("runtime_components")).toArray().toVariantList();
        const QJsonObject mapObj = obj.value(QStringLiteral("compat_tool_mapping")).toObject();
        m_compatToolMappings = mapObj.value(QStringLiteral("mappings")).toArray().toVariantList();
        m_compatDefaultTool = mapObj.value(QStringLiteral("default_tool")).toObject().toVariantMap();
        m_steamLastLog = QStringLiteral("%1 · Proton: %2 · Oyun: %3 · Araç: %4 · Runtime: %5")
                             .arg(m_steamStatusMessage)
                             .arg(m_protonVersions.size())
                             .arg(m_steamRealGames.size())
                             .arg(m_steamCompatibilityTools.size())
                             .arg(m_steamRuntimeComponents.size());
        finishActiveOp(true, QStringLiteral("steam-status"), m_steamLastLog);
        return;
    }

    case ActiveOp::InstallPlan: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_installLastLog = err;
            finishActiveOp(false, QStringLiteral("install-plan"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_pendingInstallPlan = obj.toVariantMap();
        const QJsonObject inst = obj.value(QStringLiteral("installer")).toObject();
        m_installLastLog = QStringLiteral("Kurulum Planı Hazır: %1 (%2) → Prefix: %3 (%4) · Vulkan 1.3: %5")
                               .arg(inst.value(QStringLiteral("name")).toString(),
                                    inst.value(QStringLiteral("kind")).toString().toUpper(),
                                    obj.value(QStringLiteral("profile")).toString(),
                                    obj.value(QStringLiteral("effective_arch")).toString(),
                                    obj.value(QStringLiteral("vulkan_1_3")).toBool() ? QStringLiteral("Hazır") : QStringLiteral("Sınırlı"));
        finishActiveOp(true, QStringLiteral("install-plan"), m_installLastLog);
        return;
    }

    case ActiveOp::InstallRun: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_installLastLog = err;
            finishActiveOp(false, QStringLiteral("install-run"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_lastInstallResult = obj.toVariantMap();
        const QJsonObject invObj = obj.value(QStringLiteral("inventory")).toObject();
        if (!invObj.isEmpty())
            m_installedApps = invObj.value(QStringLiteral("apps")).toArray().toVariantList();
        const bool okOp = obj.value(QStringLiteral("success")).toBool(false);
        const int newCount = obj.value(QStringLiteral("new_apps")).toArray().size();
        const QString errTxt = obj.value(QStringLiteral("error")).toString();
        const QString logPath = obj.value(QStringLiteral("log_path")).toString();
        m_installLastLog = okOp
            ? QStringLiteral("Kurulum tamamlandı (%1 yeni uygulama tespit edildi).").arg(newCount)
            : QStringLiteral("Kurulum başarısız: %1 (otomatik geri alma yapılmadı)%2.")
                  .arg(errTxt, logPath.isEmpty() ? QString() : QStringLiteral(" · Log: %1").arg(logPath));
        finishActiveOp(okOp, QStringLiteral("install-run"), m_installLastLog, okOp ? QString() : errTxt);
        return;
    }

    case ActiveOp::ProtonReleases: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_protonLastLog = err;
            finishActiveOp(false, QStringLiteral("proton-releases"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_geProtonReleases = obj.value(QStringLiteral("releases")).toArray().toVariantList();
        m_protonLastLog = QStringLiteral("GE-Proton upstream listesi alındı (%1 sürüm).").arg(m_geProtonReleases.size());
        finishActiveOp(true, QStringLiteral("proton-releases"), m_protonLastLog);
        return;
    }

    case ActiveOp::ProtonInstall: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_protonLastLog = err;
            finishActiveOp(false, QStringLiteral("proton-install"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_protonLastLog = QStringLiteral("GE-Proton kuruldu: %1 (Doğrulama: %2)")
                              .arg(obj.value(QStringLiteral("tag")).toString(),
                                   obj.value(QStringLiteral("checksum_status")).toString());
        finishActiveOp(true, QStringLiteral("proton-install"), m_protonLastLog);
        return;
    }

    case ActiveOp::ProtonRemove: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_protonLastLog = err;
            finishActiveOp(false, QStringLiteral("proton-remove"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        m_protonLastLog = QStringLiteral("GE-Proton kaldırıldı: %1")
                              .arg(obj.value(QStringLiteral("removed")).toString());
        finishActiveOp(true, QStringLiteral("proton-remove"), m_protonLastLog);
        return;
    }

    case ActiveOp::SteamLaunchPlan: {
        QJsonParseError jerr;
        const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
        if (!normalZero || jerr.error != QJsonParseError::NoError || !doc.isObject()) {
            const QString err = extractErrorText(stderrBytes, stdoutBytes, exitCode);
            m_steamLastLog = err;
            finishActiveOp(false, QStringLiteral("steam-launch-plan"), err, err);
            return;
        }
        const QJsonObject obj = doc.object();
        const QString gname = obj.value(QStringLiteral("game_name")).toString();
        const QJsonArray cmdArr = obj.value(QStringLiteral("command")).toArray();
        QStringList cmdParts;
        for (const QJsonValue &v : cmdArr)
            cmdParts.append(v.toString());
        m_steamLastLog = QStringLiteral("Dry-Run Plan (%1): %2").arg(gname, cmdParts.join(QLatin1Char(' ')));
        finishActiveOp(true, QStringLiteral("steam-launch-plan"), m_steamLastLog);
        return;
    }

    case ActiveOp::None:
        m_busy = false;
        emit stateChanged();
        return;
    }
}

void CompatibilityManager::finishActiveOp(bool ok,
                                          const QString &opName,
                                          const QString &message,
                                          const QString &errorDetail)
{
    m_busy = false;
    m_lastError = ok ? QString() : errorDetail;
    m_statusMessage = message;
    emit stateChanged();
    emit operationFinished(opName, ok, message);
}

void CompatibilityManager::startNextAuditInRefresh()
{
    if (m_pendingAuditProfiles.isEmpty()) {
        m_busy = false;
        m_lastError.clear();
        m_statusMessage = QStringLiteral("Hazır (%1 izole profil)").arg(m_profiles.size());
        emit stateChanged();
        emit refreshFinished(true);
        return;
    }

    const QString nextProfile = m_pendingAuditProfiles.takeFirst();
    startCommand(ActiveOp::RefreshAudit, resolvePrefixCtl(),
                 {QStringLiteral("audit"), nextProfile, QStringLiteral("--json")},
                 m_commandTimeoutMs, nextProfile);
}

bool CompatibilityManager::parseProbeJson(const QByteArray &stdoutBytes, QString *errorOut)
{
    QJsonParseError jerr;
    const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
    if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut)
            *errorOut = QStringLiteral("probe JSON yanıtı geçersiz.");
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonObject wine = root.value(QStringLiteral("wine")).toObject();
    const QJsonObject vulkan = root.value(QStringLiteral("vulkan")).toObject();
    const QJsonObject layers = root.value(QStringLiteral("translation_layers")).toObject();

    m_wineVersion = wine.value(QStringLiteral("version")).toString(QStringLiteral("Bilinmiyor"));
    m_wineMode = wine.value(QStringLiteral("mode")).toString(QStringLiteral("unknown"));

    m_vulkanAvailable = vulkan.value(QStringLiteral("available")).toBool(false);
    m_hardwareVulkan13 = vulkan.value(QStringLiteral("hardware_vulkan_13")).toBool(false);
    m_vulkanReason = vulkan.value(QStringLiteral("reason")).toString();

    m_vulkanGpuName = QStringLiteral("Bilinmiyor");
    m_vulkanApiVersion = QStringLiteral("N/A");
    const QJsonArray devices = vulkan.value(QStringLiteral("devices")).toArray();
    for (const QJsonValue &val : devices) {
        const QJsonObject dev = val.toObject();
        const bool isHw = dev.value(QStringLiteral("is_hardware")).toBool(false);
        if (isHw || m_vulkanGpuName == QStringLiteral("Bilinmiyor")) {
            m_vulkanGpuName = dev.value(QStringLiteral("name")).toString(QStringLiteral("Bilinmiyor"));
            m_vulkanApiVersion = dev.value(QStringLiteral("api_version")).toString(QStringLiteral("N/A"));
            if (isHw)
                break;
        }
    }

    m_dxvkAvailable = layers.value(QStringLiteral("dxvk_available")).toBool(false);
    m_dxvkSource = layers.value(QStringLiteral("dxvk_source")).toString(QStringLiteral("none"));
    m_vkd3dAvailable = layers.value(QStringLiteral("vkd3d_available")).toBool(false);

    const QString bwrap = root.value(QStringLiteral("bwrap")).toString(QStringLiteral("not-installed"));
    m_bwrapPath = bwrap;
    m_bwrapAvailable = (!bwrap.isEmpty() && bwrap != QStringLiteral("not-installed"));

    const QJsonObject gpuCaps = root.value(QStringLiteral("gpu_capabilities")).toObject();
    if (!gpuCaps.isEmpty()) {
        m_gpuTierLabel = gpuCaps.value(QStringLiteral("tier_label")).toString(QStringLiteral("Bilinmiyor"));
        m_gpuLimitations.clear();
        for (const QJsonValue &lim : gpuCaps.value(QStringLiteral("limitations")).toArray()) {
            const QString s = lim.toString().trimmed();
            if (!s.isEmpty())
                m_gpuLimitations.append(s);
        }
    } else {
        m_gpuTierLabel = m_hardwareVulkan13
            ? QStringLiteral("Donanım Vulkan 1.3+ Uygun")
            : QStringLiteral("Eski/Yazılım -> WineD3D");
        m_gpuLimitations.clear();
    }

    const QJsonObject gamingStack = root.value(QStringLiteral("gaming_stack")).toObject();
    const QJsonObject ac = gamingStack.value(QStringLiteral("anticheat_eula")).toObject();
    const QString notice = ac.value(QStringLiteral("notice")).toString().trimmed();
    if (!notice.isEmpty())
        m_anticheatNotice = notice;
    return true;
}

bool CompatibilityManager::parseListJson(const QByteArray &stdoutBytes, QString *errorOut)
{
    QJsonParseError jerr;
    const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
    if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut)
            *errorOut = QStringLiteral("Profil listesi JSON yanıtı geçersiz.");
        return false;
    }

    const QJsonArray arr = doc.object().value(QStringLiteral("profiles")).toArray();
    QVariantList list;
    m_pendingAuditProfiles.clear();

    for (const QJsonValue &val : arr) {
        const QJsonObject obj = val.toObject();
        const QString profile = obj.value(QStringLiteral("profile")).toString();
        if (profile.isEmpty())
            continue;

        QVariantMap item;
        item.insert(QStringLiteral("profile"), profile);
        item.insert(QStringLiteral("template"), obj.value(QStringLiteral("template")).toString(QStringLiteral("unknown")));
        item.insert(QStringLiteral("requestedArch"), obj.value(QStringLiteral("requested_arch")).toString(QStringLiteral("unknown")));
        item.insert(QStringLiteral("effectiveArch"), obj.value(QStringLiteral("effective_arch")).toString(QStringLiteral("unknown")));
        item.insert(QStringLiteral("windowsVersion"), obj.value(QStringLiteral("windows_version")).toString(QStringLiteral("unknown")));
        item.insert(QStringLiteral("renderer"), obj.value(QStringLiteral("renderer")).toString(QStringLiteral("auto")));
        item.insert(QStringLiteral("locale"), obj.value(QStringLiteral("locale")).toString(QStringLiteral("tr_TR.UTF-8")));
        item.insert(QStringLiteral("sandbox"), obj.value(QStringLiteral("sandbox")).toBool(true));
        item.insert(QStringLiteral("wineVersion"), obj.value(QStringLiteral("wine_version")).toString(QStringLiteral("Bilinmiyor")));
        item.insert(QStringLiteral("metadataValid"), obj.value(QStringLiteral("metadata_valid")).toBool(true));
        item.insert(QStringLiteral("auditPassed"), false);
        item.insert(QStringLiteral("zDriveIsolated"), false);
        item.insert(QStringLiteral("homeIsolated"), false);
        item.insert(QStringLiteral("turkishLocaleOk"), false);
        item.insert(QStringLiteral("fontsOk"), false);
        item.insert(QStringLiteral("auditChecks"), QVariantList());

        list.append(item);
        if (isValidProfileName(profile))
            m_pendingAuditProfiles.append(profile);
    }

    m_profiles = list;
    return true;
}

bool CompatibilityManager::applyAuditJson(const QString &profileName,
                                          const QByteArray &stdoutBytes,
                                          QString *errorOut)
{
    QJsonParseError jerr;
    const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
    if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut)
            *errorOut = QStringLiteral("Denetim JSON yanıtı geçersiz.");
        return false;
    }

    const QJsonObject obj = doc.object();
    const bool passed = obj.value(QStringLiteral("passed")).toBool(false);
    const QJsonArray checksArr = obj.value(QStringLiteral("checks")).toArray();

    bool zIso = false;
    bool homeIso = false;
    bool trOk = false;
    bool fontOk = false;
    QVariantList checksList;

    for (const QJsonValue &val : checksArr) {
        const QJsonObject c = val.toObject();
        const QString id = c.value(QStringLiteral("id")).toString();
        const bool ok = c.value(QStringLiteral("passed")).toBool(false);
        const QString detail = c.value(QStringLiteral("detail")).toString();

        if (id == QStringLiteral("z_drive_isolated"))
            zIso = ok;
        else if (id == QStringLiteral("home_folders_isolated"))
            homeIso = ok;
        else if (id == QStringLiteral("turkish_locale_registry"))
            trOk = ok;
        else if (id == QStringLiteral("font_substitutes_registry"))
            fontOk = ok;

        QVariantMap cm;
        cm.insert(QStringLiteral("id"), id);
        cm.insert(QStringLiteral("passed"), ok);
        cm.insert(QStringLiteral("detail"), detail);
        checksList.append(cm);
    }

    for (int i = 0; i < m_profiles.size(); ++i) {
        QVariantMap item = m_profiles[i].toMap();
        if (item.value(QStringLiteral("profile")).toString() == profileName) {
            item.insert(QStringLiteral("auditPassed"), passed);
            item.insert(QStringLiteral("zDriveIsolated"), zIso);
            item.insert(QStringLiteral("homeIsolated"), homeIso);
            item.insert(QStringLiteral("turkishLocaleOk"), trOk);
            item.insert(QStringLiteral("fontsOk"), fontOk);
            item.insert(QStringLiteral("auditChecks"), checksList);
            m_profiles[i] = item;
            break;
        }
    }
    return true;
}

bool CompatibilityManager::parseDryRunJson(const QByteArray &stdoutBytes, QString *errorOut)
{
    QJsonParseError jerr;
    const QJsonDocument doc = QJsonDocument::fromJson(stdoutBytes, &jerr);
    if (jerr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut)
            *errorOut = QStringLiteral("Dry-run JSON yanıtı geçersiz.");
        return false;
    }

    const QJsonObject obj = doc.object();
    const QJsonObject rend = obj.value(QStringLiteral("renderer")).toObject();

    QVariantMap plan;
    plan.insert(QStringLiteral("profile"), obj.value(QStringLiteral("profile")).toString());
    plan.insert(QStringLiteral("targetHostPath"), obj.value(QStringLiteral("target_host_path")).toString());
    plan.insert(QStringLiteral("targetWindowsPath"), obj.value(QStringLiteral("target_windows_path")).toString());
    plan.insert(QStringLiteral("targetKind"), obj.value(QStringLiteral("target_kind")).toString());
    plan.insert(QStringLiteral("effectiveArch"), obj.value(QStringLiteral("effective_arch")).toString());
    plan.insert(QStringLiteral("effectiveRenderer"), rend.value(QStringLiteral("effective")).toString());
    plan.insert(QStringLiteral("fallbackApplied"), rend.value(QStringLiteral("fallback_applied")).toBool(false));
    plan.insert(QStringLiteral("rendererReason"), rend.value(QStringLiteral("reason")).toString());
    plan.insert(QStringLiteral("sandboxEnabled"), obj.value(QStringLiteral("sandbox_enabled")).toBool(false));
    plan.insert(QStringLiteral("sandboxTool"), obj.value(QStringLiteral("sandbox_tool")).toString());
    plan.insert(QStringLiteral("sandboxWarning"), obj.value(QStringLiteral("sandbox_warning")).toString());

    m_lastDryRunPlan = plan;
    return true;
}

void CompatibilityManager::loadRuntimeStatus(const QString &profile)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-status"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-status"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-status"), false, m_lastError);
        return;
    }
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profili için runtime durumu sorgulanıyor...").arg(profile);
    emit stateChanged();
    startCommand(ActiveOp::RuntimeStatus,
                 ctl,
                 {QStringLiteral("runtime-status"), profile, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::previewRuntimeInstall(const QString &profile, const QString &componentId)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-plan"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile) || componentId.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("Geçersiz profil veya runtime bileşeni.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-plan"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-plan"), false, m_lastError);
        return;
    }
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' için kurulum planı hazırlanıyor...").arg(componentId);
    emit stateChanged();
    startCommand(ActiveOp::RuntimePlan,
                 ctl,
                 {QStringLiteral("runtime-plan"), profile, componentId, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::installRuntime(const QString &profile, const QString &componentId)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-install"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile) || componentId.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("Geçersiz profil veya runtime bileşeni.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-install"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("runtime-install"), false, m_lastError);
        return;
    }
    m_busy = true;
    m_lastError.clear();
    m_runtimeLastLog = QStringLiteral("'%1' bileşeni '%2' prefix'ine kuruluyor (bu işlem birkaç dakika sürebilir)...").arg(componentId, profile);
    m_statusMessage = m_runtimeLastLog;
    emit stateChanged();
    startCommand(ActiveOp::RuntimeInstall,
                 ctl,
                 {QStringLiteral("runtime-install"), profile, componentId, QStringLiteral("--json")},
                 900000,
                 profile);
}

void CompatibilityManager::cancelActiveOperation()
{
    if (!m_activeProcess) {
        return;
    }
    m_opTimeoutTimer.stop();
    QProcess *proc = m_activeProcess;
    m_activeProcess = nullptr;
    m_activeOp = ActiveOp::None;
    m_activeContextProfile.clear();
    m_activeTimedOut = false;
    proc->disconnect(this);
    proc->terminate();
    if (!proc->waitForFinished(1500)) {
        proc->kill();
    }
    proc->deleteLater();
    m_busy = false;
    m_runtimeLastLog = QStringLiteral("İşlem kullanıcı tarafından iptal edildi.");
    m_statusMessage = m_runtimeLastLog;
    emit stateChanged();
    emit operationFinished(QStringLiteral("cancel"), false, m_runtimeLastLog);
}

void CompatibilityManager::loadInstalledApps(const QString &profile)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("apps-list"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile)) {
        m_lastError = QStringLiteral("Geçersiz profil adı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("apps-list"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("apps-list"), false, m_lastError);
        return;
    }
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profilindeki Windows uygulamaları taranıyor...").arg(profile);
    emit stateChanged();
    startCommand(ActiveOp::AppsList,
                 ctl,
                 {QStringLiteral("apps-list"), profile, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::launchInstalledApp(const QString &profile, const QString &appId)
{
    m_initialRefreshTimer.stop();
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-launch"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile) || appId.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("Geçersiz profil veya uygulama kimliği.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-launch"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-launch"), false, m_lastError);
        return;
    }
    m_busy = true;
    m_lastError.clear();
    m_appsLastLog = QStringLiteral("Uygulama '%1' profilinde başlatılıyor...").arg(profile);
    m_statusMessage = m_appsLastLog;
    emit stateChanged();
    startCommand(ActiveOp::AppLaunch,
                 ctl,
                 {QStringLiteral("app-launch"), profile, appId, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::uninstallInstalledApp(const QString &profile, const QString &appId, bool userConfirmed)
{
    m_initialRefreshTimer.stop();
    if (!userConfirmed) {
        m_lastError = QStringLiteral("Tekil uygulama kaldırma işlemi için kullanıcı onayı gereklidir.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-uninstall"), false, m_lastError);
        return;
    }
    if (m_busy) {
        m_lastError = QStringLiteral("Başka bir uyumluluk işlemi devam ediyor.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-uninstall"), false, m_lastError);
        return;
    }
    if (!isValidProfileName(profile) || appId.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("Geçersiz profil veya uygulama kimliği.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-uninstall"), false, m_lastError);
        return;
    }
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty()) {
        m_available = false;
        m_lastError = QStringLiteral("zethropol-prefix-ctl bulunamadı.");
        m_statusMessage = m_lastError;
        emit stateChanged();
        emit operationFinished(QStringLiteral("app-uninstall"), false, m_lastError);
        return;
    }
    m_busy = true;
    m_lastError.clear();
    m_appsLastLog = QStringLiteral("Uygulama '%1' profilinden kaldırılıyor...").arg(profile);
    m_statusMessage = m_appsLastLog;
    emit stateChanged();
    startCommand(ActiveOp::AppUninstall,
                 ctl,
                 {QStringLiteral("app-uninstall"), profile, appId, QStringLiteral("--yes"), QStringLiteral("--json")},
                 300000,
                 profile);
}

void CompatibilityManager::loadPrefixTweaks(const QString &profile)
{
    m_initialRefreshTimer.stop();
    if (m_busy || !isValidProfileName(profile))
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("'%1' profili ince ayarları okunuyor...").arg(profile);
    emit stateChanged();
    startCommand(ActiveOp::TweaksStatus,
                 ctl,
                 {QStringLiteral("tweaks-status"), profile, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::setPrefixWindowsVersion(const QString &profile, const QString &version)
{
    m_initialRefreshTimer.stop();
    if (m_busy || !isValidProfileName(profile))
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("Windows sürümü '%1' olarak güncelleniyor...").arg(version);
    emit stateChanged();
    startCommand(ActiveOp::TweaksApply,
                 ctl,
                 {QStringLiteral("set-winver"), profile, version, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::setPrefixDpi(const QString &profile, int dpi)
{
    m_initialRefreshTimer.stop();
    if (m_busy || !isValidProfileName(profile))
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("DPI %1 olarak güncelleniyor...").arg(dpi);
    emit stateChanged();
    startCommand(ActiveOp::TweaksApply,
                 ctl,
                 {QStringLiteral("set-dpi"), profile, QString::number(dpi), QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::setPrefixDllOverride(const QString &profile, const QString &dllName, const QString &mode)
{
    m_initialRefreshTimer.stop();
    if (m_busy || !isValidProfileName(profile) || dllName.trimmed().isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("DLL override uygulanıyor: %1=%2").arg(dllName, mode);
    emit stateChanged();
    startCommand(ActiveOp::TweaksApply,
                 ctl,
                 {QStringLiteral("set-dll-override"), profile, dllName.trimmed(), mode, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::removePrefixDllOverride(const QString &profile, const QString &dllName)
{
    m_initialRefreshTimer.stop();
    if (m_busy || !isValidProfileName(profile) || dllName.trimmed().isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("DLL override kaldırılıyor: %1").arg(dllName);
    emit stateChanged();
    startCommand(ActiveOp::TweaksApply,
                 ctl,
                 {QStringLiteral("remove-dll-override"), profile, dllName.trimmed(), QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::loadSteamStatus()
{
    m_initialRefreshTimer.stop();
    if (m_busy)
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("Steam / Proton durumu taranıyor...");
    emit stateChanged();
    startCommand(ActiveOp::SteamStatus,
                 ctl,
                 {QStringLiteral("steam-status"), QStringLiteral("--json")},
                 m_commandTimeoutMs);
}

void CompatibilityManager::previewSteamLaunch(const QString &appId, const QString &protonName)
{
    m_initialRefreshTimer.stop();
    if (m_busy || appId.trimmed().isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("Steam AppID %1 için başlatma planı hazırlanıyor...").arg(appId);
    emit stateChanged();
    QStringList args = {QStringLiteral("steam-launch-plan"), appId.trimmed(), QStringLiteral("--json")};
    if (!protonName.trimmed().isEmpty()) {
        args.append(QStringLiteral("--proton"));
        args.append(protonName.trimmed());
    }
    startCommand(ActiveOp::SteamLaunchPlan, ctl, args, m_commandTimeoutMs);
}

void CompatibilityManager::previewInstallWizard(const QString &filePath, const QString &profile)
{
    m_initialRefreshTimer.stop();
    if (m_busy || !isValidProfileName(profile) || filePath.trimmed().isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("Kurulum öncesi uyumluluk analizi hazırlanıyor...");
    emit stateChanged();
    startCommand(ActiveOp::InstallPlan,
                 ctl,
                 {QStringLiteral("install-plan"), normalizeTargetPath(filePath), profile, QStringLiteral("--json")},
                 m_commandTimeoutMs,
                 profile);
}

void CompatibilityManager::runInstallWizard(const QString &filePath, const QString &profile, bool userConfirmed)
{
    m_initialRefreshTimer.stop();
    if (!userConfirmed || m_busy || !isValidProfileName(profile) || filePath.trimmed().isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_installLastLog = QStringLiteral("Kurulum '%1' prefix'inde başlatılıyor...").arg(profile);
    m_statusMessage = m_installLastLog;
    emit stateChanged();
    startCommand(ActiveOp::InstallRun,
                 ctl,
                 {QStringLiteral("install-run"), normalizeTargetPath(filePath), profile, QStringLiteral("--yes"), QStringLiteral("--json")},
                 900000,
                 profile);
}

void CompatibilityManager::loadGeProtonReleases()
{
    m_initialRefreshTimer.stop();
    if (m_busy)
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_statusMessage = QStringLiteral("GE-Proton sürümleri GitHub üzerinden alınıyor...");
    emit stateChanged();
    startCommand(ActiveOp::ProtonReleases,
                 ctl,
                 {QStringLiteral("proton-releases"), QStringLiteral("--limit"), QStringLiteral("10"), QStringLiteral("--json")},
                 30000);
}

void CompatibilityManager::installGeProton(const QString &tag, bool userConfirmed)
{
    m_initialRefreshTimer.stop();
    const QString cleanTag = tag.trimmed();
    if (!userConfirmed || m_busy || cleanTag.isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_protonLastLog = QStringLiteral("GE-Proton indiriliyor ve doğrulanıyor: %1...").arg(cleanTag);
    m_statusMessage = m_protonLastLog;
    emit stateChanged();
    startCommand(ActiveOp::ProtonInstall,
                 ctl,
                 {QStringLiteral("proton-install"), cleanTag, QStringLiteral("--yes"), QStringLiteral("--json")},
                 600000);
}

void CompatibilityManager::removeGeProton(const QString &name, bool userConfirmed)
{
    m_initialRefreshTimer.stop();
    const QString cleanName = name.trimmed();
    if (!userConfirmed || m_busy || cleanName.isEmpty())
        return;
    const QString ctl = resolvePrefixCtl();
    if (ctl.isEmpty())
        return;
    m_busy = true;
    m_lastError.clear();
    m_protonLastLog = QStringLiteral("GE-Proton kaldırılıyor: %1...").arg(cleanName);
    m_statusMessage = m_protonLastLog;
    emit stateChanged();
    startCommand(ActiveOp::ProtonRemove,
                 ctl,
                 {QStringLiteral("proton-remove"), cleanName, QStringLiteral("--yes"), QStringLiteral("--json")},
                 m_commandTimeoutMs);
}
