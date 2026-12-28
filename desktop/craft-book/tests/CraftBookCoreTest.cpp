#include "CraftBookEngine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class CraftBookCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testTwoLevelLearningGuideAndStartProjectFromGuide()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        CraftBookEngine eng(dir.path());

        QVERIFY(eng.learnMainCategories().size() >= 7); // Tümü + 6 main categories
        eng.setSelectedLearnMainCategory(QStringLiteral("Tümü"));
        QVERIFY(eng.learnSubcrafts().size() >= 21);

        // Level 1 filter by main category
        eng.setSelectedLearnMainCategory(QStringLiteral("Seramik & Çömlek"));
        QCOMPARE(eng.learnSubcrafts().size(), 3);

        // Level 2 detail for selected subcraft
        eng.setSelectedSubcraftId(QStringLiteral("sub_handbuilding"));
        const QVariantMap detail = eng.selectedSubcraftDetail();
        QVERIFY(detail.value(QStringLiteral("name")).toString().contains(QStringLiteral("Elle Şekillendirme")));
        QVERIFY(!detail.value(QStringLiteral("starterTools")).toString().isEmpty());
        QVERIFY(!detail.value(QStringLiteral("coreTechniques")).toString().isEmpty());
        QVERIFY(!detail.value(QStringLiteral("commonMistakes")).toString().isEmpty());

        // Start project directly from guide
        const QString projId = eng.startProjectFromGuide(QStringLiteral("sub_handbuilding"));
        QVERIFY(!projId.isEmpty());
        QCOMPARE(eng.activeProjectId(), projId);
        QVERIFY(eng.activeProject().value(QStringLiteral("steps")).toList().size() >= 4);
    }

    void testProjectWorkflowCountersMaterialsShoppingAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QString pid;
        {
            CraftBookEngine eng(dir.path());
            pid = eng.createProject(QStringLiteral("El Dikişi Deri Kartlık"),
                                    QStringLiteral("Deri / Takı"),
                                    QStringLiteral("El Dikişi Deri İşçiliği"),
                                    QStringLiteral("Hediye"),
                                    QStringLiteral("2027-01-15"),
                                    QStringLiteral("1.4 mm vaketa deri, mumlu ip"));
            QVERIFY(!pid.isEmpty());

            QVERIFY(eng.addStep(QStringLiteral("Kalıp kes")));
            QVERIFY(eng.addStep(QStringLiteral("Saraç dikişi yap")));
            const QVariantList steps = eng.activeProject().value(QStringLiteral("steps")).toList();
            QCOMPARE(steps.size(), 2);
            QVERIFY(eng.toggleStep(steps.first().toMap().value(QStringLiteral("id")).toString()));
            QCOMPARE(eng.activeProject().value(QStringLiteral("progressPct")).toInt(), 50);

            QVERIFY(eng.addCounter(QStringLiteral("Dikiş Deliği"), 40));
            const QString cid = eng.activeProject().value(QStringLiteral("counters")).toList().first().toMap().value(QStringLiteral("id")).toString();
            QVERIFY(eng.adjustCounter(cid, 5));
            QCOMPARE(eng.activeProject().value(QStringLiteral("counters")).toList().first().toMap().value(QStringLiteral("value")).toInt(), 5);

            QVERIFY(eng.addMeasurement(QStringLiteral("Ön Cep"), QStringLiteral("10x7 cm"), 2, QStringLiteral("Kenar payı 3 mm")));
            QVERIFY(eng.addProjectMaterial(QStringLiteral("Mumlu İp"), QStringLiteral("1 makara"), 85.0, false));
            QCOMPARE(eng.sendMissingMaterialsToShoppingList(), 1);
            QCOMPARE(eng.shoppingList().size(), 1);

            QVERIFY(eng.addManualWorkMinutes(90));
            QVERIFY(eng.updateActiveProjectMeta(QStringLiteral("El Dikişi Deri Kartlık"),
                                                QStringLiteral("Deri / Takı"),
                                                QStringLiteral("Tamamlandı"),
                                                QStringLiteral("Hediye"),
                                                QStringLiteral("2027-01-15"),
                                                QStringLiteral("1.4 mm vaketa"),
                                                QString(),
                                                QStringLiteral("Kenar perdahı harika oldu")));
            QCOMPARE(eng.completedProjects().size(), 1);

            // Export HTML project card
            const QString cardPath = QDir(dir.path()).filePath(QStringLiteral("card.html"));
            QVERIFY(eng.exportProjectCardHtml(cardPath));
            QFile f(cardPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("El Dikişi Deri Kartlık")));
        }

        // Reload and verify atomic persistence
        CraftBookEngine reloaded(dir.path());
        QCOMPARE(reloaded.activeProjectId(), pid);
        QCOMPARE(reloaded.completedProjects().size(), 1);
        QCOMPARE(reloaded.activeProject().value(QStringLiteral("workedMinutes")).toInt(), 90);
    }

    void testCalculatorsAndGlossary()
    {
        const QVariantMap gauge = CraftBookEngine::calculateGaugeStitches(20.0, 26.0, 45.0, 60.0);
        QCOMPARE(gauge.value(QStringLiteral("stitches")).toInt(), 90);
        QCOMPARE(gauge.value(QStringLiteral("rows")).toInt(), 156);

        const QVariantMap price = CraftBookEngine::calculateCraftPrice(200.0, 4.0, 100.0, 25.0);
        QCOMPARE(price.value(QStringLiteral("laborCost")).toDouble(), 400.0);
        QCOMPARE(price.value(QStringLiteral("baseCost")).toDouble(), 600.0);
        QCOMPARE(price.value(QStringLiteral("suggestedPrice")).toDouble(), 750.0);

        QTemporaryDir dir;
        CraftBookEngine eng(dir.path());
        eng.setGlossaryQuery(QStringLiteral("sihirli"));
        QCOMPARE(eng.techniqueGlossary().size(), 1);
    }
};

QTEST_MAIN(CraftBookCoreTest)
#include "CraftBookCoreTest.moc"
