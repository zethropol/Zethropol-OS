#include "ZciDaemonClient.h"

#include <QtTest/QtTest>

class ZciDaemonClientTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesDaemonStatusSessionsAndSecurityAlerts()
    {
        ZciDaemonClient client;

        QVariantMap statusData;
        statusData.insert(QStringLiteral("daemon_version"), QStringLiteral("0.2.0-v2"));
        statusData.insert(QStringLiteral("policy_engine_reachable"), true);
        statusData.insert(QStringLiteral("passive_model_state"), QStringLiteral("Standby"));
        statusData.insert(QStringLiteral("passive_model_estimated_vram_mb"), 0);
        statusData.insert(QStringLiteral("active_session_count"), 2);
        statusData.insert(QStringLiteral("locked_out_session_count"), 1);
        statusData.insert(QStringLiteral("active_security_alert_count"), 1);

        QVERIFY(client.applyDaemonStatusMap(statusData));
        QVERIFY(client.serviceAvailable());
        QCOMPARE(client.daemonVersion(), QStringLiteral("0.2.0-v2"));
        QVERIFY(client.policyReachable());
        QCOMPARE(client.passiveModelState(), QStringLiteral("Standby"));
        QCOMPARE(client.passiveModelVramMb(), static_cast<qulonglong>(0));
        QCOMPARE(client.activeSessionCount(), 2);
        QCOMPARE(client.lockedOutSessionCount(), 1);
        QCOMPARE(client.activeSecurityAlertCount(), 1);

        const QStringList sessions = {
            QStringLiteral(R"({"session_id":"s1","agent_id":"zekans-code","state":"Idle","approved_actions":5,"denied_actions":1})")
        };
        QVERIFY(client.applySessionsJsonList(sessions));
        QCOMPARE(client.sessions().size(), 1);
        QCOMPARE(client.sessions()[0].toMap().value(QStringLiteral("agentId")).toString(), QStringLiteral("zekans-code"));

        const QStringList alerts = {
            QStringLiteral(R"({"severity":"critical","code":"self-modification-denied","agent_id":"zekans-code","summary":"AGENTS.md kilitli"})")
        };
        QVERIFY(client.applySecurityAlertsJsonList(alerts));
        QCOMPARE(client.securityAlerts().size(), 1);
        QCOMPARE(client.securityAlerts()[0].toMap().value(QStringLiteral("code")).toString(),
                 QStringLiteral("self-modification-denied"));
    }
};

QTEST_MAIN(ZciDaemonClientTest)
#include "ZciDaemonClientTest.moc"
