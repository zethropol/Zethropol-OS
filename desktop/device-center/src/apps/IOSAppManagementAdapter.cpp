#include "apps/IOSAppManagementAdapter.h"

#include "transfer/TransferManager.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace zethropol::devicecenter {

IOSAppManagementAdapter::IOSAppManagementAdapter(IProcessRunner *runner, QObject *parent)
    : IAppManagementAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

bool IOSAppManagementAdapter::isValidBundleId(const QString &bundleId)
{
    static const QRegularExpression re(QStringLiteral(R"(^[A-Za-z0-9][A-Za-z0-9\-]*(\.[A-Za-z0-9\-]+)+$)"));
    return re.match(bundleId.trimmed()).hasMatch();
}

ApkInspectionResult IOSAppManagementAdapter::inspectIpaFile(const QString &ipaPath)
{
    ApkInspectionResult res;
    res.signatureStatus = QStringLiteral("Doğrulanmadı (Apple kod imzası cihaz tarafından doğrulanır)");
    res.compatibilityStatus = QStringLiteral("Bilinmiyor (iOS sürüm/imza uyumluluğu doğrulanmadı)");

    const DeviceError pathErr = TransferManager::validateSafePath(ipaPath, false);
    if (!pathErr.isOk()) {
        res.errorMessage = pathErr.message;
        return res;
    }
    const QFileInfo fi(ipaPath.trimmed());
    if (fi.isSymLink()) {
        res.errorMessage = QStringLiteral("Sembolik bağlantı IPA olarak kurulamaz.");
        return res;
    }
    if (!fi.exists() || !fi.isFile() || !fi.isReadable()) {
        res.errorMessage = QStringLiteral("IPA dosyası bulunamadı veya okunamıyor.");
        return res;
    }
    if (!fi.fileName().endsWith(QStringLiteral(".ipa"), Qt::CaseInsensitive)) {
        res.errorMessage = QStringLiteral("Dosya uzantısı .ipa değil.");
        return res;
    }
    QFile f(fi.canonicalFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("IPA dosyası açılamadı.");
        return res;
    }
    const QByteArray magic = f.read(4);
    f.close();
    if (magic.size() != 4 || magic[0] != 'P' || magic[1] != 'K' || magic[2] != 0x03 || magic[3] != 0x04) {
        res.errorMessage = QStringLiteral("IPA dosyası bozuk (geçerli ZIP başlığı yok).");
        return res;
    }

    res.valid = true;
    res.canonicalPath = fi.canonicalFilePath();
    res.fileName = fi.fileName();
    res.fileSizeBytes = fi.size();
    res.hasValidZipMagic = true;
    return res;
}

QList<AppInfo> IOSAppManagementAdapter::parseIdeviceInstallerListOutput(const QString &deviceId,
                                                                        const QString &stdoutText,
                                                                        bool *parseOkOut)
{
    // Format from `ideviceinstaller -u <udid> -l -o list_all`:
    //   CFBundleIdentifier, CFBundleVersion, CFBundleDisplayName
    //   com.apple.mobilesafari, "604.1", "Safari"
    //   com.example.notes, "1.2.0", "Notes"
    if (parseOkOut) *parseOkOut = false;
    const QString trimmed = stdoutText.trimmed();
    if (trimmed.isEmpty()) {
        if (parseOkOut) *parseOkOut = true;
        return {};
    }
    // Reject obvious corrupt XML/plist error output
    if (trimmed.startsWith(QLatin1Char('<')) && !trimmed.contains(QStringLiteral("</plist>"))) {
        return {};
    }

    QList<AppInfo> out;
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QStringList lines = trimmed.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    bool sawValidLine = false;
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QStringLiteral("CFBundleIdentifier"))) {
            sawValidLine = true;
            continue;
        }
        const QStringList cols = line.split(QLatin1Char(','));
        if (cols.size() < 2) {
            continue;
        }
        const QString bundleId = cols[0].trimmed().remove(QLatin1Char('"'));
        if (!isValidBundleId(bundleId)) {
            continue;
        }
        sawValidLine = true;
        AppInfo info;
        info.deviceId = deviceId;
        info.packageName = bundleId;
        info.versionName = cols[1].trimmed().remove(QLatin1Char('"'));
        info.displayName = cols.size() >= 3 ? cols[2].trimmed().remove(QLatin1Char('"')) : bundleId;
        if (info.displayName.isEmpty()) {
            info.displayName = bundleId;
        }
        // Do NOT assume com.apple.* prefix alone proves a system app without explicit metadata.
        info.isSystemApp = false;
        info.category = AppCategory::Unknown;
        info.source = QStringLiteral("libimobiledevice");
        info.updatedAtUtc = now;
        out.append(info);
    }
    if (parseOkOut) *parseOkOut = sawValidLine;
    return out;
}

void IOSAppManagementAdapter::cancel()
{
    if (m_runner) m_runner->cancel();
}

void IOSAppManagementAdapter::listApps(const QString &deviceId,
                                       const QString &udid,
                                       ListCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("ideviceinstaller"));
    if (bin.isEmpty()) {
        if (callback) {
            callback({false, true, {},
                      QStringLiteral("iOS uygulama listeleme için 'ideviceinstaller' aracı sistemde bulunamadı (libimobiledevice / ideviceinstaller gerekli).")});
        }
        return;
    }
    const QStringList args = {QStringLiteral("-u"), udid, QStringLiteral("-l"),
                              QStringLiteral("-o"), QStringLiteral("list_all")};
    m_runner->runAsync(bin, args, 20000, [deviceId, callback](const ProcessRunResult &pr) {
        if (!callback) return;
        if (!pr.started || pr.timedOut || pr.cancelled || pr.exitCode != 0) {
            callback({false, false, {},
                      pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed()});
            return;
        }
        bool ok = false;
        const auto apps = parseIdeviceInstallerListOutput(deviceId, pr.stdOut, &ok);
        if (!ok) {
            callback({false, false, {}, QStringLiteral("iOS uygulama listesi çıktısı bozuk veya ayrıştırılamadı.")});
            return;
        }
        callback({true, false, apps, {}});
    });
}

void IOSAppManagementAdapter::launchApp(const QString &deviceId,
                                        const QString &,
                                        const QString &bundleId,
                                        OpCallback callback)
{
    if (callback) {
        callback({deviceId, bundleId, QStringLiteral("launch"), false,
                  QStringLiteral("iOS üzerinde uzaktan uygulama başlatma Apple güvenlik kısıtlamaları nedeniyle desteklenmiyor.")});
    }
}

void IOSAppManagementAdapter::openAppInfo(const QString &deviceId,
                                          const QString &,
                                          const QString &bundleId,
                                          OpCallback callback)
{
    if (callback) {
        callback({deviceId, bundleId, QStringLiteral("app_info"), false,
                  QStringLiteral("iOS üzerinde uygulama ayarları ekranını uzaktan açma desteklenmiyor.")});
    }
}

void IOSAppManagementAdapter::uninstallApp(const QString &deviceId,
                                           const QString &udid,
                                           const QString &bundleId,
                                           OpCallback callback)
{
    if (!isValidBundleId(bundleId)) {
        if (callback) callback({deviceId, bundleId, QStringLiteral("uninstall"), false, QStringLiteral("Geçersiz iOS paket kimliği.")});
        return;
    }
    const QString bin = m_runner->findExecutable(QStringLiteral("ideviceinstaller"));
    if (bin.isEmpty()) {
        if (callback) callback({deviceId, bundleId, QStringLiteral("uninstall"), false, QStringLiteral("ideviceinstaller sistemde bulunamadı.")});
        return;
    }
    m_runner->runAsync(bin, {QStringLiteral("-u"), udid, QStringLiteral("-U"), bundleId}, 30000,
                       [deviceId, bundleId, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           const bool ok = pr.started && !pr.timedOut && !pr.cancelled && pr.exitCode == 0;
                           callback({deviceId, bundleId, QStringLiteral("uninstall"), ok,
                                     ok ? QString() : (pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed())});
                       });
}

void IOSAppManagementAdapter::disableApp(const QString &deviceId,
                                         const QString &,
                                         const QString &bundleId,
                                         OpCallback callback)
{
    if (callback) {
        callback({deviceId, bundleId, QStringLiteral("disable"), false,
                  QStringLiteral("iOS üzerinde uygulama devre dışı bırakma desteklenmiyor.")});
    }
}

void IOSAppManagementAdapter::installApk(const QString &deviceId,
                                         const QString &udid,
                                         const QString &canonicalIpaPath,
                                         OpCallback callback)
{
    const ApkInspectionResult ipa = inspectIpaFile(canonicalIpaPath);
    if (!ipa.valid) {
        if (callback) callback({deviceId, canonicalIpaPath, QStringLiteral("install_ipa"), false, ipa.errorMessage});
        return;
    }
    const QString bin = m_runner->findExecutable(QStringLiteral("ideviceinstaller"));
    if (bin.isEmpty()) {
        if (callback) callback({deviceId, canonicalIpaPath, QStringLiteral("install_ipa"), false, QStringLiteral("ideviceinstaller sistemde bulunamadı.")});
        return;
    }
    m_runner->runAsync(bin, {QStringLiteral("-u"), udid, QStringLiteral("-i"), ipa.canonicalPath}, 120000,
                       [deviceId, canonicalIpaPath, callback](const ProcessRunResult &pr) {
                           if (!callback) return;
                           const bool ok = pr.started && !pr.timedOut && !pr.cancelled && pr.exitCode == 0;
                           callback({deviceId, canonicalIpaPath, QStringLiteral("install_ipa"), ok,
                                     ok ? QString() : (pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed())});
                       });
}

} // namespace zethropol::devicecenter
