#include "VaultServiceClient.h"

#include <QtTest/QtTest>

class VaultClientTest : public QObject
{
    Q_OBJECT

private slots:
    void testParsesStatusReadinessSubvolumesAndSnapshots()
    {
        VaultServiceClient client;

        QVERIFY(client.applyStatusJson(QStringLiteral(
            R"({"version":"0.1.0-v6","state":"unlocked","backend":"loopback_container","container_path":"/var/lib/zethropol/vault.luks","size_gib":32,"execution_enabled":false,"active_clients":1,"subvolume_count":7,"last_error":null})")));

        QVERIFY(client.serviceAvailable());
        QCOMPARE(client.vaultState(), QStringLiteral("unlocked"));
        QCOMPARE(client.sizeGib(), static_cast<qulonglong>(32));
        QCOMPARE(client.activeClients(), 1);
        QCOMPARE(client.subvolumeCount(), 7);

        QVERIFY(client.applyReadinessJson(QStringLiteral(
            R"({"recovery_key_enrolled":true,"external_backups_recorded":2,"active_core_version":"1.0.0","independent_os_recovery":true,"ready":true})")));

        QVERIFY(client.recoveryKeyEnrolled());
        QCOMPARE(client.externalBackups(), 2);
        QVERIFY(client.recoveryReady());
        QCOMPARE(client.activeCoreVersion(), QStringLiteral("1.0.0"));

        QVERIFY(client.applySubvolumesJson(QStringLiteral(
            R"([{"name":"@zci_core","mount_point":"/zci/cores","responsibility":"Core","present":true}])")));
        QCOMPARE(client.subvolumes().size(), 1);

        QVERIFY(client.applySnapshotsJson(QStringLiteral(
            R"([{"id":"snap-0001","core_version":"1.0.0","reason":"pre-activate","created_unix":1700000000}])")));
        QCOMPARE(client.snapshots().size(), 1);
    }

    void testRejectsMalformedJson()
    {
        VaultServiceClient client;
        QVERIFY(!client.applyStatusJson(QStringLiteral("not-json")));
        QVERIFY(!client.applyReadinessJson(QStringLiteral("[]")));
        QVERIFY(!client.applySubvolumesJson(QStringLiteral("{}")));
    }
};

QTEST_MAIN(VaultClientTest)
#include "VaultClientTest.moc"
