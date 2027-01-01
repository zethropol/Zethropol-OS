#include "PhoneBridgeModel.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::phonebridge;

namespace {

class SmokeKdeConnectExecutor final : public IKdeConnectExecutor {
public:
    bool reachable = false;
    mutable int pingCalls = 0;

    bool listAvailableDevices(QList<KdeConnectDeviceInfo> *outDevices, QString *) const override
    {
        if (outDevices) {
            outDevices->clear();
            if (reachable) {
                outDevices->append(KdeConnectDeviceInfo{QStringLiteral("smoke_a04s_id"), QStringLiteral("Samsung A04S")});
            }
        }
        return true;
    }

    KdeConnectExecResult sendPingMessage(const QString &deviceId, const QString &) const override
    {
        ++pingCalls;
        return {reachable, reachable
                    ? QStringLiteral("KDE Connect smoke iletildi (%1)").arg(deviceId)
                    : QStringLiteral("KDE Connect smoke çevrimdışı")};
    }
};

class SmokeWebhookExecutor final : public IWebhookExecutor {
public:
    bool ok = false;

    WebhookExecResult probe(const QString &) const override
    {
        return {ok, ok ? 200 : 503, ok ? QStringLiteral("Smoke webhook OK") : QStringLiteral("Smoke webhook offline")};
    }

    WebhookExecResult postNotification(const QString &, const DeviceProfile &, const RelayNotification &) const override
    {
        return {ok, ok ? 200 : 503, ok ? QStringLiteral("Smoke webhook delivered") : QStringLiteral("Smoke webhook offline")};
    }
};

QQuickItem *findVisualItemByObjectName(QQuickItem *root, const QString &name)
{
    if (!root) return nullptr;
    if (root->objectName() == name) return root;
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *found = findVisualItemByObjectName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

void clickItem(QQuickWindow *win, QQuickItem *item)
{
    QVERIFY(win != nullptr);
    QVERIFY(item != nullptr);
    const QPointF pt = item->mapToScene(QPointF(item->width() * 0.5, item->height() * 0.5));
    QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, pt.toPoint());
    QCoreApplication::processEvents();
}

} // namespace

class PhoneBridgeQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void qmlLoadsPairsQueuesAndFlushesViaKdeConnect()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("ZethropolPhoneBridge"));
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto kdeExec = std::make_shared<SmokeKdeConnectExecutor>();
        auto whExec = std::make_shared<SmokeWebhookExecutor>();
        auto transport = std::make_shared<SystemRelayTransport>(true, kdeExec, whExec);

        PhoneBridgeModel model(tempDir.path(), transport);
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("PhoneBridge"), &model);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/PhoneBridge/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *pairBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("phoneBridgePairButton"));
        QQuickItem *sendBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("phoneBridgeSendNotifButton"));
        QQuickItem *testBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("phoneBridgeTestRelayButton"));
        QQuickItem *flushBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("phoneBridgeFlushQueueButton"));
        QQuickItem *webhookInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("phoneBridgeWebhookInput"));
        QQuickItem *saveBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("phoneBridgeSaveEndpointsButton"));
        QVERIFY(pairBtn && sendBtn && testBtn && flushBtn && webhookInput && saveBtn);

        // Save optional mobile-data webhook URL
        webhookInput->setProperty("text", QStringLiteral("https://ntfy.sh/zethropol-a04s"));
        QCoreApplication::processEvents();
        clickItem(win, saveBtn);
        QCOMPARE(model.webhookEndpoint(), QStringLiteral("https://ntfy.sh/zethropol-a04s"));

        // Pair device
        QVERIFY(!model.paired());
        clickItem(win, pairBtn);
        QVERIFY(model.paired());
        QCOMPARE(model.pairingCode().size(), 6);

        // Send notification while both KDE Connect and webhook are offline -> queued
        clickItem(win, sendBtn);
        QCOMPARE(model.queuedCount(), 1);
        QCOMPARE(model.deliveredCount(), 0);

        // Bring KDE Connect online, run relay test, and flush queue
        kdeExec->reachable = true;
        clickItem(win, testBtn);
        QVERIFY(model.relayReachable());

        clickItem(win, flushBtn);
        QCOMPARE(model.queuedCount(), 0);
        QCOMPARE(model.deliveredCount(), 1);
        QCOMPARE(kdeExec->pingCalls, 1);

        // Stage 5: Verify observability healthMetrics() and privacy/quiet-hours API
        QVERIFY(model.updatePrivacyAndQuietHours(true, 23, 7, true, QStringLiteral("NoisyApp, SpamApp")));
        const QVariantMap health = model.healthMetrics();
        QCOMPARE(health.value(QStringLiteral("deviceCount")).toInt(), 1);
        QCOMPARE(health.value(QStringLiteral("deliveredCount")).toInt(), 1);
        QCOMPARE(health.value(QStringLiteral("quietHoursEnabled")).toBool(), true);
        QCOMPARE(health.value(QStringLiteral("maskSensitiveContent")).toBool(), true);
        QCOMPARE(health.value(QStringLiteral("passiveOnly")).toBool(), true);
    }
};

QTEST_MAIN(PhoneBridgeQmlSmokeTest)
#include "PhoneBridgeQmlSmokeTest.moc"
