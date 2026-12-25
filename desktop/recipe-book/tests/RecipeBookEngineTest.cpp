#include "RecipeBookEngine.h"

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
    }
};

QTEST_MAIN(RecipeBookEngineTest)
#include "RecipeBookEngineTest.moc"
