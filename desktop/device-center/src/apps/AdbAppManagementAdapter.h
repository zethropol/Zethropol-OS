#pragma once

#include "apps/IAppManagementAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

class AdbAppManagementAdapter final : public IAppManagementAdapter {
    Q_OBJECT

public:
    explicit AdbAppManagementAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    AppPlatformCapabilities capabilities() const noexcept override
    {
        return {QStringLiteral("Android"), true, true, true, true, true, true, true, false, false, false};
    }

    static bool isValidPackageName(const QString &packageName);
    static QList<AppInfo> parsePmListPackagesOutput(const QString &deviceId, const QString &stdoutText);

    void listApps(const QString &deviceId,
                  const QString &adbSerial,
                  ListCallback callback) override;
    void launchApp(const QString &deviceId,
                   const QString &adbSerial,
                   const QString &packageName,
                   OpCallback callback) override;
    void openAppInfo(const QString &deviceId,
                     const QString &adbSerial,
                     const QString &packageName,
                     OpCallback callback) override;
    void uninstallApp(const QString &deviceId,
                      const QString &adbSerial,
                      const QString &packageName,
                      OpCallback callback) override;
    void disableApp(const QString &deviceId,
                    const QString &adbSerial,
                    const QString &packageName,
                    OpCallback callback) override;
    void installApk(const QString &deviceId,
                    const QString &adbSerial,
                    const QString &canonicalApkPath,
                    OpCallback callback) override;
    void cancel() override;

private:
    void runAdbOp(const QString &deviceId,
                  const QString &packageName,
                  const QString &operation,
                  const QStringList &args,
                  int timeoutMs,
                  OpCallback callback);

    IProcessRunner *m_runner = nullptr;
};

} // namespace zethropol::devicecenter
