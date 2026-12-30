#include "apps/AgentApkDistributionManager.h"

#include "apps/AppManager.h"

#include <QCryptographicHash>
#include <QFile>
#include <QRegularExpression>

namespace zethropol::devicecenter {

QVariantMap AgentApkVerificationResult::toVariantMap() const
{
    return QVariantMap{
        {QStringLiteral("valid"), valid},
        {QStringLiteral("canonicalPath"), canonicalPath},
        {QStringLiteral("fileName"), fileName},
        {QStringLiteral("fileSizeBytes"), fileSizeBytes},
        {QStringLiteral("sha256Hex"), sha256Hex},
        {QStringLiteral("sha256MatchedExpected"), sha256MatchedExpected},
        {QStringLiteral("versionComparison"), AgentApkDistributionManager::versionComparisonToString(versionComparison)},
        {QStringLiteral("rollbackSafe"), rollbackSafe},
        {QStringLiteral("errorMessage"), errorMessage}
    };
}

AgentVersionComparison AgentApkDistributionManager::compareVersionCodes(int installedVersionCode,
                                                                        int candidateVersionCode) noexcept
{
    if (candidateVersionCode <= 0 || installedVersionCode < 0) {
        return AgentVersionComparison::InvalidVersion;
    }
    if (candidateVersionCode > installedVersionCode) {
        return AgentVersionComparison::UpdateAvailable;
    }
    if (candidateVersionCode == installedVersionCode) {
        return AgentVersionComparison::UpToDate;
    }
    return AgentVersionComparison::DowngradeBlocked;
}

QString AgentApkDistributionManager::versionComparisonToString(AgentVersionComparison cmp)
{
    switch (cmp) {
    case AgentVersionComparison::UpdateAvailable: return QStringLiteral("update_available");
    case AgentVersionComparison::UpToDate: return QStringLiteral("up_to_date");
    case AgentVersionComparison::DowngradeBlocked: return QStringLiteral("downgrade_blocked");
    case AgentVersionComparison::InvalidVersion: return QStringLiteral("invalid_version");
    }
    return QStringLiteral("invalid_version");
}

AgentApkVerificationResult AgentApkDistributionManager::inspectAndVerifyReleaseApk(
    const QString &apkPath,
    const QString &expectedSha256Hex,
    int installedVersionCode,
    int candidateVersionCode)
{
    AgentApkVerificationResult out;

    const ApkInspectionResult base = AppManager::inspectApkFile(apkPath);
    if (!base.valid) {
        out.errorMessage = base.errorMessage;
        return out;
    }

    QFile f(base.canonicalPath);
    if (!f.open(QIODevice::ReadOnly)) {
        out.errorMessage = QStringLiteral("APK dosyası SHA-256 doğrulaması için açılamadı.");
        return out;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) {
        out.errorMessage = QStringLiteral("APK SHA-256 özeti hesaplanamadı.");
        return out;
    }
    const QString actualSha = QString::fromLatin1(hash.result().toHex());

    out.canonicalPath = base.canonicalPath;
    out.fileName = base.fileName;
    out.fileSizeBytes = base.fileSizeBytes;
    out.sha256Hex = actualSha;

    const QString trimmedExpected = expectedSha256Hex.trimmed().toLower();
    if (!trimmedExpected.isEmpty()) {
        static const QRegularExpression kHex64(QStringLiteral("^[0-9a-f]{64}$"));
        if (!kHex64.match(trimmedExpected).hasMatch()) {
            out.errorMessage = QStringLiteral("Beklenen SHA-256 biçimi geçersiz (64 hex karakter beklenir).");
            return out;
        }
        if (actualSha != trimmedExpected) {
            out.errorMessage = QStringLiteral("APK SHA-256 bütünlük doğrulaması uyuşmuyor.");
            return out;
        }
        out.sha256MatchedExpected = true;
    }

    if (candidateVersionCode > 0) {
        out.versionComparison = compareVersionCodes(installedVersionCode, candidateVersionCode);
        if (out.versionComparison == AgentVersionComparison::DowngradeBlocked) {
            out.rollbackSafe = false;
            out.errorMessage = QStringLiteral("Sürüm düşürme (downgrade) engellendi: kurulu=%1, aday=%2.")
                                   .arg(installedVersionCode)
                                   .arg(candidateVersionCode);
            return out;
        }
    }

    out.valid = true;
    return out;
}

bool AgentApkDistributionManager::verifyRollbackPreservesPriorVersion(int priorWorkingVersionCode,
                                                                      int failedAttemptVersionCode,
                                                                      int activeVersionAfterFailure) noexcept
{
    return priorWorkingVersionCode > 0
        && failedAttemptVersionCode > priorWorkingVersionCode
        && activeVersionAfterFailure == priorWorkingVersionCode;
}

} // namespace zethropol::devicecenter
