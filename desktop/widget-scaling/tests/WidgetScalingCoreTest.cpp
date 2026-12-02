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
    void proportionalScalingAcrossContainerSizes()
    {
        ScalingConfig cfg;
        cfg.autoFit = true;
        cfg.userScaleMultiplier = 1.0;

        const QStringList widgets = {
            QStringLiteral("todo"),
            QStringLiteral("notes"),
            QStringLiteral("quick-launch"),
            QStringLiteral("quick-access")
        };

        for (const QString &w : widgets) {
            const WidgetMetrics small = computeDynamicMetrics(w, 280, 220, cfg);
            const WidgetMetrics medium = computeDynamicMetrics(w, 520, 420, cfg);
            const WidgetMetrics large = computeDynamicMetrics(w, 820, 640, cfg);

            // Strict monotonic proportional scaling as container grows
            QVERIFY(small.effectiveScale < medium.effectiveScale);
            QVERIFY(medium.effectiveScale < large.effectiveScale);
            QVERIFY(small.headerFontSize <= medium.headerFontSize);
            QVERIFY(medium.headerFontSize <= large.headerFontSize);
            QVERIFY(small.cardPadding <= medium.cardPadding);
            QVERIFY(medium.cardPadding <= large.cardPadding);
            QVERIFY(small.iconSize <= medium.iconSize);
            QVERIFY(medium.iconSize <= large.iconSize);

            // Inner content box never overflows its own container
            QVERIFY(small.contentWidth + 2 * small.cardPadding == small.availableWidth);
            QVERIFY(small.contentHeight + 2 * small.cardPadding == small.availableHeight);
            QVERIFY(medium.contentWidth + 2 * medium.cardPadding == medium.availableWidth);
            QVERIFY(large.contentWidth + 2 * large.cardPadding == large.availableWidth);

            // Small container enables scroll adaptation and collapses columns
            QVERIFY(small.needsScroll);
            QCOMPARE(small.layoutColumns, 1);
            QVERIFY(!large.needsScroll);
        }
    }

    void manualScaleMultiplierAndAutoFitToggle()
    {
        ScalingConfig cfg;
        cfg.autoFit = false;
        cfg.userScaleMultiplier = 1.25;

        const auto mSmall = computeDynamicMetrics(QStringLiteral("todo"), 300, 240, cfg);
        const auto mLarge = computeDynamicMetrics(QStringLiteral("todo"), 800, 620, cfg);
        QCOMPARE(mSmall.effectiveScale, 1.25);
        QCOMPARE(mLarge.effectiveScale, 1.25);

        // With autoFit enabled, user multiplier scales proportionally with container
        cfg.autoFit = true;
        cfg.userScaleMultiplier = 0.85;
        const auto mAuto = computeDynamicMetrics(QStringLiteral("todo"), 560, 440, cfg);
        QCOMPARE(mAuto.effectiveScale, 0.85);
    }

    void atomicQSaveFilePersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            WidgetScalingController ctrl(dir.path());
            ctrl.setContainerSize(320, 240);
            QVERIFY(ctrl.setAutoFit(false));
            QVERIFY(ctrl.setUserScaleMultiplier(1.20));
            QVERIFY(QFileInfo::exists(ctrl.configFilePath()));
            QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList{QStringLiteral("widget-scaling.json")});
        }

        WidgetScalingController reloaded(dir.path());
        QCOMPARE(reloaded.autoFit(), false);
        QCOMPARE(reloaded.userScaleMultiplier(), 1.20);
        QCOMPARE(reloaded.effectiveScale(), 1.20);
    }
};

QTEST_MAIN(WidgetScalingCoreTest)
#include "WidgetScalingCoreTest.moc"
