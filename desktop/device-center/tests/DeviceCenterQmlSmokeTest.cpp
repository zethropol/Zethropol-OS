#include "core/DeviceRegistry.h"
#include "transports/ConnectionManager.h"
#include "ui/DeviceCenterController.h"
#include "ui/QrCodeImageProvider.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol OS"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("Zethropol Device Center"));
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void modelControllerAndAdaptiveQmlViewsWorkEndToEnd()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DeviceRegistry reg(dir.path());
        ConnectionManager mgr(&reg);
        DeviceCenterController controller(&reg, &mgr);

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("qr"), new QrCodeImageProvider());
        engine.rootContext()->setContextProperty(QStringLiteral("deviceController"), &controller);
        engine.loadFromModule(QStringLiteral("Zethropol.DeviceCenter"), QStringLiteral("Main"));
        QCOMPARE(engine.rootObjects().size(), 1);

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);

        // 0 devices -> emptyStateView visible
        auto *emptyView = win->findChild<QQuickItem *>(QStringLiteral("emptyStateView"));
        auto *multiGrid = win->findChild<QQuickItem *>(QStringLiteral("multiDeviceGrid"));
        QVERIFY(emptyView != nullptr);
        QVERIFY(multiGrid != nullptr);
        QCOMPARE(emptyView->isVisible(), true);
        QCOMPARE(multiGrid->isVisible(), false);

        // Transfer tab is now enabled (Stage 5)
        auto *navTransfer = win->findChild<QQuickItem *>(QStringLiteral("navTransferBtn"));
        QVERIFY(navTransfer != nullptr);
        QCOMPARE(navTransfer->isEnabled(), true);

        // 1 device -> singleDeviceView visible
        DeviceRecord d1;
        d1.displayName = QStringLiteral("Samsung A04S");
        d1.type = DeviceType::Phone;
        d1.preferredTransport = TransportType::KdeConnect;
        QString id1;
        QVERIFY(reg.addDevice(d1, &id1).isOk());
        controller.deviceModel()->refresh();
        QCoreApplication::processEvents();

        QCOMPARE(controller.deviceModel()->rowCount(), 1);
        auto *singleView = win->findChild<QQuickItem *>(QStringLiteral("singleDeviceView"));
        QVERIFY(singleView != nullptr);
        QCOMPARE(singleView->isVisible(), true);
        QCOMPARE(emptyView->isVisible(), false);
        QCOMPARE(multiGrid->isVisible(), false);

        // Auto mode adapts to small window size even with 1 device
        win->setProperty("width", 700);
        win->setProperty("height", 470);
        QCoreApplication::processEvents();
        QCOMPARE(singleView->isVisible(), false);
        QCOMPARE(multiGrid->isVisible(), true);

        win->setProperty("width", 960);
        win->setProperty("height", 620);
        QCoreApplication::processEvents();
        QCOMPARE(singleView->isVisible(), true);
        QCOMPARE(multiGrid->isVisible(), false);

        // Under offscreen/software render, 3D viewport safely shows fallback and loader stays inactive
        QCOMPARE(controller.quick3dAvailable(), false);
        auto findVisualItem = [](QQuickItem *rootItem, const QString &name) -> QQuickItem * {
            QList<QQuickItem *> stack{rootItem};
            while (!stack.isEmpty()) {
                QQuickItem *cur = stack.takeLast();
                if (!cur) continue;
                if (cur->objectName() == name) return cur;
                for (QQuickItem *ch : cur->childItems()) stack.append(ch);
            }
            return nullptr;
        };
        auto *viewport3d = findVisualItem(singleView, QStringLiteral("device3DViewport"));
        auto *fallback3d = findVisualItem(singleView, QStringLiteral("device3DFallback"));
        auto *loader3d = findVisualItem(singleView, QStringLiteral("device3DSceneLoader"));
        QVERIFY(viewport3d != nullptr);
        QVERIFY(fallback3d != nullptr);
        QVERIFY(loader3d != nullptr);
        QCOMPARE(fallback3d->isVisible(), true);
        QCOMPARE(loader3d->property("active").toBool(), false);

        // Manual Compact mode works even with 1 device
        QVERIFY(controller.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("compact")));
        QCoreApplication::processEvents();
        QCOMPARE(multiGrid->isVisible(), true);
        QCOMPARE(singleView->isVisible(), false);

        // Restore Auto mode
        QVERIFY(controller.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("auto")));
        QCoreApplication::processEvents();
        QCOMPARE(singleView->isVisible(), true);

        // Controller operations: transport change, permission grant/revoke, unsupported error
        QVERIFY(controller.setPreferredTransport(id1, QStringLiteral("tailscale")));
        QCOMPARE(reg.findByDeviceId(id1)->preferredTransport, TransportType::Tailscale);

        QVERIFY(controller.grantPermission(id1, QStringLiteral("notifications")));
        QVERIFY(PermissionPolicy::isGranted(reg.findByDeviceId(id1)->permissions, Capability::Notifications));
        QVERIFY(controller.revokePermission(id1, QStringLiteral("notifications")));
        QVERIFY(!PermissionPolicy::isGranted(reg.findByDeviceId(id1)->permissions, Capability::Notifications));

        // Unsupported capability sets errorBanner
        QVERIFY(!controller.grantPermission(id1, QStringLiteral("screen_mirroring")));
        QVERIFY(!controller.lastError().isEmpty());
        auto *errorBanner = win->findChild<QQuickItem *>(QStringLiteral("errorBanner"));
        QVERIFY(errorBanner != nullptr);
        QCOMPARE(errorBanner->isVisible(), true);
        controller.clearError();
        QCOMPARE(errorBanner->isVisible(), false);

        // 2+ devices -> multiDeviceGrid visible + multi-select works
        DeviceRecord d2;
        d2.displayName = QStringLiteral("Lenovo G50-80");
        d2.type = DeviceType::Laptop;
        QString id2;
        QVERIFY(reg.addDevice(d2, &id2).isOk());
        controller.deviceModel()->refresh();
        QCoreApplication::processEvents();

        QCOMPARE(controller.deviceModel()->rowCount(), 2);
        QCOMPARE(multiGrid->isVisible(), true);
        QCOMPARE(singleView->isVisible(), false);

        // Manual Detailed mode with 2 devices works and does not revert to auto
        QVERIFY(controller.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("detailed")));
        QCoreApplication::processEvents();
        QCOMPARE(singleView->isVisible(), true);
        QCOMPARE(multiGrid->isVisible(), false);
        QCOMPARE(controller.workspaceLayoutModel()->viewModeString(), QStringLiteral("detailed"));

        // Manual Compact mode produces denser, smaller cards than Auto mode
        QVERIFY(controller.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("auto")));
        QCoreApplication::processEvents();
        QCOMPARE(multiGrid->isVisible(), true);
        const qreal autoCellHeight = multiGrid->property("cellHeight").toReal();

        QVERIFY(controller.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("compact")));
        QCoreApplication::processEvents();
        QCOMPARE(multiGrid->isVisible(), true);
        QCOMPARE(singleView->isVisible(), false);
        const qreal compactCellHeight = multiGrid->property("cellHeight").toReal();
        QVERIFY(compactCellHeight < autoCellHeight);

        QVERIFY(controller.workspaceLayoutModel()->setViewModeFromQml(QStringLiteral("auto")));
        QCoreApplication::processEvents();
        QCOMPARE(multiGrid->isVisible(), true);

        controller.deviceModel()->toggleSelection(id1);
        controller.deviceModel()->toggleSelection(id2);
        QCOMPARE(controller.deviceModel()->selectedCount(), 2);
        QVERIFY(controller.deviceModel()->isSelected(id1));
        QVERIFY(controller.deviceModel()->isSelected(id2));

        controller.deviceModel()->clearSelection();
        QCOMPARE(controller.deviceModel()->selectedCount(), 0);

        // Stage 4: Rename device nickname & verify persistence without changing deviceId
        QVERIFY(controller.renameDevice(id1, QStringLiteral("Erkan A04S")));
        QCOMPARE(reg.findByDeviceId(id1)->displayName, QStringLiteral("Erkan A04S"));
        QVERIFY(!controller.renameDevice(id1, QStringLiteral("   ")));

        // Unsupported telemetry fields honestly report "Desteklenmiyor"
        const QVariantMap emptyTel = controller.deviceTelemetry(id1);
        QCOMPARE(emptyTel.value(QStringLiteral("hasData")).toBool(), false);
        QCOMPARE(emptyTel.value(QStringLiteral("battery")).toString(), QStringLiteral("Desteklenmiyor"));
        QCOMPARE(emptyTel.value(QStringLiteral("storage")).toString(), QStringLiteral("Desteklenmiyor"));
        QCOMPARE(emptyTel.value(QStringLiteral("performance")).toString(), QStringLiteral("Desteklenmiyor"));

        // Real telemetry snapshot + offline stale flag + per-device isolation
        DeviceTelemetrySnapshot snap;
        snap.manufacturer = QStringLiteral("Samsung");
        snap.model = QStringLiteral("SM-A047F");
        snap.osName = QStringLiteral("Android");
        snap.osVersion = QStringLiteral("14");
        snap.batteryPercent = 82;
        snap.batteryChargingKnown = true;
        snap.batteryCharging = true;
        snap.source = QStringLiteral("adb");
        controller.updateDeviceTelemetry(id1, snap);

        const QVariantMap tel1 = controller.deviceTelemetry(id1);
        QCOMPARE(tel1.value(QStringLiteral("hasData")).toBool(), true);
        QCOMPARE(tel1.value(QStringLiteral("isStale")).toBool(), true); // offline -> marked stale
        QCOMPARE(tel1.value(QStringLiteral("battery")).toString(), QStringLiteral("%82 (Şarj oluyor)"));
        QCOMPARE(tel1.value(QStringLiteral("model")).toString(), QStringLiteral("SM-A047F"));
        // Device 2 telemetry remains completely isolated
        QCOMPARE(controller.deviceTelemetry(id2).value(QStringLiteral("hasData")).toBool(), false);

        // Multi-device focus switching
        controller.setFocusedDeviceId(id2);
        QCOMPARE(controller.focusedDeviceId(), id2);

        // Stage 9.3: Notification Center, Export Dialog, and Toast Overlay QML loading
        auto *navNotifBtn = win->findChild<QQuickItem *>(QStringLiteral("navNotificationsBtn"));
        auto *notifCenter = win->findChild<QObject *>(QStringLiteral("notificationCenterDialog"));
        auto *notifExport = win->findChild<QObject *>(QStringLiteral("notificationExportDialog"));
        auto *toastOverlay = win->findChild<QQuickItem *>(QStringLiteral("notificationToastOverlay"));
        QVERIFY(navNotifBtn != nullptr);
        QVERIFY(notifCenter != nullptr);
        QVERIFY(notifExport != nullptr);
        QVERIFY(toastOverlay != nullptr);
        QVERIFY(controller.notificationService() != nullptr);
        QVERIFY(controller.notificationModel() != nullptr);
        QVERIFY(controller.toastModel() != nullptr);

        // Stage 10.2: Device Interaction Center workspace, tab switching, multi-selection, and Single-Active-View3D rule
        auto *navInteractionBtn = win->findChild<QQuickItem *>(QStringLiteral("navInteractionBtn"));
        auto *devicesContainer = win->findChild<QQuickItem *>(QStringLiteral("devicesWorkspaceContainer"));
        auto *interactionCenter = win->findChild<QQuickItem *>(QStringLiteral("deviceInteractionCenter"));
        auto *interactionWorkspace = win->findChild<QQuickItem *>(QStringLiteral("interactionDeviceWorkspace"));
        auto *filePanel = win->findChild<QQuickItem *>(QStringLiteral("fileSharingPanel"));
        auto *notifPanel = win->findChild<QQuickItem *>(QStringLiteral("unifiedNotificationsPanel"));
        auto *clipPanel = win->findChild<QQuickItem *>(QStringLiteral("clipboardSyncPanel"));
        QVERIFY(navInteractionBtn != nullptr);
        QVERIFY(devicesContainer != nullptr);
        QVERIFY(interactionCenter != nullptr);
        QVERIFY(interactionWorkspace != nullptr);
        QVERIFY(filePanel != nullptr);
        QVERIFY(notifPanel != nullptr);
        QVERIFY(clipPanel != nullptr);
        QCOMPARE(controller.clipboardSyncEnabled(), false);

        // Default tab is "devices"; Interaction Center is hidden and workspaceActive == false
        QCOMPARE(win->property("activeWorkspace").toString(), QStringLiteral("devices"));
        QCOMPARE(devicesContainer->isVisible(), true);
        QCOMPARE(interactionCenter->isVisible(), false);
        QCOMPARE(interactionCenter->property("workspaceActive").toBool(), false);

        // Multi-selection persists across Devices <-> Interaction tab switching
        controller.deviceModel()->toggleSelection(id1);
        controller.deviceModel()->toggleSelection(id2);
        QCOMPARE(controller.deviceModel()->selectedCount(), 2);

        win->setProperty("activeWorkspace", QStringLiteral("interaction"));
        QCoreApplication::processEvents();
        QCOMPARE(devicesContainer->isVisible(), false);
        QCOMPARE(interactionCenter->isVisible(), true);
        QCOMPARE(controller.deviceModel()->selectedCount(), 2);

        // Verify at most ONE primary card and at most ONE active 3D viewport (0 under offscreen/software fallback)
        QList<QQuickItem *> cards;
        {
            QList<QQuickItem *> stack{interactionWorkspace};
            while (!stack.isEmpty()) {
                QQuickItem *cur = stack.takeLast();
                if (!cur) continue;
                if (cur->objectName() == QLatin1String("interactionDeviceCard")) {
                    cards.append(cur);
                }
                for (QQuickItem *ch : cur->childItems()) stack.append(ch);
            }
        }
        QCOMPARE(cards.size(), 2);
        int primaryCount = 0;
        int active3dCount = 0;
        for (QQuickItem *c : cards) {
            if (c->property("isPrimary").toBool()) ++primaryCount;
            if (c->property("allow3D").toBool()) ++active3dCount;
        }
        QCOMPARE(primaryCount, 1);
        QCOMPARE(active3dCount, 0); // offscreen/software => 2D fallback guaranteed

        // Switch primary focus to id1 -> exactly 1 primary card moves cleanly
        controller.setFocusedDeviceId(id1);
        QCoreApplication::processEvents();
        QCOMPARE(interactionWorkspace->property("primaryDeviceId").toString(), id1);

        // Stage 13: Responsive layout verification across small / medium (986x669) / wide window sizes
        auto *interactionPanelsGrid = interactionCenter->findChild<QQuickItem *>(QStringLiteral("interactionPanelsGrid"));
        auto *interactionScrollArea = interactionCenter->findChild<QQuickItem *>(QStringLiteral("interactionScrollArea"));
        QVERIFY(interactionPanelsGrid != nullptr);
        QVERIFY(interactionScrollArea != nullptr);

        win->setProperty("width", 700);
        win->setProperty("height", 520);
        QCoreApplication::processEvents();
        QCOMPARE(interactionCenter->property("panelColumns").toInt(), 1);
        QVERIFY(interactionScrollArea->property("contentWidth").toReal() <= interactionScrollArea->width() + 1.0);

        win->setProperty("width", 986);
        win->setProperty("height", 669);
        QCoreApplication::processEvents();
        QCOMPARE(interactionCenter->property("panelColumns").toInt(), 2);
        QVERIFY(interactionScrollArea->property("contentWidth").toReal() <= interactionScrollArea->width() + 1.0);

        win->setProperty("width", 1360);
        win->setProperty("height", 820);
        QCoreApplication::processEvents();
        QCOMPARE(interactionCenter->property("panelColumns").toInt(), 3);
        QVERIFY(interactionScrollArea->property("contentWidth").toReal() <= interactionScrollArea->width() + 1.0);

        // Switch back to Devices tab -> selection preserved, Interaction Center 3D inactive
        win->setProperty("activeWorkspace", QStringLiteral("devices"));
        QCoreApplication::processEvents();
        QCOMPARE(interactionCenter->isVisible(), false);
        QCOMPARE(interactionCenter->property("workspaceActive").toBool(), false);
        QCOMPARE(controller.deviceModel()->selectedCount(), 2);

        // Two-device balanced compact grid: 2 devices -> 2 balanced columns (not squeezed to left)
        QCOMPARE(multiGrid->property("adaptiveCols").toInt(), 2);

        // Stage 11.3: Security Center workspace, detail dialog & isolated securityEventsModel
        auto *navSecurityBtn = win->findChild<QQuickItem *>(QStringLiteral("navSecurityBtn"));
        auto *securityView = win->findChild<QQuickItem *>(QStringLiteral("securityCenterView"));
        auto *secDetailDlg = win->findChild<QObject *>(QStringLiteral("securityEventDetailDialog"));
        QVERIFY(navSecurityBtn != nullptr);
        QVERIFY(securityView != nullptr);
        QVERIFY(secDetailDlg != nullptr);
        QVERIFY(controller.securityEventsModel() != nullptr);
        QCOMPARE(controller.securityEventsModel()->securityOnly(), true);

        win->setProperty("activeWorkspace", QStringLiteral("security"));
        QCoreApplication::processEvents();
        QCOMPARE(securityView->isVisible(), true);
        QCOMPARE(devicesContainer->isVisible(), false);
        QCOMPARE(interactionCenter->isVisible(), false);

        // Stage 11.5: Activity History view, Timeline/List mode toggle, Detail & Export dialogs
        auto *navHistoryBtn = win->findChild<QQuickItem *>(QStringLiteral("navHistoryBtn"));
        auto *historyView = win->findChild<QQuickItem *>(QStringLiteral("activityHistoryView"));
        auto *histDetail = win->findChild<QObject *>(QStringLiteral("activityDetailDialog"));
        auto *histExport = win->findChild<QObject *>(QStringLiteral("activityExportDialog"));
        QVERIFY(navHistoryBtn != nullptr);
        QVERIFY(historyView != nullptr);
        QVERIFY(histDetail != nullptr);
        QVERIFY(histExport != nullptr);
        QVERIFY(controller.activityHistoryModel() != nullptr);

        win->setProperty("activeWorkspace", QStringLiteral("history"));
        QCoreApplication::processEvents();
        QCOMPARE(historyView->isVisible(), true);
        QCOMPARE(securityView->isVisible(), false);
        QCOMPARE(historyView->property("viewMode").toString(), QStringLiteral("timeline"));
        historyView->setProperty("viewMode", QStringLiteral("list"));
        QCoreApplication::processEvents();
        QCOMPARE(historyView->property("viewMode").toString(), QStringLiteral("list"));

        // Stage 12.3: Central Settings View & Reset Confirmation Dialog
        auto *navSettingsBtn = win->findChild<QQuickItem *>(QStringLiteral("navSettingsBtn"));
        auto *settingsView = win->findChild<QQuickItem *>(QStringLiteral("settingsView"));
        auto *resetDlg = win->findChild<QObject *>(QStringLiteral("settingsResetConfirmDialog"));
        QVERIFY(navSettingsBtn != nullptr);
        QVERIFY(settingsView != nullptr);
        QVERIFY(resetDlg != nullptr);

        win->setProperty("activeWorkspace", QStringLiteral("settings"));
        QCoreApplication::processEvents();
        QCOMPARE(settingsView->isVisible(), true);
        QCOMPARE(historyView->isVisible(), false);
        settingsView->setProperty("activeCategory", 5); // Performance & Monitoring
        QCoreApplication::processEvents();
        QCOMPARE(settingsView->property("activeCategory").toInt(), 5);

        // Stage 13.1 Fix: Responsive toolbar never overflows at narrow (680), medium (900), or wide (1280) widths
        auto *topNavBar = win->findChild<QQuickItem *>(QStringLiteral("topNavBar"));
        auto *addBtn = win->findChild<QQuickItem *>(QStringLiteral("addDeviceButton"));
        auto *scanBtn = win->findChild<QQuickItem *>(QStringLiteral("scanButton"));
        QVERIFY(topNavBar != nullptr && addBtn != nullptr && scanBtn != nullptr);
        for (int w : {680, 900, 1280}) {
            win->resize(w, 620);
            QCoreApplication::processEvents();
            QVERIFY2(addBtn->x() + addBtn->width() <= topNavBar->width(),
                     qPrintable(QStringLiteral("addDeviceButton overflowed at width %1").arg(w)));
            QVERIFY2(scanBtn->x() + scanBtn->width() <= topNavBar->width(),
                     qPrintable(QStringLiteral("scanButton overflowed at width %1").arg(w)));
            // Verify main navigation stays strictly horizontal (all 7 buttons share identical y)
            auto *navRow = win->findChild<QQuickItem *>(QStringLiteral("navGroupSections"));
            QVERIFY(navRow != nullptr);
            const auto *firstNav = win->findChild<QQuickItem *>(QStringLiteral("navDevicesBtn"));
            const auto *lastNav = win->findChild<QQuickItem *>(QStringLiteral("navSettingsBtn"));
            QVERIFY(firstNav != nullptr && lastNav != nullptr);
            QCOMPARE(firstNav->y(), lastNav->y());
            QVERIFY(navRow->width() <= topNavBar->width());
        }

        // Stage 13.2: Discovered Unmatched Endpoints panel present in Devices workspace
        win->setProperty("activeWorkspace", QStringLiteral("devices"));
        QCoreApplication::processEvents();
        auto *discPanel = win->findChild<QQuickItem *>(QStringLiteral("discoveredEndpointsPanel"));
        auto *linkDlg = win->findChild<QObject *>(QStringLiteral("confirmLinkKdeConnectDialog"));
        QVERIFY(discPanel != nullptr);
        QVERIFY(linkDlg != nullptr);
        QCOMPARE(discPanel->isVisible(), true);

        // Stage 13.2 (B & C): Android Agent honest notice + real QR image component
        auto *agentLbl = win->findChild<QObject *>(QStringLiteral("androidAgentRequirementLabel"));
        QVERIFY(agentLbl != nullptr);
        const QString agentText = agentLbl->property("text").toString();
        QVERIFY(!agentText.contains(QStringLiteral("henüz geliştirilmemiştir")));
        QVERIFY(!agentText.contains(QStringLiteral("X25519")));
        QVERIFY(agentText.contains(QStringLiteral("TLS 1.3")));
        QVERIFY(agentText.contains(QStringLiteral("P-256")));
        QVERIFY(agentText.contains(QStringLiteral("SAS")));
        QVERIFY(agentText.contains(QStringLiteral("KDE Connect")));

        // Stage 2.4.27: Visible merge trigger button and user-confirmed dialog defaults
        auto *openLinkBtn = win->findChild<QObject *>(QStringLiteral("openLinkKdeConnectButton"));
        QVERIFY(openLinkBtn != nullptr);
        QCOMPARE(openLinkBtn->property("visible").toBool(), true);
        QCOMPARE(openLinkBtn->property("enabled").toBool(), true);

        auto *mergeKdeDlg = win->findChild<QObject *>(QStringLiteral("linkKdeConnectDialog"));
        QVERIFY(mergeKdeDlg != nullptr);
        auto *confirmCheck = win->findChild<QObject *>(QStringLiteral("linkPhysicalDeviceConfirmCheck"));
        auto *renameCheck = win->findChild<QObject *>(QStringLiteral("linkUpdateDisplayNameCheck"));
        auto *mergeBtn = win->findChild<QObject *>(QStringLiteral("linkConfirmMergeButton"));
        QVERIFY(confirmCheck != nullptr);
        QVERIFY(renameCheck != nullptr);
        QVERIFY(mergeBtn != nullptr);
        QCOMPARE(confirmCheck->property("checked").toBool(), false);
        QCOMPARE(renameCheck->property("checked").toBool(), false);
        QCOMPARE(mergeBtn->property("enabled").toBool(), false);
        QVERIFY(!agentText.contains(QStringLiteral("Play Store"), Qt::CaseInsensitive));

        auto *qrImg = win->findChild<QObject *>(QStringLiteral("qrCodeImage"));
        auto *qrErr = win->findChild<QObject *>(QStringLiteral("qrCodeErrorLabel"));
        QVERIFY(qrImg != nullptr);
        QVERIFY(qrErr != nullptr);
    }
};

QTEST_MAIN(DeviceCenterQmlSmokeTest)
#include "DeviceCenterQmlSmokeTest.moc"
