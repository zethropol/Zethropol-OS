#include "apps/AdbAppManagementAdapter.h"

#include <QRegularExpression>

namespace zethropol::devicecenter {

AdbAppManagementAdapter::AdbAppManagementAdapter(IProcessRunner *runner, QObject *parent)
    : IAppManagementAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

bool AdbAppManagementAdapter::isValidPackageName(const QString &packageName)
{
    static const QRegularExpression re(QStringLiteral(R"(^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z0-9_]+)+$)"));
    return re.match(packageName.trimmed()).hasMatch();
}

QList<AppInfo> AdbAppManagementAdapter::parsePmListPackagesOutput(const QString &deviceId,
                                                                  const QString &stdoutText)
{
    // Format from `adb shell pm list packages -f`:
    //   package:/data/app/~~abc/com.example.app-1/base.apk=com.example.app
    //   package:/system/priv-app/Settings/Settings.apk=com.android.settings
    QList<AppInfo> out;
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (!line.startsWith(QStringLiteral("package:"))) {
            continue;
        }
        const QString body = line.mid(8);
        const int eqIdx = body.lastIndexOf(QLatin1Char('='));
        if (eqIdx <= 0) {
            continue;
        }
        const QString apkPath = body.left(eqIdx).trimmed();
        const QString pkg = body.mid(eqIdx + 1).trimmed();
        if (!isValidPackageName(pkg)) {
            continue;
        }
        AppInfo info;
        info.deviceId = deviceId;
        info.packageName = pkg;
        const QStringList segs = pkg.split(QLatin1Char('.'));
        info.displayName = segs.isEmpty() ? pkg : segs.last();
        info.apkPath = apkPath;
        info.isSystemApp = apkPath.startsWith(QStringLiteral("/system/"))
                           || apkPath.startsWith(QStringLiteral("/product/"))
                           || apkPath.startsWith(QStringLiteral("/vendor/"))
                           || apkPath.startsWith(QStringLiteral("/system_ext/"));
        info.category = info.isSystemApp ? AppCategory::System : AppCategory::User;
        info.source = QStringLiteral("adb");
        info.updatedAtUtc = now;
        out.append(info);
    }
    return out;
}

void AdbAppManagementAdapter::cancel()
{
    if (m_runner) {
        m_runner->cancel();
    }
}

void AdbAppManagementAdapter::listApps(const QString &deviceId,
                                       const QString &adbSerial,
                                       ListCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        if (callback) {
            callback({false, true, {}, QStringLiteral("ADB aracı sistemde bulunamadı; uygulama listesi alınamıyor.")});
        }
        return;
    }

    const QStringList args = {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"),
                              QStringLiteral("pm"), QStringLiteral("list"), QStringLiteral("packages"),
                              QStringLiteral("-f")};
    m_runner->runAsync(bin, args, 15000, [deviceId, callback](const ProcessRunResult &pr) {
        if (!callback) return;
        if (!pr.started || pr.timedOut || pr.cancelled || pr.exitCode != 0) {
            callback({false, false, {},
                      pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed()});
            return;
        }
        callback({true, false, parsePmListPackagesOutput(deviceId, pr.stdOut), {}});
    });
}

void AdbAppManagementAdapter::runAdbOp(const QString &deviceId,
                                       const QString &packageName,
                                       const QString &operation,
                                       const QStringList &args,
                                       int timeoutMs,
                                       OpCallback callback)
{
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        if (callback) {
            callback({deviceId, packageName, operation, false, QStringLiteral("ADB aracı sistemde bulunamadı.")});
        }
        return;
    }

    m_runner->runAsync(bin, args, timeoutMs, [deviceId, packageName, operation, callback](const ProcessRunResult &pr) {
        if (!callback) return;
        const bool ok = pr.started && !pr.timedOut && !pr.cancelled && pr.exitCode == 0;
        QString err;
        if (!ok) {
            err = pr.stdErr.trimmed().isEmpty() ? pr.errorString : pr.stdErr.trimmed();
            if (err.isEmpty()) {
                err = QStringLiteral("ADB işlemi başarısız (kod: %1)").arg(pr.exitCode);
            }
        }
        callback({deviceId, packageName, operation, ok, err});
    });
}

void AdbAppManagementAdapter::launchApp(const QString &deviceId,
                                        const QString &adbSerial,
                                        const QString &packageName,
                                        OpCallback callback)
{
    if (!isValidPackageName(packageName)) {
        if (callback) callback({deviceId, packageName, QStringLiteral("launch"), false, QStringLiteral("Geçersiz paket adı.")});
        return;
    }
    runAdbOp(deviceId, packageName, QStringLiteral("launch"),
             {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"),
              QStringLiteral("monkey"), QStringLiteral("-p"), packageName,
              QStringLiteral("-c"), QStringLiteral("android.intent.category.LAUNCHER"),
              QStringLiteral("1")},
             10000, std::move(callback));
}

void AdbAppManagementAdapter::openAppInfo(const QString &deviceId,
                                          const QString &adbSerial,
                                          const QString &packageName,
                                          OpCallback callback)
{
    if (!isValidPackageName(packageName)) {
        if (callback) callback({deviceId, packageName, QStringLiteral("app_info"), false, QStringLiteral("Geçersiz paket adı.")});
        return;
    }
    runAdbOp(deviceId, packageName, QStringLiteral("app_info"),
             {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"),
              QStringLiteral("am"), QStringLiteral("start"), QStringLiteral("-a"),
              QStringLiteral("android.settings.APPLICATION_DETAILS_SETTINGS"),
              QStringLiteral("-d"), QStringLiteral("package:") + packageName},
             10000, std::move(callback));
}

void AdbAppManagementAdapter::uninstallApp(const QString &deviceId,
                                           const QString &adbSerial,
                                           const QString &packageName,
                                           OpCallback callback)
{
    if (!isValidPackageName(packageName)) {
        if (callback) callback({deviceId, packageName, QStringLiteral("uninstall"), false, QStringLiteral("Geçersiz paket adı.")});
        return;
    }
    runAdbOp(deviceId, packageName, QStringLiteral("uninstall"),
             {QStringLiteral("-s"), adbSerial, QStringLiteral("uninstall"), packageName},
             30000, std::move(callback));
}

void AdbAppManagementAdapter::disableApp(const QString &deviceId,
                                         const QString &adbSerial,
                                         const QString &packageName,
                                         OpCallback callback)
{
    if (!isValidPackageName(packageName)) {
        if (callback) callback({deviceId, packageName, QStringLiteral("disable"), false, QStringLiteral("Geçersiz paket adı.")});
        return;
    }
    runAdbOp(deviceId, packageName, QStringLiteral("disable"),
             {QStringLiteral("-s"), adbSerial, QStringLiteral("shell"),
              QStringLiteral("pm"), QStringLiteral("disable-user"),
              QStringLiteral("--user"), QStringLiteral("0"), packageName},
             15000, std::move(callback));
}

void AdbAppManagementAdapter::installApk(const QString &deviceId,
                                         const QString &adbSerial,
                                         const QString &canonicalApkPath,
                                         OpCallback callback)
{
    runAdbOp(deviceId, canonicalApkPath, QStringLiteral("install_apk"),
             {QStringLiteral("-s"), adbSerial, QStringLiteral("install"),
              QStringLiteral("-r"), canonicalApkPath},
             120000, std::move(callback));
}

} // namespace zethropol::devicecenter
