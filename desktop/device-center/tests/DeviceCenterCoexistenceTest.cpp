#include "coexistence/KdeConnectCoexistenceCoordinator.h"
#include "core/DeviceRegistry.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterCoexistenceTest : public QObject {
    Q_OBJECT

private slots:
    void arbitratesFeaturesBetweenAgentKdeConnectAndAdb()
    {
        // Both Android Agent (permitted) and KDE Connect online -> Agent owns notifications, transfer, deviceInfo, controls;
        // KDE Connect keeps ClipboardSync!
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::Notifications, true, true, true, false).owner,
                 FeatureTransportOwner::AndroidAgent);
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::FileTransfer, true, true, true, false).owner,
                 FeatureTransportOwner::AndroidAgent);
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::ClipboardSync, true, true, true, false).owner,
                 FeatureTransportOwner::KdeConnect);

        // Agent offline or permission disabled -> falls back seamlessly to KDE Connect
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::Notifications, false, true, true, false).owner,
                 FeatureTransportOwner::KdeConnect);
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::Notifications, true, false, true, false).owner,
                 FeatureTransportOwner::KdeConnect);

        // AppManagement prefers ADB when USB connected, otherwise permitted Android Agent
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::AppManagement, true, true, true, true).owner,
                 FeatureTransportOwner::Adb);
        QCOMPARE(KdeConnectCoexistenceCoordinator::resolveFeatureOwner(
                     CoexistenceFeature::AppManagement, true, true, true, false).owner,
                 FeatureTransportOwner::AndroidAgent);
    }

    void deduplicatesCrossSourceNotificationsPerDeviceWithinWindow()
    {
        KdeConnectCoexistenceCoordinator coord(5000);
        const QString fp = KdeConnectCoexistenceCoordinator::buildEventFingerprint(
            QStringLiteral("notification"),
            QStringLiteral("com.whatsapp"),
            QStringLiteral("  Yeni Mesaj "),
            QStringLiteral("Merhaba!"));

        // 1. Agent arrives first -> allowed
        QCOMPARE(coord.shouldSuppressDuplicate(QStringLiteral("dev-a"), EventSource::AndroidAgent, fp, 10000), false);
        // 2. KDE Connect copy 500ms later -> suppressed!
        QCOMPARE(coord.shouldSuppressDuplicate(QStringLiteral("dev-a"), EventSource::KdeConnect, fp, 10500), true);
        QCOMPARE(coord.suppressedDuplicateCount(QStringLiteral("dev-a")), 1ULL);

        // 3. Different physical device (dev-b) -> NOT suppressed (strict per-device isolation)
        QCOMPARE(coord.shouldSuppressDuplicate(QStringLiteral("dev-b"), EventSource::KdeConnect, fp, 10600), false);
        QCOMPARE(coord.suppressedDuplicateCount(QStringLiteral("dev-b")), 0ULL);

        // 4. KDE Connect arrived first on dev-b, authoritative Agent arrives 400ms later -> allowed (upgrades entry)
        QCOMPARE(coord.shouldSuppressDuplicate(QStringLiteral("dev-b"), EventSource::AndroidAgent, fp, 11000), false);
        // Subsequent KDE Connect copy on dev-b -> suppressed!
        QCOMPARE(coord.shouldSuppressDuplicate(QStringLiteral("dev-b"), EventSource::KdeConnect, fp, 11200), true);

        // 5. After dedup window (>5000ms) expires -> allowed again
        QCOMPARE(coord.shouldSuppressDuplicate(QStringLiteral("dev-a"), EventSource::KdeConnect, fp, 16001), false);
    }
};

QTEST_MAIN(DeviceCenterCoexistenceTest)
#include "DeviceCenterCoexistenceTest.moc"
