#pragma once

#include "apps/AppTypes.h"

#include <QList>
#include <QObject>
#include <functional>

namespace zethropol::devicecenter {

struct AppListResult {
    bool success = false;
    bool toolMissing = false;
    QList<AppInfo> apps;
    QString errorMessage;
};

class IAppManagementAdapter : public QObject {
    Q_OBJECT

public:
    using ListCallback = std::function<void(const AppListResult &)>;
    using OpCallback = std::function<void(const AppOperationResult &)>;

    explicit IAppManagementAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~IAppManagementAdapter() override = default;

    virtual AppPlatformCapabilities capabilities() const noexcept = 0;

    virtual void listApps(const QString &deviceId,
                          const QString &adbSerial,
                          ListCallback callback) = 0;

    virtual void launchApp(const QString &deviceId,
                           const QString &adbSerial,
                           const QString &packageName,
                           OpCallback callback) = 0;

    virtual void openAppInfo(const QString &deviceId,
                             const QString &adbSerial,
                             const QString &packageName,
                             OpCallback callback) = 0;

    virtual void uninstallApp(const QString &deviceId,
                              const QString &adbSerial,
                              const QString &packageName,
                              OpCallback callback) = 0;

    virtual void disableApp(const QString &deviceId,
                            const QString &adbSerial,
                            const QString &packageName,
                            OpCallback callback) = 0;

    virtual void installApk(const QString &deviceId,
                            const QString &adbSerial,
                            const QString &canonicalApkPath,
                            OpCallback callback) = 0;

    virtual void cancel() = 0;
};

} // namespace zethropol::devicecenter
