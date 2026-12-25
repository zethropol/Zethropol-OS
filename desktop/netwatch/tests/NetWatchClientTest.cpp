#include "NetWatchClient.h"

#include <QtTest/QtTest>

class NetWatchClientTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesSnapshotAndFiltersUnknownAndSearch()
    {
        NetWatchClient client;
        const QString json = QStringLiteral(R"({
            "policy": {
                "active_profile": "strict",
                "recommended_profile": "strict",
                "network_trust": "untrusted_public_wifi",
                "active_connection_name": "Cafe-Free-WiFi",
                "connection_type": "802-11-wireless",
                "auto_strict_recommended": true,
                "dns_filter_profile": "strict",
                "apply_execution_enabled": false,
                "summary": "Halka açık Wi-Fi algılandı"
            },
            "interfaces": [],
            "total_rx_bytes": 2097152,
            "total_tx_bytes": 524288,
            "total_connection_count": 2,
            "unknown_connection_count": 1,
            "connections": [
                {
                    "protocol": "TCP",
                    "state": "ESTAB",
                    "local_addr": "192.168.1.5:41000",
                    "remote_addr": "93.184.216.34:443",
                    "process_name": "firefox",
                    "pid": 1200,
                    "binary_path": "/usr/lib/firefox/firefox",
                    "is_local_only": false,
                    "is_unknown": false,
                    "risk_reason": null
                },
                {
                    "protocol": "TCP",
                    "state": "ESTAB",
                    "local_addr": "192.168.1.5:41001",
                    "remote_addr": "198.51.100.77:4444",
                    "process_name": "mystery-bin",
                    "pid": 4444,
                    "binary_path": "/tmp/mystery-bin",
                    "is_local_only": false,
                    "is_unknown": true,
                    "risk_reason": "Standart dışı konum"
                }
            ],
            "apps": [
                {
                    "process_name": "firefox",
                    "binary_path": "/usr/lib/firefox/firefox",
                    "connection_count": 1,
                    "external_count": 1,
                    "unknown_count": 0,
                    "pids": [1200]
                },
                {
                    "process_name": "mystery-bin",
                    "binary_path": "/tmp/mystery-bin",
                    "cgroup_v2_path": "user.slice/app-mystery.scope",
                    "connection_count": 1,
                    "external_count": 1,
                    "unknown_count": 1,
                    "rx_bytes": 4096,
                    "tx_bytes": 1024,
                    "blocked": true,
                    "pids": [4444]
                }
            ]
        })");

        QVERIFY(client.applySnapshotJson(json));
        QCOMPARE(client.activeProfile(), QStringLiteral("strict"));
        QCOMPARE(client.autoStrictRecommended(), true);
        QCOMPARE(client.totalConnectionCount(), 2);
        QCOMPARE(client.unknownConnectionCount(), 1);
        QCOMPARE(client.totalRxFormatted(), QStringLiteral("2.0 MiB"));
        QCOMPARE(client.totalTxFormatted(), QStringLiteral("512.0 KiB"));
        QCOMPARE(client.connections().size(), 2);
        QCOMPARE(client.apps().size(), 2);

        client.setOnlyUnknown(true);
        QCOMPARE(client.connections().size(), 1);
        QCOMPARE(client.apps().size(), 1);
        const QVariantMap blockedApp = client.apps().first().toMap();
        QCOMPARE(blockedApp.value(QStringLiteral("blocked")).toBool(), true);
        QCOMPARE(blockedApp.value(QStringLiteral("cgroupPath")).toString(),
                 QStringLiteral("user.slice/app-mystery.scope"));
        QCOMPARE(blockedApp.value(QStringLiteral("rxFormatted")).toString(),
                 QStringLiteral("4.0 KiB"));

        client.setOnlyUnknown(false);
        client.setSearchQuery(QStringLiteral("firefox"));
        QCOMPARE(client.connections().size(), 1);
        QCOMPARE(client.apps().size(), 1);
    }
};

QTEST_MAIN(NetWatchClientTest)
#include "NetWatchClientTest.moc"
