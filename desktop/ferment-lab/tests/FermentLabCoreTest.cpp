#include "FermentLabEngine.h"

#include <QTemporaryDir>
#include <QtTest>

class FermentLabCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testBuiltinRecipesAndBatchLifecycle()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FermentLabEngine engine(dir.path());
        engine.setDesktopNotificationsEnabled(false);

        // 12 builtin recipes including Turkish traditional ferments
        QVERIFY(engine.recipes().size() >= 12);

        const QString batchId = engine.startBatchFromRecipe(QStringLiteral("builtin-kombucha"),
                                                            QStringLiteral("Kombucha #1"),
                                                            24.0,
                                                            QStringLiteral("Yeşil çay"));
        QVERIFY(!batchId.isEmpty());
        QCOMPARE(engine.activeBatchCount(), 1);

        QVERIFY(engine.addObservation(batchId, 24.5, 3.2, 1.0, QStringLiteral("Hafif ekşi"), QStringLiteral("SCOBY sağlıklı")));
        QVERIFY(engine.advanceBatchStage(batchId)); // 1F -> 2F
        QVERIFY(engine.recordBurp(batchId));
        QVERIFY(engine.finishBatch(batchId, true, 5, QStringLiteral("Harika gazlanma")));
        QCOMPARE(engine.activeBatchCount(), 0);
        QCOMPARE(engine.archivedBatches().size(), 1);

        // Repeat archived batch
        const QString repeatedId = engine.repeatArchivedBatch(batchId);
        QVERIFY(!repeatedId.isEmpty());
        QCOMPARE(engine.activeBatchCount(), 1);
    }

    void testSourdoughStarterSpecialModeAndPersistence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        {
            FermentLabEngine engine(dir.path());
            engine.setDesktopNotificationsEnabled(false);
            const QString id = engine.addStarter(QStringLiteral("Çavdar Maya"),
                                                 QStringLiteral("Tam Çavdar"),
                                                 QStringLiteral("room"),
                                                 QStringLiteral("1:2:2"),
                                                 100,
                                                 23.0);
            QVERIFY(!id.isEmpty());
            QVERIFY(engine.feedStarter(id, QStringLiteral("1:2:2"), 2.5, QStringLiteral("Güçlü kabarma")));
            QVERIFY(engine.setStarterMode(id, QStringLiteral("fridge")));
            QCOMPARE(engine.starters().size(), 1);
            QCOMPARE(engine.starters().first().toMap().value(QStringLiteral("feedCount")).toInt(), 2);
            QCOMPARE(engine.starters().first().toMap().value(QStringLiteral("mode")).toString(), QStringLiteral("fridge"));
        }

        // Reload from JSON
        FermentLabEngine reloaded(dir.path());
        QCOMPARE(reloaded.starters().size(), 1);
        QCOMPARE(reloaded.starters().first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Çavdar Maya"));
    }

    void testCalculatorsAndTempKinetics()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FermentLabEngine engine(dir.path());

        const QVariantMap brine = engine.calculateBrine(1000.0, 1000.0, 3.0);
        QCOMPARE(brine.value(QStringLiteral("totalGrams")).toDouble(), 2000.0);
        QCOMPARE(brine.value(QStringLiteral("saltGrams")).toDouble(), 60.0);

        const QVariantMap feed = engine.calculateStarterFeed(150.0, 2, 100);
        QCOMPARE(feed.value(QStringLiteral("starterGrams")).toDouble(), 30.0);
        QCOMPARE(feed.value(QStringLiteral("flourGrams")).toDouble(), 60.0);
        QCOMPARE(feed.value(QStringLiteral("waterGrams")).toDouble(), 60.0);

        const QVariantMap kom = engine.calculateKombucha(2.0);
        QCOMPARE(kom.value(QStringLiteral("sugarGrams")).toDouble(), 140.0);
        QCOMPARE(kom.value(QStringLiteral("starterMl")).toDouble(), 300.0);

        // Cooler temp -> longer duration; warmer temp -> shorter duration
        QVERIFY(FermentLabEngine::adjustedHoursForTemp(24.0, 22.0, 17.0) > 28.0);
        QVERIFY(FermentLabEngine::adjustedHoursForTemp(24.0, 22.0, 27.0) < 20.0);
    }

    void testJsonLdRecipeHtmlParserAndCustomRecipes()
    {
        const QString sampleHtml = QStringLiteral(
            "<html><head><script type=\"application/ld+json\">"
            "{\"@type\":\"Recipe\",\"name\":\"Ev Yapımı Laktik Kimchi\","
            "\"description\":\"Probiyotik Kore lahanası\","
            "\"recipeIngredient\":[\"1 kg Çin lahanası\",\"25 g deniz tuzu\"],"
            "\"recipeInstructions\":[{\"@type\":\"HowToStep\",\"text\":\"Lahanayı tuzla ve 3 gün fermente et.\"}]}"
            "</script></head><body></body></html>");
        const QVariantMap parsed = FermentLabEngine::parseRecipeHtml(sampleHtml, QStringLiteral("https://example.org/kimchi"));
        QVERIFY(parsed.value(QStringLiteral("ok")).toBool());
        QCOMPARE(parsed.value(QStringLiteral("title")).toString(), QStringLiteral("Ev Yapımı Laktik Kimchi"));
        QCOMPARE(parsed.value(QStringLiteral("category")).toString(), QStringLiteral("Turşu"));
        QCOMPARE(parsed.value(QStringLiteral("ingredients")).toStringList().size(), 2);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FermentLabEngine engine(dir.path());
        const QString customId = engine.addCustomRecipe(
            QStringLiteral("Zencefilli Gazoz (Ginger Bug)"),
            QStringLiteral("Sirke & İçecek"),
            QStringLiteral("Doğal gazlı zencefil içeceği"),
            24.0,
            48.0,
            QStringLiteral("1 L su\n50 g taze zencefil\n60 g şeker"),
            QStringLiteral("Karıştır ve 48 saat fermente et."),
            12.0,
            QStringLiteral("https://example.org/ginger-bug"));
        QVERIFY(!customId.isEmpty());
        QVERIFY(engine.deleteCustomRecipe(customId));
    }
};

QTEST_MAIN(FermentLabCoreTest)
#include "FermentLabCoreTest.moc"
