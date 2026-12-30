#pragma once

#include <QString>
#include <QVariantMap>

namespace zethropol::devicecenter {

enum class AgentVersionComparison {
    UpdateAvailable,
    UpToDate,
    DowngradeBlocked,
    InvalidVersion
};

struct AgentApkVerificationResult {
    bool valid = false;
    QString canonicalPath;
    QString fileName;
    qint64 fileSizeBytes = -1;
    QString sha256Hex;
    bool sha256MatchedExpected = false;
    AgentVersionComparison versionComparison = AgentVersionComparison::InvalidVersion;
    bool rollbackSafe = true;
    QString errorMessage;

    QVariantMap toVariantMap() const;
};

/**
 * Stage 13 (Android Agent) / Stage 14 (Device Center) —
 * APK Distribution, SHA-256 Integrity Verification, Version Gate, and Rollback Safety.
 */
class AgentApkDistributionManager {
public:
    static AgentVersionComparison compareVersionCodes(int installedVersionCode,
                                                      int candidateVersionCode) noexcept;

    static QString versionComparisonToString(AgentVersionComparison cmp);

    static AgentApkVerificationResult inspectAndVerifyReleaseApk(
        const QString &apkPath,
        const QString &expectedSha256Hex = QString(),
        int installedVersionCode = 0,
        int candidateVersionCode = 0);

    static bool verifyRollbackPreservesPriorVersion(int priorWorkingVersionCode,
                                                    int failedAttemptVersionCode,
                                                    int activeVersionAfterFailure) noexcept;
};

} // namespace zethropol::devicecenter
