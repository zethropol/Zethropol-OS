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
    void lowScaleFloorDownTo40PercentAndProportionalScaling()
    {
        ScalingConfig cfg;
        cfg.autoFit = true;
        cfg.userScaleMultiplier = 1.0;
        cfg.textScale = 1.0;

        // Very small container scales smoothly below 0.70 down toward 0.40 without getting stuck
        const WidgetMetrics tiny = computeDynamicMetrics(QStringLiteral("todo"), 220, 176, cfg);
        QVERIFY(tiny.effectiveScale <= 0.45);
        QVERIFY(tiny.effectiveScale >= 0.40);
        QVERIFY(tiny.contentWidth + 2 * tiny.cardPadding == tiny.availableWidth);
        QVERIFY(tiny.contentHeight + 2 * tiny.cardPadding == tiny.availableHeight);
        QVERIFY(tiny.headerFontSize >= 8);
        QVERIFY(tiny.bodyFontSize >= 7);

        // Explicit 40% and 50% manual multipliers
        cfg.autoFit = false;
        cfg.userScaleMultiplier = 0.40;
        const WidgetMetrics m40 = computeDynamicMetrics(QStringLiteral("notes"), 580, 440, cfg);
        QCOMPARE(m40.effectiveScale, 0.40);
        QVERIFY(m40.cardPadding <= 6);
        QVERIFY(m40.iconSize <= 18);

        cfg.userScaleMultiplier = 0.50;
        const WidgetMetrics m50 = computeDynamicMetrics(QStringLiteral("notes"), 580, 440, cfg);
        QCOMPARE(m50.effectiveScale, 0.50);
        QVERIFY(m40.effectiveScale < m50.effectiveScale);
    }

    void independentTextScaleAndReadabilityBounds()
    {
        ScalingConfig cfg;
        cfg.autoFit = false;
        cfg.userScaleMultiplier = 0.50;
        cfg.textScale = 1.40; // Compact card with larger readable text

        const WidgetMetrics readable = computeDynamicMetrics(QStringLiteral("todo"), 400, 320, cfg);
        QCOMPARE(readable.effectiveScale, 0.50);
        QCOMPARE(readable.effectiveTextScale, 0.70);

        cfg.textScale = 0.80;
        const WidgetMetrics smallerText = computeDynamicMetrics(QStringLiteral("todo"), 400, 320, cfg);
        QCOMPARE(smallerText.effectiveScale, 0.50);
        QCOMPARE(smallerText.effectiveTextScale, 0.40);
        QVERIFY(smallerText.headerFontSize < readable.headerFontSize);
        QVERIFY(smallerText.bodyFontSize < readable.bodyFontSize);
        QVERIFY(smallerText.headerFontSize >= 8);
        QVERIFY(smallerText.bodyFontSize >= 7);
    }

    void atomicQSaveFilePersistenceWithLowScaleAndTextScale()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            WidgetScalingController ctrl(dir.path());
            ctrl.setContainerSize(280, 220);
            QVERIFY(ctrl.setAutoFit(false));
            QVERIFY(ctrl.setUserScaleMultiplier(0.45));
            QVERIFY(ctrl.setTextScale(0.60));
            QVERIFY(QFileInfo::exists(ctrl.configFilePath()));
            QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{QStringLiteral("widget-scaling.json")});
        }

        WidgetScalingController reloaded(dir.path());
        QCOMPARE(reloaded.autoFit(), false);
        QCOMPARE(reloaded.userScaleMultiplier(), 0.45);
        QCOMPARE(reloaded.textScale(), 0.60);
        QCOMPARE(reloaded.effectiveScale(), 0.45);
    }
};

QTEST_MAIN(WidgetScalingCoreTest)
#include "WidgetScalingCoreTest.moc"
