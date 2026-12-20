#include <QGuiApplication>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest/QtTest>
#include <QVariantList>
#include <QVariantMap>

class MockCompatibilityBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool launching READ launching CONSTANT)
    Q_PROPERTY(QString statusMessage READ statusMessage CONSTANT)
    Q_PROPERTY(QString lastError READ lastError CONSTANT)
    Q_PROPERTY(QString wineVersion READ wineVersion CONSTANT)
    Q_PROPERTY(QString wineMode READ wineMode CONSTANT)
    Q_PROPERTY(bool vulkanAvailable READ vulkanAvailable CONSTANT)
    Q_PROPERTY(bool hardwareVulkan13 READ hardwareVulkan13 CONSTANT)
    Q_PROPERTY(QString vulkanGpuName READ vulkanGpuName CONSTANT)
    Q_PROPERTY(QString vulkanApiVersion READ vulkanApiVersion CONSTANT)
    Q_PROPERTY(QString vulkanReason READ vulkanReason CONSTANT)
    Q_PROPERTY(bool dxvkAvailable READ dxvkAvailable CONSTANT)
    Q_PROPERTY(QString dxvkSource READ dxvkSource CONSTANT)
    Q_PROPERTY(bool vkd3dAvailable READ vkd3dAvailable CONSTANT)
    Q_PROPERTY(bool bwrapAvailable READ bwrapAvailable CONSTANT)
    Q_PROPERTY(QString bwrapPath READ bwrapPath CONSTANT)
    Q_PROPERTY(QString gpuTierLabel READ gpuTierLabel CONSTANT)
    Q_PROPERTY(QStringList gpuLimitations READ gpuLimitations CONSTANT)
    Q_PROPERTY(QString anticheatNotice READ anticheatNotice CONSTANT)
    Q_PROPERTY(QVariantList profiles READ profiles CONSTANT)
    Q_PROPERTY(int profileCount READ profileCount CONSTANT)
    Q_PROPERTY(QVariantMap lastDryRunPlan READ lastDryRunPlan CONSTANT)
    Q_PROPERTY(QVariantList runtimeComponents READ runtimeComponents CONSTANT)
    Q_PROPERTY(QString runtimeActiveProfile READ runtimeActiveProfile CONSTANT)
    Q_PROPERTY(bool winetricksAvailable READ winetricksAvailable CONSTANT)
    Q_PROPERTY(QString winetricksVersion READ winetricksVersion CONSTANT)
    Q_PROPERTY(QString runtimeLastLog READ runtimeLastLog CONSTANT)
    Q_PROPERTY(QVariantMap pendingRuntimePlan READ pendingRuntimePlan CONSTANT)
    Q_PROPERTY(QVariantList installedApps READ installedApps CONSTANT)
    Q_PROPERTY(QString appsActiveProfile READ appsActiveProfile CONSTANT)
    Q_PROPERTY(QString appsLastLog READ appsLastLog CONSTANT)
    Q_PROPERTY(QString tweaksActiveProfile READ tweaksActiveProfile CONSTANT)
    Q_PROPERTY(QString tweaksWinVersion READ tweaksWinVersion CONSTANT)
    Q_PROPERTY(int tweaksDpi READ tweaksDpi CONSTANT)
    Q_PROPERTY(QVariantList tweaksDllOverrides READ tweaksDllOverrides CONSTANT)
    Q_PROPERTY(QString tweaksLastLog READ tweaksLastLog CONSTANT)
    Q_PROPERTY(bool steamInstalled READ steamInstalled CONSTANT)
    Q_PROPERTY(QString steamStatusMessage READ steamStatusMessage CONSTANT)
    Q_PROPERTY(QVariantList steamLibraries READ steamLibraries CONSTANT)
    Q_PROPERTY(QVariantList protonVersions READ protonVersions CONSTANT)
    Q_PROPERTY(QVariantList steamGames READ steamGames CONSTANT)
    Q_PROPERTY(QVariantList steamRealGames READ steamRealGames CONSTANT)
    Q_PROPERTY(QVariantList steamCompatibilityTools READ steamCompatibilityTools CONSTANT)
    Q_PROPERTY(QVariantList steamRuntimeComponents READ steamRuntimeComponents CONSTANT)
    Q_PROPERTY(QString steamLastLog READ steamLastLog CONSTANT)
    Q_PROPERTY(QString installLastLog READ installLastLog CONSTANT)
    Q_PROPERTY(QVariantList compatToolMappings READ compatToolMappings CONSTANT)
    Q_PROPERTY(QVariantMap compatDefaultTool READ compatDefaultTool CONSTANT)
    Q_PROPERTY(QVariantList geProtonReleases READ geProtonReleases CONSTANT)
    Q_PROPERTY(QString protonLastLog READ protonLastLog CONSTANT)

public:
    explicit MockCompatibilityBridge(QObject *parent = nullptr) : QObject(parent)
    {
        QVariantMap prof;
        prof[QStringLiteral("profile")] = QStringLiteral("default-win64");
        prof[QStringLiteral("template")] = QStringLiteral("default-win64");
        prof[QStringLiteral("effective_arch")] = QStringLiteral("win64");
        prof[QStringLiteral("renderer")] = QStringLiteral("auto");
        prof[QStringLiteral("locale")] = QStringLiteral("tr_TR.UTF-8");
        prof[QStringLiteral("sandbox")] = true;
        m_profiles.append(prof);

        QVariantMap game;
        game[QStringLiteral("appid")] = QStringLiteral("999999");
        game[QStringLiteral("name")] = QStringLiteral("Proton Bus Simulator");
        game[QStringLiteral("installed")] = true;
        m_steamRealGames.append(game);

        QVariantMap tool;
        tool[QStringLiteral("appid")] = QStringLiteral("1493710");
        tool[QStringLiteral("name")] = QStringLiteral("Proton - Experimental");
        tool[QStringLiteral("installed")] = true;
        m_steamCompatTools.append(tool);

        QVariantMap rt;
        rt[QStringLiteral("appid")] = QStringLiteral("1628350");
        rt[QStringLiteral("name")] = QStringLiteral("Steam Linux Runtime 3.0 (sniper)");
        rt[QStringLiteral("installed")] = true;
        m_steamRuntimeComps.append(rt);
    }

    bool available() const { return true; }
    bool busy() const { return m_busy; }
    bool launching() const { return false; }
    QString statusMessage() const { return QStringLiteral("Hazır"); }
    QString lastError() const { return QString(); }
    QString wineVersion() const { return QStringLiteral("wine-11.23"); }
    QString wineMode() const { return QStringLiteral("wow64"); }
    bool vulkanAvailable() const { return true; }
    bool hardwareVulkan13() const { return true; }
    QString vulkanGpuName() const { return QStringLiteral("Test GPU"); }
    QString vulkanApiVersion() const { return QStringLiteral("1.3.280"); }
    QString vulkanReason() const { return QStringLiteral("OK"); }
    bool dxvkAvailable() const { return true; }
    QString dxvkSource() const { return QStringLiteral("system"); }
    bool vkd3dAvailable() const { return true; }
    bool bwrapAvailable() const { return true; }
    QString bwrapPath() const { return QStringLiteral("/usr/bin/bwrap"); }
    QString gpuTierLabel() const { return QStringLiteral("Modern Vulkan 1.3+"); }
    QStringList gpuLimitations() const { return {}; }
    QString anticheatNotice() const { return QStringLiteral("Notice"); }
    QVariantList profiles() const { return m_profiles; }
    int profileCount() const { return m_profiles.size(); }
    QVariantMap lastDryRunPlan() const { return {}; }
    QVariantList runtimeComponents() const { return {}; }
    QString runtimeActiveProfile() const { return QStringLiteral("default-win64"); }
    bool winetricksAvailable() const { return true; }
    QString winetricksVersion() const { return QStringLiteral("20250102"); }
    QString runtimeLastLog() const { return QString(); }
    QVariantMap pendingRuntimePlan() const { return {}; }
    QVariantList installedApps() const { return {}; }
    QString appsActiveProfile() const { return QStringLiteral("default-win64"); }
    QString appsLastLog() const { return QString(); }
    QString tweaksActiveProfile() const { return QStringLiteral("default-win64"); }
    QString tweaksWinVersion() const { return QStringLiteral("win10"); }
    int tweaksDpi() const { return 96; }
    QVariantList tweaksDllOverrides() const { return {}; }
    QString tweaksLastLog() const { return QString(); }
    bool steamInstalled() const { return true; }
    QString steamStatusMessage() const { return QStringLiteral("Steam algılandı"); }
    QVariantList steamLibraries() const { return {}; }
    QVariantList protonVersions() const { return {}; }
    QVariantList steamGames() const { return m_steamRealGames; }
    QVariantList steamRealGames() const { return m_steamRealGames; }
    QVariantList steamCompatibilityTools() const { return m_steamCompatTools; }
    QVariantList steamRuntimeComponents() const { return m_steamRuntimeComps; }
    QString steamLastLog() const { return QString(); }
    QString installLastLog() const { return QString(); }
    QVariantList compatToolMappings() const { return {}; }
    QVariantMap compatDefaultTool() const { return {}; }
    QVariantList geProtonReleases() const { return {}; }
    QString protonLastLog() const { return QString(); }

    Q_INVOKABLE QString localPathFromUrl(const QUrl &url) const { return url.toLocalFile(); }

    int refreshCalls = 0;
    int initProfileCalls = 0;
    int removeProfileCalls = 0;
    int runtimeInstallCalls = 0;
    int uninstallAppCalls = 0;
    int installWizardRunCalls = 0;
    int tweaksWinverCalls = 0;
    int gamingInstallCalls = 0;
    int gamingRemoveCalls = 0;
    int protonInstallCalls = 0;
    int protonRemoveCalls = 0;

public slots:
    void refresh() { ++refreshCalls; }
    void initProfile(const QString &, const QString &, const QString &, bool, bool) { ++initProfileCalls; }
    void removeProfile(const QString &, bool confirmed) { if (confirmed) ++removeProfileCalls; }
    void installRuntime(const QString &, const QString &) { ++runtimeInstallCalls; }
    void uninstallInstalledApp(const QString &, const QString &, bool confirmed) { if (confirmed) ++uninstallAppCalls; }
    void runInstallWizard(const QString &, const QString &, bool confirmed) { if (confirmed) ++installWizardRunCalls; }
    void previewInstallWizard(const QString &, const QString &) {}
    void cancelActiveOperation() {}
    void loadSteamStatus() {}
    void previewSteamLaunch(const QString &, const QString &) {}
    void loadRuntimeStatus(const QString &) {}
    void loadInstalledApps(const QString &) {}
    void loadPrefixTweaks(const QString &) {}
    void setPrefixWindowsVersion(const QString &, const QString &) { ++tweaksWinverCalls; }
    void setPrefixDpi(const QString &, int) {}
    void setPrefixDllOverride(const QString &, const QString &, const QString &) {}
    void removePrefixDllOverride(const QString &, const QString &) {}
    void installGamingLayers(const QString &, bool, bool noticeAccepted) { if (noticeAccepted) ++gamingInstallCalls; }
    void removeGamingLayers(const QString &) { ++gamingRemoveCalls; }
    void loadGeProtonReleases() {}
    void installGeProton(const QString &, bool confirmed) { if (confirmed) ++protonInstallCalls; }
    void removeGeProton(const QString &, bool confirmed) { if (confirmed) ++protonRemoveCalls; }

signals:
    void stateChanged();

private:
    bool m_busy = false;
    QVariantList m_profiles;
    QVariantList m_steamRealGames;
    QVariantList m_steamCompatTools;
    QVariantList m_steamRuntimeComps;
};

class CompatibilityDialogsTest : public QObject
{
    Q_OBJECT

private:
    static QPoint itemCenterInWindow(QQuickItem *item)
    {
        const QPointF pt = item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0));
        return QPoint(qRound(pt.x()), qRound(pt.y()));
    }

private slots:
    void testAllSevenModalDialogsAndBackgroundIsolation()
    {
        QQmlApplicationEngine engine;
        MockCompatibilityBridge bridge;
        engine.rootContext()->setContextProperty(QStringLiteral("CompatibilityBridge"), &bridge);

        const QByteArray qml = R"(
            import QtQuick
            import QtQuick.Controls
            ApplicationWindow {
                id: win
                width: 960
                height: 760
                visible: true
                Button {
                    id: bgProbeBtn
                    objectName: "bgProbeBtn"
                    x: 8
                    y: 8
                    width: 80
                    height: 30
                    text: "BG"
                    z: 0
                    onClicked: CompatibilityBridge.refresh()
                }
                Loader {
                    id: pageLoader
                    anchors.fill: parent
                    source: "qrc:/Zethropol/ControlCenter/qml/CompatibilityPage.qml"
                }
            }
        )";
        engine.loadData(qml);
        QVERIFY(!engine.rootObjects().isEmpty());

        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *bgBtn = window->findChild<QQuickItem *>(QStringLiteral("bgProbeBtn"));
        QVERIFY(bgBtn != nullptr);

        QObject *page = nullptr;
        for (auto *child : window->findChildren<QQuickItem *>()) {
            if (child->property("selectedTargetPath").isValid()) {
                page = child;
                break;
            }
        }
        QVERIFY(page != nullptr);

        page->setProperty("selectedTargetPath", QStringLiteral("/tmp/demo-setup.exe"));
        page->setProperty("selectedRunProfile", QStringLiteral("default-win64"));

        // Verify Steam 3-category headers
        QCOMPARE(window->findChild<QObject *>(QStringLiteral("steamRealGamesHeader"))->property("text").toString(),
                 QStringLiteral("Oyun Envanteri (1)"));
        QCOMPARE(window->findChild<QObject *>(QStringLiteral("steamCompatToolsHeader"))->property("text").toString(),
                 QStringLiteral("Uyumluluk Araçları (1)"));
        QCOMPARE(window->findChild<QObject *>(QStringLiteral("steamRuntimeHeader"))->property("text").toString(),
                 QStringLiteral("Çalışma Zamanı Bileşenleri (1)"));

        // 1) initProfileDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape + BG isolation
        {
            auto *dlg = window->findChild<QObject *>(QStringLiteral("initProfileDialog"));
            QVERIFY(dlg != nullptr);
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());

            // Background click while modal is open must be blocked
            const int bgBefore = bridge.refreshCalls;
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(bgBtn));
            QCOMPARE(bridge.refreshCalls, bgBefore);

            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("initProfileOkBtn"));
            QVERIFY(okBtn != nullptr);
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.initProfileCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("initProfileCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.initProfileCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.initProfileCalls, 2);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.initProfileCalls, 2);
        }

        // 2) installWizardConfirmDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape
        {
            auto *dlg = window->findChild<QObject *>(QStringLiteral("installWizardConfirmDialog"));
            QVERIFY(dlg != nullptr);
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("installWizardOkBtn"));
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.installWizardRunCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("installWizardCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.installWizardRunCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.installWizardRunCalls, 2);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.installWizardRunCalls, 2);
        }

        // 3) tweaksConfirmDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape
        {
            page->setProperty("pendingTweakKind", QStringLiteral("winver"));
            page->setProperty("pendingTweakArg1", QStringLiteral("win11"));
            auto *dlg = window->findChild<QObject *>(QStringLiteral("tweaksConfirmDialog"));
            QVERIFY(dlg != nullptr);
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("tweaksConfirmOkBtn"));
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.tweaksWinverCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("tweaksConfirmCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.tweaksWinverCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.tweaksWinverCalls, 2);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.tweaksWinverCalls, 2);
        }

        // 4) uninstallAppDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape
        {
            page->setProperty("pendingUninstallProfile", QStringLiteral("default-win64"));
            page->setProperty("pendingUninstallAppId", QStringLiteral("demo-app"));
            auto *dlg = window->findChild<QObject *>(QStringLiteral("uninstallAppDialog"));
            QVERIFY(dlg != nullptr);
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("uninstallAppOkBtn"));
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.uninstallAppCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("uninstallAppCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.uninstallAppCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.uninstallAppCalls, 2);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.uninstallAppCalls, 2);
        }

        // 5) runtimeInstallDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape
        {
            page->setProperty("pendingRuntimeProfile", QStringLiteral("default-win64"));
            page->setProperty("pendingRuntimeComponentId", QStringLiteral("vcrun2022"));
            auto *dlg = window->findChild<QObject *>(QStringLiteral("runtimeInstallDialog"));
            QVERIFY(dlg != nullptr);
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("runtimeInstallOkBtn"));
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.runtimeInstallCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("runtimeInstallCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.runtimeInstallCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.runtimeInstallCalls, 2);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.runtimeInstallCalls, 2);
        }

        // 6) removeProfileDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape
        {
            auto *dlg = window->findChild<QObject *>(QStringLiteral("removeProfileDialog"));
            QVERIFY(dlg != nullptr);

            page->setProperty("pendingRemoveProfile", QStringLiteral("default-win64"));
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("removeProfileOkBtn"));
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.removeProfileCalls, 1);

            page->setProperty("pendingRemoveProfile", QStringLiteral("default-win64"));
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("removeProfileCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.removeProfileCalls, 1);

            page->setProperty("pendingRemoveProfile", QStringLiteral("default-win64"));
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.removeProfileCalls, 2);

            page->setProperty("pendingRemoveProfile", QStringLiteral("default-win64"));
            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.removeProfileCalls, 2);
        }

        // 7) gamingLayersDialog: notice checkbox + mouse Install (double-click guard) + mouse Remove + mouse Close + Escape
        {
            page->setProperty("pendingGamingProfile", QStringLiteral("default-win64"));
            auto *dlg = window->findChild<QObject *>(QStringLiteral("gamingLayersDialog"));
            QVERIFY(dlg != nullptr);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *acceptCheck = window->findChild<QQuickItem *>(QStringLiteral("gamingLayersAcceptCheck"));
            auto *installBtn = window->findChild<QQuickItem *>(QStringLiteral("gamingLayersInstallBtn"));
            QVERIFY(acceptCheck != nullptr);
            QVERIFY(installBtn != nullptr);
            QVERIFY(!installBtn->isEnabled());

            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(acceptCheck));
            QTRY_VERIFY(installBtn->isEnabled());
            const QPoint instPt = itemCenterInWindow(installBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, instPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, instPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.gamingInstallCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *remBtn = window->findChild<QQuickItem *>(QStringLiteral("gamingLayersRemoveBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(remBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.gamingRemoveCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *closeBtn = window->findChild<QQuickItem *>(QStringLiteral("gamingLayersCloseBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(closeBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
        }

        // 8) protonActionConfirmDialog: mouse OK (double-click guard) + mouse Cancel + Enter + Escape
        {
            page->setProperty("pendingProtonActionKind", QStringLiteral("install"));
            page->setProperty("pendingProtonTarget", QStringLiteral("GE-Proton9-25"));
            auto *dlg = window->findChild<QObject *>(QStringLiteral("protonActionConfirmDialog"));
            QVERIFY(dlg != nullptr);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *okBtn = window->findChild<QQuickItem *>(QStringLiteral("protonActionOkBtn"));
            QVERIFY(okBtn != nullptr);
            const QPoint okPt = itemCenterInWindow(okBtn);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, okPt);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.protonInstallCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            auto *cancelBtn = window->findChild<QQuickItem *>(QStringLiteral("protonActionCancelBtn"));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(cancelBtn));
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.protonInstallCalls, 1);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Return);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.protonInstallCalls, 2);

            QMetaObject::invokeMethod(dlg, "open");
            QTRY_VERIFY(dlg->property("opened").toBool());
            QTest::keyClick(window, Qt::Key_Escape);
            QTRY_VERIFY(!dlg->property("opened").toBool());
            QCOMPARE(bridge.protonInstallCalls, 2);
        }
    }
};

QTEST_MAIN(CompatibilityDialogsTest)
#include "CompatibilityDialogsTest.moc"
