#include "RecipeBookEngine.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

class RecipeBookEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void scalesPortionsAndManagesShoppingList()
    {
        QCOMPARE(RecipeBookEngine::scaleAmount(1.5, 4, 8), 3.0);
        QCOMPARE(RecipeBookEngine::scaleAmount(2.0, 4, 2), 1.0);

        const QVariantList ings = RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Un | 2 | su bardağı\nSüt | 1.5 | su bardağı"));
        QCOMPARE(ings.size(), 2);
        QCOMPARE(ings.first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Un"));

        RecipeBookEngine book;
        QVERIFY(!book.recipes().isEmpty());
        book.clearShoppingList();
        book.addSelectedToShoppingList();
        QVERIFY(!book.shoppingList().isEmpty());

        const QString sampleHtml =
            QStringLiteral("<html><head><script type=\"application/ld+json\">")
            + QStringLiteral("{\"@context\":\"https://schema.org\",\"@graph\":[{\"@type\":\"Recipe\",")
            + QStringLiteral("\"name\":\"Iced Caramel Latte\",\"recipeCategory\":\"Coffee Drink\",")
            + QStringLiteral("\"recipeYield\":\"2 kisilik\",")
            + QStringLiteral("\"recipeIngredient\":[\"2 shot espresso\",\"1.5 su bardagi soguk sut\",\"2 yemek kasigi karamel sos\"],")
            + QStringLiteral("\"recipeInstructions\":[{\"@type\":\"HowToStep\",\"text\":\"Bardaga buz ekleyin.\"},")
            + QStringLiteral("{\"@type\":\"HowToStep\",\"text\":\"Sut ve espressoyu dokun.\"}]}]}")
            + QStringLiteral("</script></head><body></body></html>");
        const QVariantMap parsed = RecipeBookEngine::parseRecipeFromHtml(sampleHtml, QStringLiteral("https://example.org/latte"));
        QCOMPARE(parsed.value(QStringLiteral("title")).toString(), QStringLiteral("Iced Caramel Latte"));
        QCOMPARE(parsed.value(QStringLiteral("servings")).toInt(), 2);
        QCOMPARE(parsed.value(QStringLiteral("category")).toString(), QStringLiteral("Kahve & İçecek"));
        QCOMPARE(parsed.value(QStringLiteral("ingredients")).toList().size(), 3);

        const QString microdataHtml =
            QStringLiteral("<html><body><div itemscope itemtype=\"http://schema.org/Recipe\">")
            + QStringLiteral("<h1 class=\"recipe-name\">Limonlu Cheesecake</h1>")
            + QStringLiteral("<meta itemprop=\"recipeYield\" content=\"13\"/>")
            + QStringLiteral("<meta itemprop=\"recipeCategory\" content=\"Pasta Tarifleri\"/>")
            + QStringLiteral("<ul><li itemprop=\"recipeIngredient\">1, 5 paket Burçak bisküvi</li>")
            + QStringLiteral("<li itemprop=\"recipeIngredient\">500 gram labne</li></ul>")
            + QStringLiteral("<ol itemprop=\"recipeInstructions\">")
            + QStringLiteral("<li>Bisküvileri rondoda çekip tereyağı ile karıştırın.</li>")
            + QStringLiteral("<li>160 derece fırında 50 dakika pişirin.</li></ol></div></body></html>");
        const QVariantMap parsedMicro = RecipeBookEngine::parseRecipeFromHtml(
            microdataHtml, QStringLiteral("https://www.nefisyemektarifleri.com/limonlu-cheesecake-2910725/"));
        QCOMPARE(parsedMicro.value(QStringLiteral("title")).toString(), QStringLiteral("Limonlu Cheesecake"));
        QCOMPARE(parsedMicro.value(QStringLiteral("servings")).toInt(), 13);
        QCOMPARE(parsedMicro.value(QStringLiteral("category")).toString(), QStringLiteral("Tatlı"));
        QCOMPARE(parsedMicro.value(QStringLiteral("ingredients")).toList().size(), 2);
        QCOMPARE(parsedMicro.value(QStringLiteral("ingredients")).toList().first().toMap().value(QStringLiteral("amount")).toDouble(), 1.5);
        QVERIFY(parsedMicro.value(QStringLiteral("steps")).toString().contains(QStringLiteral("1. Bisküvileri")));
        QVERIFY(parsedMicro.value(QStringLiteral("steps")).toString().contains(QStringLiteral("2. 160 derece")));

        const QString bookSample = QStringLiteral(
            "## Matcha Latte\n"
            "Malzemeler:\n"
            "- 1 çay kaşığı matcha tozu\n"
            "- 1 su bardağı süt\n"
            "Hazırlanışı:\n"
            "1. Matcha tozunu sıcak suyla çırpın ve süt ekleyin.\n"
            "---\n"
            "## Brownie\n"
            "Malzemeler:\n"
            "- 200 gram bitter çikolata\n"
            "- 3 adet yumurta\n"
            "Hazırlanışı:\n"
            "1. Çikolatayı eritip yumurtalarla karıştırın ve pişirin.\n");
        const QVariantList bookRecipes = RecipeBookEngine::parseRecipesFromBookText(bookSample);
        QCOMPARE(bookRecipes.size(), 2);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString exportPath = dir.filePath(QStringLiteral("backup.json"));
        QVERIFY(book.exportAllRecipes(QStringLiteral("json"), exportPath));
        QVERIFY(book.importRecipesFromFile(exportPath) >= 1);
    }
};

QTEST_MAIN(RecipeBookEngineTest)
#include "RecipeBookEngineTest.moc"
