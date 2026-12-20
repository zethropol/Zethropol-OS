#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class CompatibilityManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool launching READ launching NOTIFY stateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY stateChanged)

    Q_PROPERTY(QString wineVersion READ wineVersion NOTIFY stateChanged)
    Q_PROPERTY(QString wineMode READ wineMode NOTIFY stateChanged)
    Q_PROPERTY(bool vulkanAvailable READ vulkanAvailable NOTIFY stateChanged)
    Q_PROPERTY(bool hardwareVulkan13 READ hardwareVulkan13 NOTIFY stateChanged)
    Q_PROPERTY(QString vulkanGpuName READ vulkanGpuName NOTIFY stateChanged)
    Q_PROPERTY(QString vulkanApiVersion READ vulkanApiVersion NOTIFY stateChanged)
    Q_PROPERTY(QString vulkanReason READ vulkanReason NOTIFY stateChanged)
    Q_PROPERTY(bool dxvkAvailable READ dxvkAvailable NOTIFY stateChanged)
    Q_PROPERTY(QString dxvkSource READ dxvkSource NOTIFY stateChanged)
    Q_PROPERTY(bool vkd3dAvailable READ vkd3dAvailable NOTIFY stateChanged)
    Q_PROPERTY(bool bwrapAvailable READ bwrapAvailable NOTIFY stateChanged)
    Q_PROPERTY(QString bwrapPath READ bwrapPath NOTIFY stateChanged)
    Q_PROPERTY(QString gpuTierLabel READ gpuTierLabel NOTIFY stateChanged)
    Q_PROPERTY(QStringList gpuLimitations READ gpuLimitations NOTIFY stateChanged)
    Q_PROPERTY(QString anticheatNotice READ anticheatNotice NOTIFY stateChanged)

    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY stateChanged)
    Q_PROPERTY(int profileCount READ profileCount NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap lastDryRunPlan READ lastDryRunPlan NOTIFY stateChanged)
    Q_PROPERTY(QVariantList runtimeComponents READ runtimeComponents NOTIFY stateChanged)
    Q_PROPERTY(QString runtimeActiveProfile READ runtimeActiveProfile NOTIFY stateChanged)
    Q_PROPERTY(bool winetricksAvailable READ winetricksAvailable NOTIFY stateChanged)
    Q_PROPERTY(QString winetricksVersion READ winetricksVersion NOTIFY stateChanged)
    Q_PROPERTY(QString runtimeLastLog READ runtimeLastLog NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap pendingRuntimePlan READ pendingRuntimePlan NOTIFY stateChanged)
    Q_PROPERTY(QVariantList installedApps READ installedApps NOTIFY stateChanged)
    Q_PROPERTY(QString appsActiveProfile READ appsActiveProfile NOTIFY stateChanged)
    Q_PROPERTY(QString appsLastLog READ appsLastLog NOTIFY stateChanged)
    Q_PROPERTY(QString tweaksActiveProfile READ tweaksActiveProfile NOTIFY stateChanged)
    Q_PROPERTY(QString tweaksWinVersion READ tweaksWinVersion NOTIFY stateChanged)
    Q_PROPERTY(int tweaksDpi READ tweaksDpi NOTIFY stateChanged)
    Q_PROPERTY(QVariantList tweaksDllOverrides READ tweaksDllOverrides NOTIFY stateChanged)
    Q_PROPERTY(QString tweaksLastLog READ tweaksLastLog NOTIFY stateChanged)
    Q_PROPERTY(bool steamInstalled READ steamInstalled NOTIFY stateChanged)
    Q_PROPERTY(QString steamStatusMessage READ steamStatusMessage NOTIFY stateChanged)
    Q_PROPERTY(QVariantList steamLibraries READ steamLibraries NOTIFY stateChanged)
    Q_PROPERTY(QVariantList protonVersions READ protonVersions NOTIFY stateChanged)
    Q_PROPERTY(QVariantList steamGames READ steamGames NOTIFY stateChanged)
    Q_PROPERTY(QVariantList steamRealGames READ steamRealGames NOTIFY stateChanged)
    Q_PROPERTY(QVariantList steamCompatibilityTools READ steamCompatibilityTools NOTIFY stateChanged)
    Q_PROPERTY(QVariantList steamRuntimeComponents READ steamRuntimeComponents NOTIFY stateChanged)
    Q_PROPERTY(QString steamLastLog READ steamLastLog NOTIFY stateChanged)
    Q_PROPERTY(QString installLastLog READ installLastLog NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap pendingInstallPlan READ pendingInstallPlan NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap lastInstallResult READ lastInstallResult NOTIFY stateChanged)
    Q_PROPERTY(QVariantList compatToolMappings READ compatToolMappings NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap compatDefaultTool READ compatDefaultTool NOTIFY stateChanged)
    Q_PROPERTY(QVariantList geProtonReleases READ geProtonReleases NOTIFY stateChanged)
    Q_PROPERTY(QString protonLastLog READ protonLastLog NOTIFY stateChanged)

public:
    explicit CompatibilityManager(QObject *parent = nullptr);
    ~CompatibilityManager() override;

    bool available() const;
    bool busy() const;
    bool launching() const;
    QString statusMessage() const;
    QString lastError() const;

    QString wineVersion() const;
    QString wineMode() const;
    bool vulkanAvailable() const;
    bool hardwareVulkan13() const;
    QString vulkanGpuName() const;
    QString vulkanApiVersion() const;
    QString vulkanReason() const;
    bool dxvkAvailable() const;
    QString dxvkSource() const;
    bool vkd3dAvailable() const;
    bool bwrapAvailable() const;
    QString bwrapPath() const;
    QString gpuTierLabel() const;
    QStringList gpuLimitations() const;
    QString anticheatNotice() const;

    QVariantList profiles() const;
    int profileCount() const;
    QVariantMap lastDryRunPlan() const;
    QVariantList runtimeComponents() const;
    QString runtimeActiveProfile() const;
    bool winetricksAvailable() const;
    QString winetricksVersion() const;
    QString runtimeLastLog() const;
    QVariantMap pendingRuntimePlan() const;
    QVariantList installedApps() const;
    QString appsActiveProfile() const;
    QString appsLastLog() const;
    QString tweaksActiveProfile() const;
    QString tweaksWinVersion() const;
    int tweaksDpi() const;
    QVariantList tweaksDllOverrides() const;
    QString tweaksLastLog() const;
    bool steamInstalled() const;
    QString steamStatusMessage() const;
    QVariantList steamLibraries() const;
    QVariantList protonVersions() const;
    QVariantList steamGames() const;
    QVariantList steamRealGames() const;
    QVariantList steamCompatibilityTools() const;
    QVariantList steamRuntimeComponents() const;
    QString steamLastLog() const;
    QString installLastLog() const;
    QVariantMap pendingInstallPlan() const;
    QVariantMap lastInstallResult() const;
    QVariantList compatToolMappings() const;
    QVariantMap compatDefaultTool() const;
    QVariantList geProtonReleases() const;
    QString protonLastLog() const;

    // Testability / explicit runtime configuration hooks (never touch real user prefix dirs in tests)
    void setPrefixCtlPath(const QString &path);
    void setWineRunPath(const QString &path);
    void setProcessEnvironment(const QProcessEnvironment &env);
    void setCommandTimeoutMs(int timeoutMs);
    void setInitTimeoutMs(int timeoutMs);

    static bool isValidProfileName(const QString &name);
    static bool isValidTemplate(const QString &templateName);
    static bool isValidRenderer(const QString &renderer);
    static bool isSupportedTargetPath(const QString &filePath);

    Q_INVOKABLE QString localPathFromUrl(const QUrl &url) const;

public slots:
    void refresh();
    void initProfile(const QString &profile,
                     const QString &templateName = QStringLiteral("default-win64"),
                     const QString &renderer = QStringLiteral("auto"),
                     bool sandboxEnabled = true,
                     bool force = false);
    void auditProfile(const QString &profile, bool fix = false);
    void syncShortcuts(const QString &profile);
    void installGamingLayers(const QString &profile,
                             bool includeVkd3d = false,
                             bool noticeAccepted = false);
    void removeGamingLayers(const QString &profile);
    void removeProfile(const QString &profile, bool userConfirmed = false);
    void previewLaunch(const QString &targetPathOrUrl,
                       const QString &profile = QStringLiteral("default-win64"),
                       const QString &renderer = QStringLiteral("auto"),
                       bool sandboxEnabled = true);
    void launchTarget(const QString &targetPathOrUrl,
                      const QString &profile = QStringLiteral("default-win64"),
                      const QString &renderer = QStringLiteral("auto"),
                      bool sandboxEnabled = true);
    void loadRuntimeStatus(const QString &profile);
    void previewRuntimeInstall(const QString &profile, const QString &componentId);
    void installRuntime(const QString &profile, const QString &componentId);
    void cancelActiveOperation();
    void loadInstalledApps(const QString &profile);
    void launchInstalledApp(const QString &profile, const QString &appId);
    void uninstallInstalledApp(const QString &profile, const QString &appId, bool userConfirmed = false);
    void loadPrefixTweaks(const QString &profile);
    void setPrefixWindowsVersion(const QString &profile, const QString &version);
    void setPrefixDpi(const QString &profile, int dpi);
    void setPrefixDllOverride(const QString &profile, const QString &dllName, const QString &mode);
    void removePrefixDllOverride(const QString &profile, const QString &dllName);
    void loadSteamStatus();
    void previewSteamLaunch(const QString &appId, const QString &protonName = QString());
    void previewInstallWizard(const QString &filePath, const QString &profile);
    void runInstallWizard(const QString &filePath, const QString &profile, bool userConfirmed = false);
    void loadGeProtonReleases();
    void installGeProton(const QString &tag, bool userConfirmed = false);
    void removeGeProton(const QString &name, bool userConfirmed = false);

signals:
    void stateChanged();
    void refreshFinished(bool ok);
    void operationFinished(const QString &operation, bool ok, const QString &message);
    void dryRunCompleted(bool ok, const QVariantMap &plan);
    void launchFinished(const QString &targetPath, int exitCode, const QString &message);

private:
    enum class ActiveOp {
        None,
        RefreshProbe,
        RefreshList,
        RefreshAudit,
        InitProfile,
        AuditProfile,
        SyncShortcuts,
        InstallGamingLayers,
        RemoveGamingLayers,
        RemoveProfile,
        DryRun,
        RuntimeStatus,
        RuntimePlan,
        RuntimeInstall,
        AppsList,
        AppLaunch,
        AppUninstall,
        TweaksStatus,
        TweaksApply,
        SteamStatus,
        SteamLaunchPlan,
        InstallPlan,
        InstallRun,
        ProtonReleases,
        ProtonInstall,
        ProtonRemove
    };

    QString resolvePrefixCtl() const;
    QString resolveWineRun() const;
    QString normalizeTargetPath(const QString &targetPathOrUrl) const;
    QProcessEnvironment effectiveEnvironment() const;

    void startCommand(ActiveOp op,
                      const QString &program,
                      const QStringList &args,
                      int timeoutMs,
                      const QString &contextProfile = QString());
    void handleActiveProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void handleActiveProcessError(QProcess::ProcessError error);
    void handleActiveProcessTimeout();
    void finishActiveOp(bool ok, const QString &opName, const QString &message, const QString &errorDetail = QString());

    void startNextAuditInRefresh();
    bool parseProbeJson(const QByteArray &stdoutBytes, QString *errorOut);
    bool parseListJson(const QByteArray &stdoutBytes, QString *errorOut);
    bool applyAuditJson(const QString &profileName, const QByteArray &stdoutBytes, QString *errorOut);
    bool parseDryRunJson(const QByteArray &stdoutBytes, QString *errorOut);

    bool m_available = false;
    bool m_busy = false;
    bool m_launching = false;
    QString m_statusMessage = QStringLiteral("Uyumluluk katmanı kontrol ediliyor...");
    QString m_lastError;

    QString m_wineVersion = QStringLiteral("Bilinmiyor");
    QString m_wineMode = QStringLiteral("unknown");
    bool m_vulkanAvailable = false;
    bool m_hardwareVulkan13 = false;
    QString m_vulkanGpuName = QStringLiteral("Bilinmiyor");
    QString m_vulkanApiVersion = QStringLiteral("N/A");
    QString m_vulkanReason;
    bool m_dxvkAvailable = false;
    QString m_dxvkSource = QStringLiteral("none");
    bool m_vkd3dAvailable = false;
    bool m_bwrapAvailable = false;
    QString m_bwrapPath = QStringLiteral("not-installed");
    QString m_gpuTierLabel = QStringLiteral("Bilinmiyor");
    QStringList m_gpuLimitations;
    QString m_anticheatNotice = QStringLiteral(
        "Uyarı: Çekirdek seviyesi anti-cheat atlatma veya oyun EULA / kullanım koşulları ihlali kesinlikle yasaktır.");

    QVariantList m_profiles;
    QVariantMap m_lastDryRunPlan;
    QVariantList m_runtimeComponents;
    QString m_runtimeActiveProfile;
    bool m_winetricksAvailable = false;
    QString m_winetricksVersion;
    QString m_runtimeLastLog;
    QVariantMap m_pendingRuntimePlan;
    QVariantList m_installedApps;
    QString m_appsActiveProfile;
    QString m_appsLastLog;
    QString m_tweaksActiveProfile;
    QString m_tweaksWinVersion = QStringLiteral("win10");
    int m_tweaksDpi = 96;
    QVariantList m_tweaksDllOverrides;
    QString m_tweaksLastLog;
    bool m_steamInstalled = false;
    QString m_steamStatusMessage = QStringLiteral("Steam / Proton durumu henüz taranmadı.");
    QVariantList m_steamLibraries;
    QVariantList m_protonVersions;
    QVariantList m_steamGames;
    QVariantList m_steamRealGames;
    QVariantList m_steamCompatibilityTools;
    QVariantList m_steamRuntimeComponents;
    QString m_steamLastLog;
    QString m_installLastLog;
    QVariantMap m_pendingInstallPlan;
    QVariantMap m_lastInstallResult;
    QVariantList m_compatToolMappings;
    QVariantMap m_compatDefaultTool;
    QVariantList m_geProtonReleases;
    QString m_protonLastLog;

    QString m_customPrefixCtl;
    QString m_customWineRun;
    bool m_hasCustomEnv = false;
    QProcessEnvironment m_customEnv;
    int m_commandTimeoutMs = 15000;
    int m_initTimeoutMs = 120000;

    QTimer m_initialRefreshTimer;
    QTimer m_opTimeoutTimer;
    QPointer<QProcess> m_activeProcess;
    ActiveOp m_activeOp = ActiveOp::None;
    QString m_activeContextProfile;
    bool m_activeTimedOut = false;
    QStringList m_pendingAuditProfiles;
    QList<QPointer<QProcess>> m_launchedProcesses;
};
