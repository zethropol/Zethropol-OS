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

class SmokeMockTransport final : public IRelayTransport {
public:
    bool online = false;

    TransportProbeResult probe(const DeviceProfile &profile) const override
    {
        return TransportProbeResult{
            online,
            TransportKind::TailscaleRelay,
            profile.tailscaleEndpoint,
            online ? QStringLiteral("Smoke mock çevrimiçi") : QStringLiteral("Smoke mock çevrimdışı")
        };
    }

    TransportSendResult deliver(const DeviceProfile &, const RelayNotification &) const override
    {
        return TransportSendResult{
            online,
            TransportKind::TailscaleRelay,
            online ? QStringLiteral("Smoke mock iletildi") : QStringLiteral("Smoke mock çevrimdışı")
        };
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

    void qmlLoadsPairsQueuesAndFlushes()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        auto transport = std::make_shared<SmokeMockTransport>();
        transport->online = false;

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
        QVERIFY(pairBtn && sendBtn && testBtn && flushBtn);

        // Pair device
        QVERIFY(!model.paired());
        clickItem(win, pairBtn);
        QVERIFY(model.paired());
        QCOMPARE(model.pairingCode().size(), 6);

        // Send notification while offline -> queued
        clickItem(win, sendBtn);
        QCOMPARE(model.queuedCount(), 1);
        QCOMPARE(model.deliveredCount(), 0);

        // Bring mock transport online, run relay test, and flush queue
        transport->online = true;
        clickItem(win, testBtn);
        QVERIFY(model.relayReachable());

        clickItem(win, flushBtn);
        QCOMPARE(model.queuedCount(), 0);
        QCOMPARE(model.deliveredCount(), 1);
    }
};

QTEST_MAIN(PhoneBridgeQmlSmokeTest)
#include "PhoneBridgeQmlSmokeTest.moc"
