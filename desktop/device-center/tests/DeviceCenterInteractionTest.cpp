#include "clipboard/ClipboardSyncManager.h"
#include "core/DeviceRegistry.h"
#include "notifications/NotificationService.h"
#include "transports/ConnectionManager.h"
#include "tray/NullTrayAdapter.h"
#include "tray/TrayController.h"
#include "agent/AgentIdentityStore.h"
#include "agent/AgentTlsServer.h"
#include "ui/DeviceCenterController.h"
#include "ui/QrCodeImageProvider.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QTcpSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterInteractionTest : public QObject {
    Q_OBJECT

private slots:
    void integratedWorkspaceResizePanelsSecurityAndTraySync()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        ConnectionManager conn(&reg);
        DeviceCenterController controller(&reg, &conn);
        NullTrayAdapter trayAdapter;
        TrayController tray(&controller, &reg, &conn, &trayAdapter, dir.path());
        tray.initialize();

        // Add 2 devices: 1 Trusted with permissions, 1 Untrusted/Revoked
        DeviceRecord d1;
        d1.displayName = QStringLiteral("Pixel 9");
        d1.type = DeviceType::Phone;
        d1.trustState = TrustState::Trusted;
        d1.preferredTransport = TransportType::KdeConnect;
        d1.permissions.fileTransfer = true;
        d1.permissions.clipboardSync = true;
        DeviceConnectionInfo c1;
        c1.transport = TransportType::KdeConnect;
        c1.transportDeviceId = QStringLiteral("kde-px9");
        d1.connections.append(c1);
        QString id1;
        QVERIFY(reg.addDevice(d1, &id1).isOk());

        DeviceRecord d2;
        d2.displayName = QStringLiteral("Revoked Tablet");
        d2.type = DeviceType::Tablet;
        d2.trustState = TrustState::Revoked;
        d2.preferredTransport = TransportType::IosUsb;
        QString id2;
        QVERIFY(reg.addDevice(d2, &id2).isOk());

        controller.deviceModel()->refresh();

        // Load Main.qml with both deviceController and trayController
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("deviceController"), &controller);
        engine.rootContext()->setContextProperty(QStringLiteral("trayController"), &tray);
        engine.loadFromModule(QStringLiteral("Zethropol.DeviceCenter"), QStringLiteral("Main"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);

        // Switch to Interaction Center workspace
        win->setProperty("activeWorkspace", QStringLiteral("interaction"));
        QCoreApplication::processEvents();

        auto *center = win->findChild<QQuickItem *>(QStringLiteral("deviceInteractionCenter"));
        auto *filePanel = win->findChild<QQuickItem *>(QStringLiteral("fileSharingPanel"));
        auto *notifPanel = win->findChild<QQuickItem *>(QStringLiteral("unifiedNotificationsPanel"));
        auto *clipPanel = win->findChild<QQuickItem *>(QStringLiteral("clipboardSyncPanel"));
        QVERIFY(center != nullptr && center->isVisible());
        QVERIFY(filePanel != nullptr && filePanel->isVisible());
        QVERIFY(notifPanel != nullptr && notifPanel->isVisible());
        QVERIFY(clipPanel != nullptr && clipPanel->isVisible());

        // Test narrow (680x460) and wide (1280x800) window sizes without warnings or collapse
        win->resize(680, 460);
        QCoreApplication::processEvents();
        QVERIFY(center->width() > 0 && center->height() > 0);
        win->resize(1280, 800);
        QCoreApplication::processEvents();
        QVERIFY(center->width() > 0 && center->height() > 0);

        // Notification sync across UnifiedNotificationsPanel, NotificationCenterDialog, and TrayController
        NotificationEvent secEv;
        secEv.deviceId = id1;
        secEv.category = NotificationCategory::Security;
        secEv.severity = NotificationSeverity::Critical;
        secEv.title = QStringLiteral("Bütünleşik Güvenlik Olayı");
        const auto pub = controller.notificationService()->publish(secEv);

        QCOMPARE(controller.unreadNotificationCount(), 1);
        QCOMPARE(controller.notificationModel()->rowCount(), 1);
        QCOMPARE(controller.interactionNotificationModel()->rowCount(), 1);
        QCOMPARE(trayAdapter.lastState().unreadCount, 1);
        QVERIFY(trayAdapter.lastState().hasCritical);

        // View-only filter on interactionNotificationModel does NOT affect Tray or NotificationCenterDialog
        controller.interactionNotificationModel()->setDeviceIdsFilter({id2});
        QCOMPARE(controller.interactionNotificationModel()->rowCount(), 0);
        QCOMPARE(controller.notificationModel()->rowCount(), 1);
        QCOMPARE(trayAdapter.lastState().unreadCount, 1);

        // Normal clear cannot remove security event
        controller.clearNormalNotificationHistory();
        QCOMPARE(controller.notificationService()->history().securityEvents().size(), 1);

        // Toggle read syncs across all views and TrayController
        QVERIFY(controller.toggleNotificationRead(pub.event.eventId));
        QCOMPARE(controller.unreadNotificationCount(), 0);
        QCOMPARE(trayAdapter.lastState().unreadCount, 0);

        // C++ layer clipboard security enforcement (bypassing QML completely)
        auto *clipMgr = controller.clipboardSyncManager();
        QVERIFY(clipMgr != nullptr);
        QVERIFY(!clipMgr->isEnabled());
        QVERIFY(!clipMgr->isListeningClipboard());
        QMimeData mime;
        mime.setText(QStringLiteral("bypass-attempt"));
        QVERIFY(clipMgr->handleLocalMimeData(&mime).isEmpty());
        // No real mobile clipboard adapter registered => explicitly unsupported
        QString reason;
        QVERIFY(!clipMgr->isDeviceEligible(id1, &reason));
        QVERIFY(reason.contains(QStringLiteral("Desteklenmiyor")));

        // Clean full quit via TrayController shuts down tray, connections, and clipboard safely
        QSignalSpy quitSpy(&tray, &TrayController::fullQuitReady);
        QCOMPARE(tray.requestFullQuit(), true);
        QCOMPARE(quitSpy.count(), 1);
        QVERIFY(!tray.isTrayRegistered());
        QVERIFY(!clipMgr->isListeningClipboard());
    }

    void qrInvitationCopyMatchesQrImageAndRejectsAfterCancel()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry registry(dir.path());
        ConnectionManager connMgr(&registry);
        DeviceCenterController controller(&registry, &connMgr);

        const QVariantMap session = controller.startQrPairing(QStringLiteral("kdeconnect"));
        const QString qrPayload = session.value(QStringLiteral("qrPayload")).toString();
        const QString sessionId = session.value(QStringLiteral("sessionId")).toString();
        QVERIFY(qrPayload.startsWith(QStringLiteral("zethropol-pair://v1?")));
        QVERIFY(session.value(QStringLiteral("expiresAtEpoch")).toLongLong() > 0);
        QCOMPARE(session.value(QStringLiteral("isExpired")).toBool(), false);

        // QR image source and copied link must reference the exact same invitation payload
        const QString imageSource = controller.qrCodeImageSource(qrPayload);
        QVERIFY(imageSource.startsWith(QStringLiteral("image://qr/")));
        const QString encodedPart = imageSource.mid(QStringLiteral("image://qr/").size());
        const QString decodedFromQrSource = QUrl::fromPercentEncoding(encodedPart.toUtf8());
        QCOMPARE(decodedFromQrSource, qrPayload);

        // Explicit copy copies the complete, unmodified invitation link
        QVERIFY(controller.copyActiveQrInvitationToClipboard());
        QClipboard *clipboard = QGuiApplication::clipboard();
        QVERIFY(clipboard != nullptr);
        QCOMPARE(clipboard->text(QClipboard::Clipboard), qrPayload);

        // After cancelling the session, copying must be rejected
        QVERIFY(controller.cancelPairing(sessionId));
        QCOMPARE(controller.copyActiveQrInvitationToClipboard(), false);
    }

    void stage15AgentQrInvitationGeneratesRealQrAndMatchesServerPin()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry registry(dir.path());
        ConnectionManager connMgr(&registry);
        DeviceCenterController controller(&registry, &connMgr);

        agent::AgentIdentityStore idStore(dir.path());
        QVERIFY(idStore.ensureOrLoad().isOk());
        agent::AgentTlsServer tlsServer;
        QVERIFY(tlsServer.startListening(QHostAddress::LocalHost, 0));

        controller.attachAgentServer(&idStore, &tlsServer);
        const QVariantMap session = controller.startQrPairing(QStringLiteral("agent_tls13"));
        const QString qrUri = session.value(QStringLiteral("qrPayload")).toString();

        // Must be Stage 1.5 format (sid, sec, exp, did, ep, fp, n, cap), NOT legacy tr/pk/nonce
        QVERIFY(qrUri.startsWith(QStringLiteral("zethropol-pair://v1?")));
        QVERIFY(qrUri.contains(QStringLiteral("sec=")));
        QVERIFY(qrUri.contains(QStringLiteral("did=")));
        QVERIFY(qrUri.contains(QStringLiteral("fp=")));
        QVERIFY(qrUri.contains(QStringLiteral("&n=")));
        QVERIFY(!qrUri.contains(QStringLiteral("&tr=")));
        QVERIFY(!qrUri.contains(QStringLiteral("&pk=")));

        // Must render a real non-null QR image when qrencode is available
        if (QrCodeImageProvider::isBackendAvailable()) {
            const QImage qrImg = QrCodeImageProvider::renderPayload(qrUri, 240);
            QVERIFY(!qrImg.isNull());
            QVERIFY(qrImg.width() >= 100);
        }

        // Copy must copy the exact Stage 1.5 URI
        QVERIFY(controller.copyActiveQrInvitationToClipboard());
        QCOMPARE(QGuiApplication::clipboard()->text(QClipboard::Clipboard), qrUri);

        // Verify diagnostic stages and real TCP reachability on the listening port
        agent::AgentTlsServer lanServer;
        QSignalSpy stageSpy(&lanServer, &agent::AgentTlsServer::diagnosticStageChanged);
        QVERIFY(lanServer.startListening(QHostAddress::AnyIPv4, 0));
        QVERIFY(lanServer.isListening());
        QVERIFY(lanServer.serverPort() > 0);
        QVERIFY(stageSpy.count() >= 2);
        QCOMPARE(stageSpy.at(0).at(0).toString(), QStringLiteral("SERVER_STARTING"));
        QCOMPARE(stageSpy.at(1).at(0).toString(), QStringLiteral("SERVER_LISTENING"));

        QTcpSocket validTcp;
        validTcp.connectToHost(QHostAddress::LocalHost, lanServer.serverPort());
        QVERIFY(validTcp.waitForConnected(2000));
        validTcp.disconnectFromHost();

        // Before cryptographic handshake completes, SAS is empty and local confirm cannot establish trust
        QCOMPARE(session.value(QStringLiteral("mutualAuthVerified")).toBool(), false);
        QVERIFY(session.value(QStringLiteral("sasCode")).toString().isEmpty());
        QCOMPARE(controller.confirmPairingLocal(session.value(QStringLiteral("sessionId")).toString()), false);
        QCOMPARE(controller.activePairingSession().value(QStringLiteral("completed")).toBool(), false);

        // Local rejection cancels the session safely without creating a Trusted device
        QVERIFY(controller.rejectPairingLocal(session.value(QStringLiteral("sessionId")).toString()));
        QCOMPARE(controller.activePairingSession().value(QStringLiteral("cancelled")).toBool(), true);
        QCOMPARE(controller.activePairingSession().value(QStringLiteral("completed")).toBool(), false);
        QCOMPARE(registry.devices().size(), 0);

        lanServer.stop();
        tlsServer.stop();
    }

    void mergeKdeConnectIntoTrustedAgentRecordAndUnlinkPreservesSecurity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry registry(dir.path());
        ConnectionManager connMgr(&registry);
        DeviceCenterController controller(&registry, &connMgr);

        // 1. Create Untrusted KDE Connect record ("Galaxy A04s")
        DeviceRecord kdeRec;
        kdeRec.displayName = QStringLiteral("Galaxy A04s");
        kdeRec.type = DeviceType::Phone;
        kdeRec.trustState = TrustState::Untrusted;
        kdeRec.preferredTransport = TransportType::KdeConnect;
        DeviceConnectionInfo kdeConn;
        kdeConn.transport = TransportType::KdeConnect;
        kdeConn.transportDeviceId = QStringLiteral("a0cf73ada12248e386e1e87c741f0a50");
        kdeConn.endpointLabel = QStringLiteral("KDE Connect LAN");
        kdeRec.connections.append(kdeConn);
        QString kdeDevId;
        QVERIFY(registry.addDevice(kdeRec, &kdeDevId).isOk());

        // 2. Create Trusted Android Agent record ("Lotus Medius") with P-256 SPKI + client_device_id
        DeviceRecord agentRec;
        agentRec.displayName = QStringLiteral("Lotus Medius");
        agentRec.type = DeviceType::Phone;
        agentRec.platform = DevicePlatform::Android;
        agentRec.trustState = TrustState::Trusted;
        agentRec.verifiedFingerprint = QStringLiteral("fp_verified_agent");
        agentRec.identityEvidences.append({
            IdentityEvidenceTier::TrustedUnique,
            QStringLiteral("agent_client_device_id"),
            QStringLiteral("22222222-2222-4222-8222-222222222222"),
            QStringLiteral("zethropol_agent_v1"),
            QDateTime::currentDateTimeUtc()
        });
        QString agentDevId;
        QVERIFY(registry.addDevice(agentRec, &agentDevId).isOk());
        QVERIFY(registry.grantPermission(agentDevId, Capability::Notifications).isOk());

        // Simulate active Agent session on agentDevId and focus/selection on kdeDevId
        const QByteArray agentSess(16, '\x77');
        connMgr.setAgentSessionConnected(agentDevId, agentSess);
        controller.setFocusedDeviceId(kdeDevId);
        controller.deviceModel()->refresh();
        controller.deviceModel()->toggleSelection(kdeDevId);

        // 3. Reject without explicit user confirmation
        const QVariantMap noConf = controller.linkExistingKdeConnectToDevice(kdeDevId, agentDevId, false, false);
        QCOMPARE(noConf.value(QStringLiteral("ok")).toBool(), false);
        QCOMPARE(registry.count(), 2);

        // 4. Reject while active transfer is running on source
        connMgr.setActiveTransfer(kdeDevId, true);
        const QVariantMap activeXfer = controller.linkExistingKdeConnectToDevice(kdeDevId, agentDevId, false, true);
        QCOMPARE(activeXfer.value(QStringLiteral("ok")).toBool(), false);
        connMgr.setActiveTransfer(kdeDevId, false);

        // 5. Merge with updateDisplayName=true -> single record, Trusted & Agent session preserved, focus migrated
        const QVariantMap merged = controller.linkExistingKdeConnectToDevice(kdeDevId, agentDevId, true, true);
        QCOMPARE(merged.value(QStringLiteral("ok")).toBool(), true);
        QCOMPARE(merged.value(QStringLiteral("sourceRemoved")).toBool(), true);
        QCOMPARE(registry.count(), 1);
        QCOMPARE(controller.focusedDeviceId(), agentDevId);
        QVERIFY(connMgr.isAgentSessionConnected(agentDevId));

        const auto unified = registry.findByDeviceId(agentDevId);
        QVERIFY(unified.has_value());
        QCOMPARE(unified->displayName, QStringLiteral("Galaxy A04s"));
        QCOMPARE(unified->trustState, TrustState::Trusted);
        QCOMPARE(unified->verifiedFingerprint, QStringLiteral("fp_verified_agent"));
        QVERIFY(unified->permissions.notifications);
        QCOMPARE(unified->connections.size(), 1);
        QCOMPARE(unified->connections.first().transport, TransportType::KdeConnect);

        // 6. Reload from disk -> single record with both identities preserved
        DeviceRegistry reloaded(dir.path());
        QVERIFY(reloaded.reload().isOk());
        QCOMPARE(reloaded.count(), 1);
        QCOMPARE(reloaded.devices().first().displayName, QStringLiteral("Galaxy A04s"));
        QCOMPARE(reloaded.devices().first().trustState, TrustState::Trusted);

        // 7. Unlink KDE Connect -> Agent Trusted & active session remain untouched
        QVERIFY(controller.unlinkKdeConnectTransport(agentDevId));
        const auto afterUnlink = registry.findByDeviceId(agentDevId);
        QVERIFY(afterUnlink.has_value());
        QVERIFY(afterUnlink->connections.isEmpty());
        QCOMPARE(afterUnlink->trustState, TrustState::Trusted);
        QVERIFY(connMgr.isAgentSessionConnected(agentDevId));
    }

    void deviceListModelReflectsAgentOnlineAndIndependentTransports()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry registry(dir.path());
        ConnectionManager connMgr(&registry);
        DeviceCenterController controller(&registry, &connMgr);

        DeviceRecord rec;
        rec.displayName = QStringLiteral("Galaxy A04s");
        rec.type = DeviceType::Phone;
        rec.platform = DevicePlatform::Android;
        rec.trustState = TrustState::Trusted;
        rec.preferredTransport = TransportType::KdeConnect;
        QString devId;
        QVERIFY(registry.addDevice(rec, &devId).isOk());

        auto *model = controller.deviceModel();
        model->refresh();
        QCOMPARE(model->rowCount(), 1);
        const QModelIndex idx = model->index(0, 0);

        // 1. Trusted Android Agent device starts offline
        QCOMPARE(model->data(idx, DeviceListModel::IsOnlineRole).toBool(), false);
        QCOMPARE(model->data(idx, DeviceListModel::ConnectionStateRole).toString(), QStringLiteral("Bağlı Değil"));

        // 2. After setAgentSessionConnected -> IsOnlineRole == true & ConnectionStateRole == "Bağlı"
        const QByteArray sess(16, '\x55');
        connMgr.setAgentSessionConnected(devId, sess);
        QCOMPARE(model->data(idx, DeviceListModel::IsOnlineRole).toBool(), true);
        QCOMPARE(model->data(idx, DeviceListModel::ConnectionStateRole).toString(), QStringLiteral("Bağlı"));

        // 3. After setAgentSessionDisconnected with no other transport -> offline
        connMgr.setAgentSessionDisconnected(devId, sess);
        QCOMPARE(model->data(idx, DeviceListModel::IsOnlineRole).toBool(), false);
        QCOMPARE(model->data(idx, DeviceListModel::ConnectionStateRole).toString(), QStringLiteral("Bağlı Değil"));
    }
};

QTEST_MAIN(DeviceCenterInteractionTest)
#include "DeviceCenterInteractionTest.moc"
