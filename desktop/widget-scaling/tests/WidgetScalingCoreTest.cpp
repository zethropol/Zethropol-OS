#include "ScalingStore.h"
#include "WidgetScalingController.h"
#include "WidgetScalingTypes.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::scaling;

class WidgetScalingCoreTest : public QObject {
    Q_OBJECT

private slots:
    void simulation1366x768EnforcesCompactBounds()
    {
        ScalingConfig cfg;
        cfg.profile = ScalingProfile::Auto;
        cfg.panelReservePx = 64;

        const QStringList widgets = {
            QStringLiteral("todo"),
            QStringLiteral("notes"),
            QStringLiteral("quick-launch"),
            QStringLiteral("quick-access")
        };

        for (const QString &w : widgets) {
            const WidgetMetrics m = computeWidgetMetrics(w, 1366, 768, cfg);
            QVERIFY(m.isCompact);
            QCOMPARE(m.effectiveProfile, ScalingProfile::Compact);
            QVERIFY(m.maxWidth <= 1366 - 24);
            QVERIFY(m.maxHeight <= 768 - 64 - 24);
            QVERIFY(m.minWidth <= m.preferredWidth);
            QVERIFY(m.preferredWidth <= m.maxWidth);
            QVERIFY(m.minHeight <= m.preferredHeight);
            QVERIFY(m.preferredHeight <= m.maxHeight);
            QCOMPARE(m.cardPadding, 8);
            QCOMPARE(m.itemSpacing, 6);
        }

        // Even on an ultra-small screen (800x600), bounds must never overflow
        const WidgetMetrics tiny = computeWidgetMetrics(QStringLiteral("notes"), 800, 600, cfg);
        QVERIFY(tiny.preferredWidth <= tiny.maxWidth);
        QVERIFY(tiny.preferredHeight <= tiny.maxHeight);
        QVERIFY(tiny.maxWidth <= 800 - 24);
        QVERIFY(tiny.maxHeight <= 600 - 64 - 24);
    }

    void profileSwitchingAutoCompactStandard()
    {
        ScalingConfig cfg;

        // 1920x1080 with auto -> standard
        cfg.profile = ScalingProfile::Auto;
        const auto mAuto1080 = computeWidgetMetrics(QStringLiteral("todo"), 1920, 1080, cfg);
        QVERIFY(!mAuto1080.isCompact);
        QCOMPARE(mAuto1080.effectiveProfile, ScalingProfile::Standard);
        QCOMPARE(mAuto1080.preferredWidth, 620);
        QCOMPARE(mAuto1080.preferredHeight, 480);

        // 1920x1080 with forced compact -> compact
        cfg.profile = ScalingProfile::Compact;
        const auto mCompact1080 = computeWidgetMetrics(QStringLiteral("todo"), 1920, 1080, cfg);
        QVERIFY(mCompact1080.isCompact);
        QCOMPARE(mCompact1080.effectiveProfile, ScalingProfile::Compact);
        QCOMPARE(mCompact1080.preferredWidth, 440);
        QCOMPARE(mCompact1080.preferredHeight, 340);

        // 1366x768 with forced standard -> standard metrics still clamped inside 1366x768 bounds
        cfg.profile = ScalingProfile::Standard;
        const auto mStd768 = computeWidgetMetrics(QStringLiteral("todo"), 1366, 768, cfg);
        QVERIFY(!mStd768.isCompact);
        QCOMPARE(mStd768.effectiveProfile, ScalingProfile::Standard);
        QVERIFY(mStd768.preferredWidth <= mStd768.maxWidth);
        QVERIFY(mStd768.preferredHeight <= mStd768.maxHeight);
    }

    void atomicQSaveFilePersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            WidgetScalingController ctrl(dir.path());
            ctrl.setSimulatedScreenSize(1366, 768);
            QVERIFY(ctrl.setProfile(QStringLiteral("compact")));
            QVERIFY(ctrl.setPanelReservePx(48));
            QVERIFY(QFileInfo::exists(ctrl.configFilePath()));
            QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{QStringLiteral("widget-scaling.json")});
        }

        WidgetScalingController reloaded(dir.path());
        QCOMPARE(reloaded.profile(), QStringLiteral("compact"));
        QCOMPARE(reloaded.panelReservePx(), 48);
        QVERIFY(reloaded.isCompact());
    }
};

QTEST_MAIN(WidgetScalingCoreTest)
#include "WidgetScalingCoreTest.moc"
