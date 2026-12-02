#include "OverlayStateModel.h"
#include "WindowGlowController.h"
#include "WindowGlowStore.h"
#include "WindowGlowTypes.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::windowglow;

class WindowGlowCoreTest : public QObject {
    Q_OBJECT

private slots:
    void colorIntensityThicknessAndSpeedSanitization()
    {
        QVERIFY(isValidHexColor(QStringLiteral("#00E5FF")));
        QVERIFY(isValidHexColor(QStringLiteral("#2979FF")));
        QVERIFY(isValidHexColor(QStringLiteral("#7C4DFF")));
        QVERIFY(!isValidHexColor(QStringLiteral("cyan")));
        QVERIFY(!isValidHexColor(QStringLiteral("#12345")));
        QVERIFY(!isValidHexColor(QStringLiteral("#GGGGGG")));

        WindowGlowConfig bad;
        bad.intensity = 9.5;
        bad.thicknessPx = 42;
        bad.speed = 0.01;
        bad.primaryColor = QStringLiteral("invalid");
        bad.secondaryColor = QStringLiteral("#123");
        bad.accentColor = QStringLiteral("#7c4dff");

        const WindowGlowConfig clean = sanitizeConfig(bad);
        QCOMPARE(clean.intensity, 1.00);
        QCOMPARE(clean.thicknessPx, 12);
        QCOMPARE(clean.speed, 0.25);
        QCOMPARE(clean.primaryColor, QStringLiteral("#00E5FF"));
        QCOMPARE(clean.secondaryColor, QStringLiteral("#2979FF"));
        QCOMPARE(clean.accentColor, QStringLiteral("#7C4DFF"));
    }

    void activeWindowFullscreenAndLowResourceRules()
    {
        WindowGlowConfig cfg;
        cfg.enabled = true;
        cfg.mode = AnimationMode::Flow;
        cfg.intensity = 0.80;
        cfg.thicknessPx = 6;
        cfg.speed = 1.5;

        // Normal active window on 1920x1080
        WindowStateInput win;
        win.hasActiveWindow = true;
        win.screenWidth = 1920;
        win.screenHeight = 1080;
        const auto normal = evaluateWindowGlow(cfg, win);
        QVERIFY(normal.visible);
        QCOMPARE(normal.effectiveThicknessPx, 6);
        QCOMPARE(normal.effectiveMode, AnimationMode::Flow);
        QCOMPARE(normal.maxFps, 45);

        // Compact 1366x768 screen caps thickness & FPS while keeping border clearly visible
        win.screenWidth = 1366;
        win.screenHeight = 768;
        const auto compact = evaluateWindowGlow(cfg, win);
        QVERIFY(compact.visible);
        QVERIFY(compact.effectiveThicknessPx >= 2 && compact.effectiveThicknessPx <= 4);
        QVERIFY(compact.maxFps <= 24);

        // Fullscreen: disable
        win.isFullscreen = true;
        cfg.fullscreenPolicy = FullscreenPolicy::Disable;
        const auto fsDisable = evaluateWindowGlow(cfg, win);
        QVERIFY(!fsDisable.visible);

        // Fullscreen: dim -> reduced intensity & static mode
        cfg.fullscreenPolicy = FullscreenPolicy::Dim;
        const auto fsDim = evaluateWindowGlow(cfg, win);
        QVERIFY(fsDim.visible);
        QVERIFY(fsDim.effectiveIntensity < cfg.intensity * 0.5);
        QCOMPARE(fsDim.effectiveMode, AnimationMode::Static);
        QCOMPARE(fsDim.maxFps, 0);

        // Desktop/dock and minimized windows excluded
        win.isFullscreen = false;
        win.isDesktopOrDock = true;
        QVERIFY(!evaluateWindowGlow(cfg, win).visible);

        win.isDesktopOrDock = false;
        win.isMinimized = true;
        QVERIFY(!evaluateWindowGlow(cfg, win).visible);
    }

    void atomicQSaveFilePersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            WindowGlowController ctrl(dir.path());
            QVERIFY(ctrl.setEnabled(true));
            QVERIFY(ctrl.setMode(QStringLiteral("flow")));
            QVERIFY(ctrl.setIntensity(0.85));
            QVERIFY(ctrl.setThicknessPx(4));
            QVERIFY(ctrl.setSpeed(1.75));
            QVERIFY(ctrl.setFullscreenPolicy(QStringLiteral("dim")));
            QVERIFY(ctrl.setLowResourceMode(true));

            // Preset + custom #RRGGBB + invalid color rejection
            QVERIFY(ctrl.applyColorPreset(QStringLiteral("emerald")));
            QCOMPARE(ctrl.primaryColor(), QStringLiteral("#00E676"));
            QVERIFY(!ctrl.setPrimaryColor(QStringLiteral("not-a-color")));
            QCOMPARE(ctrl.primaryColor(), QStringLiteral("#00E676"));
            QVERIFY(ctrl.setPrimaryColor(QStringLiteral("#ff4081")));
            QVERIFY(ctrl.setSecondaryColor(QStringLiteral("#00b0ff")));

            const QVariantMap kwinMap = ctrl.kwinConfigSnapshot();
            QCOMPARE(kwinMap.value(QStringLiteral("primaryColor")).toString(), QStringLiteral("#FF4081"));
            QCOMPARE(kwinMap.value(QStringLiteral("secondaryColor")).toString(), QStringLiteral("#00B0FF"));
            QCOMPARE(kwinMap.value(QStringLiteral("enabled")).toBool(), true);
            QVERIFY(ctrl.applyToKWin(true)); // dry-run

            QVERIFY(QFileInfo::exists(ctrl.configFilePath()));
            QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{QStringLiteral("window-glow.json")});
        }

        WindowGlowController reloaded(dir.path());
        QCOMPARE(reloaded.enabled(), true);
        QCOMPARE(reloaded.mode(), QStringLiteral("flow"));
        QCOMPARE(reloaded.intensity(), 0.85);
        QCOMPARE(reloaded.thicknessPx(), 4);
        QCOMPARE(reloaded.speed(), 1.75);
        QCOMPARE(reloaded.fullscreenPolicy(), QStringLiteral("dim"));
        QCOMPARE(reloaded.lowResourceMode(), true);
        QCOMPARE(reloaded.primaryColor(), QStringLiteral("#FF4081"));
        QCOMPARE(reloaded.secondaryColor(), QStringLiteral("#00B0FF"));
    }

    void overlayGeometryTrackingLiveColorReloadAndFullscreenHide()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        WindowGlowController ctrl(dir.path());
        QVERIFY(ctrl.setPrimaryColor(QStringLiteral("#00E676")));
        QVERIFY(ctrl.setThicknessPx(6));

        OverlayStateModel overlay(dir.path());
        overlay.setScreenSize(1920, 1080);
        QVERIFY(!overlay.visible()); // No active window yet

        // Verify both int (iiiibbb) and double (ddddbbb, KWin 6 JS callDBus) D-Bus slots exist
        const QMetaObject *mo = overlay.metaObject();
        QVERIFY(mo->indexOfMethod("updateActiveWindow(int,int,int,int,bool,bool,bool)") >= 0);
        QVERIFY(mo->indexOfMethod("updateActiveWindow(double,double,double,double,bool,bool,bool)") >= 0);

        // Invoke double overload (matching KWin 6 JS QJSEngine callDBus)
        overlay.updateActiveWindow(160.4, 120.6, 800.2, 500.8, false, false, false);
        QVERIFY(overlay.visible());
        QCOMPARE(overlay.windowX(), 160);
        QCOMPARE(overlay.windowY(), 121);
        QCOMPARE(overlay.windowWidth(), 800);
        QCOMPARE(overlay.windowHeight(), 501);

        // Active window geometry received as int
        overlay.updateActiveWindow(120, 80, 900, 620, false, false, false);
        QVERIFY(overlay.visible());
        QCOMPARE(overlay.windowX(), 120);
        QCOMPARE(overlay.windowY(), 80);
        QCOMPARE(overlay.windowWidth(), 900);
        QCOMPARE(overlay.windowHeight(), 620);
        QCOMPARE(overlay.primaryColor(), QStringLiteral("#00E676"));
        QCOMPARE(overlay.effectiveThicknessPx(), 6);

        // Live color change saved atomically -> overlay reloads without restart
        QVERIFY(ctrl.setPrimaryColor(QStringLiteral("#FF1744")));
        overlay.reloadConfig();
        QCOMPARE(overlay.primaryColor(), QStringLiteral("#FF1744"));

        // Fullscreen hides overlay automatically
        overlay.updateActiveWindow(0, 0, 1920, 1080, true, false, false);
        QVERIFY(!overlay.visible());

        // Minimized hides overlay automatically
        overlay.updateActiveWindow(120, 80, 900, 620, false, true, false);
        QVERIFY(!overlay.visible());

        // Restore active window -> visible again
        overlay.updateActiveWindow(120, 80, 900, 620, false, false, false);
        QVERIFY(overlay.visible());
    }
};

QTEST_MAIN(WindowGlowCoreTest)
#include "WindowGlowCoreTest.moc"
