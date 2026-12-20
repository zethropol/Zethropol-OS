#include <QtTest/QtTest>

#include "core/zethropol_applications_client.h"
#include "core/zethropol_configuration_client.h"
#include "core/zethropol_update_client.h"

class DbusClientsTest : public QObject {
    Q_OBJECT

private slots:
    void applicationsEnvelopeParsing() {
        bool ok = false;
        QString err;
        const QString valid = QStringLiteral(
            R"({"success":true,"code":"ok","message":"ok","data":{"count":1,"applications":[{"id":"org.zethropol.ControlCenter","name":"Control Center"}]}})"
        );
        const QVariantList apps = ZethropolApplicationsClient::parseApplicationsEnvelope(valid, &ok, &err);
        QVERIFY(ok);
        QCOMPARE(apps.size(), 1);
        QCOMPARE(apps.at(0).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("org.zethropol.ControlCenter"));

        const QVariantList bad = ZethropolApplicationsClient::parseApplicationsEnvelope(QStringLiteral("not-json"), &ok, &err);
        QVERIFY(!ok);
        QVERIFY(bad.isEmpty());
        QVERIFY(!err.isEmpty());
    }

    void configurationEnvelopeParsing() {
        bool ok = false;
        QString code, msg;
        const QString valid = QStringLiteral(
            R"({"success":true,"code":"ok","message":"ok","data":{"key":"ui.theme","value":"neon-navy"}})"
        );
        const QVariantMap data = ZethropolConfigurationClient::parseEnvelope(valid, &ok, &code, &msg);
        QVERIFY(ok);
        QCOMPARE(code, QStringLiteral("ok"));
        QCOMPARE(data.value(QStringLiteral("value")).toString(), QStringLiteral("neon-navy"));

        const QString denied = QStringLiteral(
            R"({"success":false,"code":"AUTHORIZATION_DENIED","message":"Polkit required","data":{}})"
        );
        ZethropolConfigurationClient::parseEnvelope(denied, &ok, &code, &msg);
        QVERIFY(!ok);
        QCOMPARE(code, QStringLiteral("AUTHORIZATION_DENIED"));
    }

    void updateEnvelopeParsing() {
        bool ok = false;
        QString code, msg;
        const QString plan = QStringLiteral(
            R"({"success":true,"code":"ok","message":"ok","data":{"plan_id":"plan-abc","ready":true,"packages":["linux"]}})"
        );
        const QVariantMap data = ZethropolUpdateClient::parseEnvelope(plan, &ok, &code, &msg);
        QVERIFY(ok);
        QCOMPARE(data.value(QStringLiteral("plan_id")).toString(), QStringLiteral("plan-abc"));
        QCOMPARE(data.value(QStringLiteral("ready")).toBool(), true);

        const QString blocked = QStringLiteral(
            R"({"success":false,"code":"APPROVAL_REQUIRED","message":"Approval required","data":{}})"
        );
        ZethropolUpdateClient::parseEnvelope(blocked, &ok, &code, &msg);
        QVERIFY(!ok);
        QCOMPARE(code, QStringLiteral("APPROVAL_REQUIRED"));
    }
};

QTEST_MAIN(DbusClientsTest)
#include "DbusClientsTest.moc"
