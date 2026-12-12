#pragma once

#include "apps/IAppManagementAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

/// Platform-scoped iOS app management adapter using libimobiledevice CLI tools
/// (idevice_id, ideviceinfo, idevicepair, ideviceinstaller).
/// Never assumes jailbreak, never bypasses Apple restrictions, and never fakes
/// unsupported operations such as free app launching or disabling.
class IOSAppManagementAdapter final : public IAppManagementAdapter {
    Q_OBJECT

public:
    explicit IOSAppManagementAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    AppPlatformCapabilities capabilities() const noexcept override
    {
        return {QStringLiteral("iOS"),
                /*listInstalledApps=*/true,
                /*getAppDetails=*/true,
                /*launchApp=*/false,
                /*uninstallApp=*/true,
                /*disableApp=*/false,
                /*installApp=*/true,
                /*updateApp=*/false,
                /*getAppSize=*/false,
                /*getAppIcon=*/false,
                /*getAppPermissions=*/false};
    }

    static bool isValidBundleId(const QString &bundleId);
    static ApkInspectionResult inspectIpaFile(const QString &ipaPath);
    static QList<AppInfo> parseIdeviceInstallerListOutput(const QString &deviceId,
                                                          const QString &stdoutText,
                                                          bool *parseOkOut = nullptr);

    void listApps(const QString &deviceId,
                  const QString &udid,
                  ListCallback callback) override;
    void launchApp(const QString &deviceId,
                   const QString &udid,
                   const QString &bundleId,
                   OpCallback callback) override;
    void openAppInfo(const QString &deviceId,
                     const QString &udid,
                     const QString &bundleId,
                     OpCallback callback) override;
    void uninstallApp(const QString &deviceId,
                      const QString &udid,
                      const QString &bundleId,
                      OpCallback callback) override;
    void disableApp(const QString &deviceId,
                    const QString &udid,
                    const QString &bundleId,
                    OpCallback callback) override;
    void installApk(const QString &deviceId,
                    const QString &udid,
                    const QString &canonicalIpaPath,
                    OpCallback callback) override;
    void cancel() override;

private:
    IProcessRunner *m_runner = nullptr;
};

} // namespace zethropol::devicecenter
