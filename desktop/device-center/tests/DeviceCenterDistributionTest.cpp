#include "apps/AgentApkDistributionManager.h"
#include "settings/AutostartManager.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterDistributionTest : public QObject {
    Q_OBJECT

private slots:
    void autostartManagerCreatesReadsAndRemovesDesktopEntry()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        AutostartManager mgr(dir.path());
        QVERIFY(!mgr.isEnabled());

        QString err;
        QVERIFY2(mgr.setEnabled(true, &err), qPrintable(err));
        QVERIFY(mgr.isEnabled());
        QVERIFY(QFile::exists(mgr.desktopFilePath()));

        QFile f(mgr.desktopFilePath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray content = f.readAll();
        QVERIFY(content.contains("Exec=/usr/bin/zethropol-device-center --minimized"));
        QVERIFY(content.contains("X-GNOME-Autostart-enabled=true"));

        // Disable removes file cleanly (idempotent)
        QVERIFY2(mgr.setEnabled(false, &err), qPrintable(err));
        QVERIFY(!mgr.isEnabled());
        QVERIFY2(mgr.setEnabled(false, &err), qPrintable(err));
    }

    void apkDistributionVerifiesSha256BlocksDowngradeAndChecksRollbackSafety()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // Minimal valid ZIP/APK magic bytes ("PK\x03\x04...")
        const QByteArray fakeApkBytes = QByteArray("PK\x03\x04", 4) + QByteArray("ZETHROPOL-AGENT-APK-PAYLOAD");
        const QString apkPath = QDir(dir.path()).filePath(QStringLiteral("zethropol-agent-v16.apk"));
        {
            QFile f(apkPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QCOMPARE(f.write(fakeApkBytes), fakeApkBytes.size());
        }
        const QString expectedSha = QString::fromLatin1(
            QCryptographicHash::hash(fakeApkBytes, QCryptographicHash::Sha256).toHex());

        // 1. Valid upgrade (v15 -> v16) with matching SHA-256
        const auto okRes = AgentApkDistributionManager::inspectAndVerifyReleaseApk(apkPath, expectedSha, 15, 16);
        QVERIFY(okRes.valid);
        QVERIFY(okRes.sha256MatchedExpected);
        QCOMPARE(okRes.versionComparison, AgentVersionComparison::UpdateAvailable);
        QVERIFY(okRes.rollbackSafe);

        // 2. Tampered SHA-256 rejected
        const QString wrongSha(64, QLatin1Char('0'));
        const auto badSha = AgentApkDistributionManager::inspectAndVerifyReleaseApk(apkPath, wrongSha, 15, 16);
        QVERIFY(!badSha.valid);
        QVERIFY(!badSha.sha256MatchedExpected);

        // 3. Downgrade (v16 -> v15) blocked
        const auto downgrade = AgentApkDistributionManager::inspectAndVerifyReleaseApk(apkPath, expectedSha, 16, 15);
        QVERIFY(!downgrade.valid);
        QCOMPARE(downgrade.versionComparison, AgentVersionComparison::DowngradeBlocked);
        QVERIFY(!downgrade.rollbackSafe);

        // 4. Rollback safety verification
        QVERIFY(AgentApkDistributionManager::verifyRollbackPreservesPriorVersion(15, 16, 15));
        QVERIFY(!AgentApkDistributionManager::verifyRollbackPreservesPriorVersion(15, 16, 0));
    }
};

QTEST_MAIN(DeviceCenterDistributionTest)
#include "DeviceCenterDistributionTest.moc"
