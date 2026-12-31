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

        // Pakmaya-style empty JSON-LD Recipe skeleton + HTML headings + VideoObject
        const QString pakmayaHtml =
            QStringLiteral("<html><head>")
            + QStringLiteral("<script type=\"application/ld+json\">{\"@context\":\"https://schema.org\",\"@type\":\"Recipe\",\"name\":\"AY ÇEKİRDEKLİ PANİNİ EKMEĞİ TARİFİ\",\"recipeInstructions\":[]}</script>")
            + QStringLiteral("<script type=\"application/ld+json\">{\"@context\":\"https://schema.org\",\"@type\":\"VideoObject\",\"contentUrl\":\"https://www.youtube.com/watch/?v=9NSqboXphPs\"}</script>")
            + QStringLiteral("</head><body>")
            + QStringLiteral("<h2>MALZEMELER</h2></div><ul><li>1 kg Çok Tahıllı Ekmek Karışımı</li><li>600 g su</li></ul>")
            + QStringLiteral("<h2>HAZIRLANIŞI</h2></div><ul><li>Malzemeleri miksere aktarın.</li><li>230 derecede 15-20 dakika pişirin.</li></ul>")
            + QStringLiteral("</body></html>");
        const QVariantMap parsedPakmaya = RecipeBookEngine::parseRecipeFromHtml(
            pakmayaHtml, QStringLiteral("https://www.pakmayaprofesyonellerdunyasi.com/tarif/ay-cekirdekli-panini-ekmegi-tarifi"));
        QCOMPARE(parsedPakmaya.value(QStringLiteral("title")).toString(), QStringLiteral("AY ÇEKİRDEKLİ PANİNİ EKMEĞİ TARİFİ"));
        QCOMPARE(parsedPakmaya.value(QStringLiteral("ingredients")).toList().size(), 2);
        QVERIFY(parsedPakmaya.value(QStringLiteral("steps")).toString().contains(QStringLiteral("230 derecede")));
        QCOMPARE(parsedPakmaya.value(QStringLiteral("videoUrl")).toString(), QStringLiteral("https://www.youtube.com/watch?v=9NSqboXphPs"));

        // Lazy-loaded YouTube data-video-id / og:video extraction
        const QString lazyVideoHtml =
            QStringLiteral("<html><head><meta property=\"og:video\" content=\"https://www.youtube-nocookie.com/embed/dQw4w9WgXcQ\"/></head><body>")
            + QStringLiteral("<h1>Tiramisu</h1><h2>MALZEMELER</h2><ul><li>200 g labne</li></ul><h2>HAZIRLANIŞI</h2><ul><li>Çırpın.</li></ul></body></html>");
        const QVariantMap parsedLazy = RecipeBookEngine::parseRecipeFromHtml(lazyVideoHtml, QStringLiteral("https://example.org/tiramisu"));
        QCOMPARE(parsedLazy.value(QStringLiteral("videoUrl")).toString(), QStringLiteral("https://www.youtube.com/watch?v=dQw4w9WgXcQ"));

        // Edit & Delete verification
        const int beforeCount = book.recipes().size();
        QVERIFY(book.addRecipe(QStringLiteral("Test Tarifi"), QStringLiteral("Tatlı"), 4,
                               QStringLiteral("Un | 2 | su bardağı"), QStringLiteral("1. Karıştır."),
                               QStringLiteral("https://www.youtube.com/watch?v=abc12345")));
        book.setSelectedIndex(book.recipes().size() - 1);
        QVERIFY(book.formatSelectedIngredientsForEdit().contains(QStringLiteral("Un | 2 | su bardağı")));
        QVERIFY(book.updateSelectedRecipe(QStringLiteral("Test Tarifi (Düzenlendi)"), QStringLiteral("Ana Yemek"), 6,
                                          QStringLiteral("Un | 3 | su bardağı"), QStringLiteral("1. Pişir."),
                                          QStringLiteral("https://www.youtube.com/watch?v=xyz98765")));
        QCOMPARE(book.selectedRecipe().value(QStringLiteral("title")).toString(), QStringLiteral("Test Tarifi (Düzenlendi)"));
        QCOMPARE(book.selectedRecipe().value(QStringLiteral("videoUrl")).toString(), QStringLiteral("https://www.youtube.com/watch?v=xyz98765"));
        book.deleteSelectedRecipe();
        QCOMPARE(book.recipes().size(), beforeCount);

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
        // Re-importing the exact same backup must skip existing duplicates automatically
        QCOMPARE(book.importRecipesFromFile(exportPath), 0);
    }

    void testRegionalAndContentDuplicateDetection()
    {
        // 1) Regional alias + core ingredient fingerprint: Kuymak vs Mıhlama
        QVariantMap kuymak;
        kuymak.insert(QStringLiteral("id"), QStringLiteral("r-kuymak"));
        kuymak.insert(QStringLiteral("title"), QStringLiteral("Trabzon Usulü Kuymak"));
        kuymak.insert(QStringLiteral("category"), QStringLiteral("Kahvaltı"));
        kuymak.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Mısır unu | 2 | yemek kaşığı\nTrabzon peyniri | 150 | gram\nTereyağı | 2 | yemek kaşığı\nSu | 1 | su bardağı")));
        kuymak.insert(QStringLiteral("steps"), QStringLiteral("Tereyağında mısır ununu kavur, su ve peynir ekle."));

        QVariantMap mihlama;
        mihlama.insert(QStringLiteral("id"), QStringLiteral("r-mihlama"));
        mihlama.insert(QStringLiteral("title"), QStringLiteral("Ev Yapımı Mıhlama Tarifi"));
        mihlama.insert(QStringLiteral("category"), QStringLiteral("Kahvaltı"));
        mihlama.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Mısır unu | 3 | yemek kaşığı\nKolot peyniri | 200 | gram\nTereyağı | 3 | yemek kaşığı\nSıcak su | 1 | su bardağı")));
        mihlama.insert(QStringLiteral("steps"), QStringLiteral("Mısır ununu kavur, sıcak su ve kolot peyniri ekle."));

        const QVariantMap regEval = RecipeBookEngine::evaluateRecipeSimilarity(mihlama, kuymak);
        QVERIFY2(regEval.value(QStringLiteral("score")).toInt() >= 85,
                 qPrintable(QStringLiteral("Expected >=85 for Kuymak/Mihlama, got %1").arg(regEval.value(QStringLiteral("score")).toInt())));
        QVERIFY(regEval.value(QStringLiteral("sameRegionalGroup")).toBool());

        // 2) Different names, same dish content (pure ingredient fingerprint match)
        QVariantMap dishA;
        dishA.insert(QStringLiteral("id"), QStringLiteral("r-a"));
        dishA.insert(QStringLiteral("title"), QStringLiteral("Altın Sarısı Çorba"));
        dishA.insert(QStringLiteral("category"), QStringLiteral("Çorba"));
        dishA.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Kırmızı mercimek | 1 | su bardağı\nSoğan | 1 | adet\nPatates | 1 | adet\nHavuç | 1 | adet")));

        QVariantMap dishB;
        dishB.insert(QStringLiteral("id"), QStringLiteral("r-b"));
        dishB.insert(QStringLiteral("title"), QStringLiteral("Kışlık Sıcak Kase"));
        dishB.insert(QStringLiteral("category"), QStringLiteral("Çorba"));
        dishB.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Sarı mercimek | 1 | su bardağı\nKuru soğan | 1 | adet\nPatates | 1 | adet\nHavuç | 1 | adet")));

        const QVariantMap contentEval = RecipeBookEngine::evaluateRecipeSimilarity(dishB, dishA);
        QVERIFY2(contentEval.value(QStringLiteral("score")).toInt() >= 75,
                 qPrintable(QStringLiteral("Expected >=75 for same-ingredient dishes, got %1").arg(contentEval.value(QStringLiteral("score")).toInt())));

        // 3) Variant difference highlight: İmam Bayıldı vs Karnıyarık (kıyma difference)
        QVariantMap imam;
        imam.insert(QStringLiteral("id"), QStringLiteral("r-imam"));
        imam.insert(QStringLiteral("title"), QStringLiteral("İmam Bayıldı"));
        imam.insert(QStringLiteral("category"), QStringLiteral("Ana Yemek"));
        imam.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Patlıcan | 4 | adet\nSoğan | 2 | adet\nDomates | 2 | adet\nSarımsak | 3 | diş")));

        QVariantMap karniyarik;
        karniyarik.insert(QStringLiteral("id"), QStringLiteral("r-karni"));
        karniyarik.insert(QStringLiteral("title"), QStringLiteral("Karnıyarık"));
        karniyarik.insert(QStringLiteral("category"), QStringLiteral("Ana Yemek"));
        karniyarik.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(
            QStringLiteral("Patlıcan | 4 | adet\nDana kıyma | 300 | gram\nSoğan | 2 | adet\nDomates | 2 | adet\nSarımsak | 3 | diş")));

        const QVariantMap varEval = RecipeBookEngine::evaluateRecipeSimilarity(karniyarik, imam);
        QVERIFY(varEval.value(QStringLiteral("score")).toInt() >= 70);
        QVERIFY(varEval.value(QStringLiteral("diffSummary")).toString().contains(QStringLiteral("kiyma")));

        // 4) Engine pending-duplicate workflow (cancel vs add_anyway)
        RecipeBookEngine engine;
        QVERIFY(engine.addRecipe(QStringLiteral("Karadeniz Kuymak"), QStringLiteral("Kahvaltı"), 2,
                                 QStringLiteral("Mısır unu | 2 | yemek kaşığı\nTrabzon peyniri | 150 | gram"),
                                 QStringLiteral("Kavur ve pişir."), QString(), true));
        QVERIFY(!engine.addRecipe(QStringLiteral("Rize Mıhlama"), QStringLiteral("Kahvaltı"), 2,
                                  QStringLiteral("Mısır unu | 2 | yemek kaşığı\nKolot peyniri | 150 | gram"),
                                  QStringLiteral("Kavur ve pişir.")));
        QVERIFY(engine.hasPendingDuplicate());
        QVERIFY(engine.resolvePendingDuplicate(QStringLiteral("cancel")));
        QVERIFY(!engine.hasPendingDuplicate());
    }

    void testTwoColumnPaginatedPdfBookParser()
    {
        const QString pdfLayoutSample = QStringLiteral(
            "25.yıl\nTANELİ LEZZETLER\n1\f"
            "SOĞUK BAŞLANGIÇLAR\n20\f"
            "     Servis      Hazırlama   Pişirme\n     6 kişilik     30 dk      10 dk\n22\f"
            "                                Humus\n\n"
            "          MALZEMELER                                  HAZIRLANIŞI\n"
            "                                                           6 KİŞİLİK\n\n"
            "1 su bardağı nohut                          Nohutlar yıkanır ve ıslatılır.\n"
            "1 kahve fincanı tahin                       Blenderda karıştırılır.\n"
            "3 yemek kaşığı zeytinyağı                   Soğuk servis edilir.\n"
            "                                                                      23\f"
            "               Kuru Börülceli Kısır\n\n"
            "           MALZEMELER                         HAZIRLANIŞI\n"
            "                                                 4 KİŞİLİK\n\n"
            "1 su bardağı ince bulgur            Bulgurlar sıcak suda ıslatılır.\n"
            "1/2 su bardağı haşlanmış börülce    Tüm malzemeler karıştırılır.\n"
            "2 adet taze soğan                   Servis edilir.\n"
            "                                                                      25\f");

        const QVariantList parsed = RecipeBookEngine::parseRecipesFromBookText(pdfLayoutSample);
        QCOMPARE(parsed.size(), 2);

        const QVariantMap r1 = parsed.at(0).toMap();
        QCOMPARE(r1.value(QStringLiteral("title")).toString(), QStringLiteral("Humus"));
        QCOMPARE(r1.value(QStringLiteral("category")).toString(), QStringLiteral("Salata"));
        QCOMPARE(r1.value(QStringLiteral("servings")).toInt(), 6);
        QCOMPARE(r1.value(QStringLiteral("ingredients")).toList().size(), 3);
        QVERIFY(r1.value(QStringLiteral("steps")).toString().contains(QStringLiteral("Blenderda")));

        const QVariantMap r2 = parsed.at(1).toMap();
        QCOMPARE(r2.value(QStringLiteral("title")).toString(), QStringLiteral("Kuru Börülceli Kısır"));
        QCOMPARE(r2.value(QStringLiteral("servings")).toInt(), 4);
        QCOMPARE(r2.value(QStringLiteral("ingredients")).toList().size(), 3);

        // Multi-page MEB textbook format with numbered headings, legacy glyphs (Ġ/ġ/Ģ) and "Hazırlanması"
        const QString mebSample = QStringLiteral(
            "ĠÇĠNDEKĠLER\n"
            "1.6.1. Ayva Tatlısı .................................................. 7\n"
            "1.6.2. Türbanlı Elma ................................................. 9\f"
            "1.6.1. Ayva Tatlısı\n"
            "Malzemeler (8 Porsiyon)\n"
            " 4 adet orta boy ayva\n"
            " 1 kg toz Ģeker\n"
            "7\f"
            "Hazırlanması\n"
            " Ayvalar soyulur ve kısık ateĢte piĢirilir.\n"
            "PiĢen üründe aranan özellikler\n"
            " Ayvalar düzgün olmalı.\n"
            "1.6.2. Türbanlı Elma\n"
            "Malzemeler (6 Porsiyon)\n"
            " 6 adet elma\n"
            " 350 gr toz Ģeker\n"
            "Hazırlanması\n"
            " Elmalar oyulup Ģekerle piĢirilir.\n");
        const QVariantList mebParsed = RecipeBookEngine::parseRecipesFromBookText(mebSample);
        QCOMPARE(mebParsed.size(), 2);
        QCOMPARE(mebParsed.at(0).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Ayva Tatlısı"));
        QCOMPARE(mebParsed.at(0).toMap().value(QStringLiteral("servings")).toInt(), 8);
        QCOMPARE(mebParsed.at(0).toMap().value(QStringLiteral("category")).toString(), QStringLiteral("Tatlı"));
        QCOMPARE(mebParsed.at(1).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Türbanlı Elma"));
        QCOMPARE(mebParsed.at(1).toMap().value(QStringLiteral("servings")).toInt(), 6);
        QVERIFY(mebParsed.at(0).toMap().value(QStringLiteral("steps")).toString().contains(QStringLiteral("pişirilir")));
    }

    void testContentBasedCategorization()
    {
        QVariantMap soup;
        soup.insert(QStringLiteral("title"), QStringLiteral("Kırmızı Mercimek"));
        soup.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(QStringLiteral("1 su bardağı mercimek\n5 su bardağı tavuk suyu")));
        soup.insert(QStringLiteral("steps"), QStringLiteral("Kaynatıp blenderdan geçirin ve terbiye ekleyin."));
        QCOMPARE(RecipeBookEngine::classifyRecipeCategory(soup), QStringLiteral("Çorba"));

        QVariantMap dessert;
        dessert.insert(QStringLiteral("title"), QStringLiteral("Ev Usulü Fırın Sütlaç"));
        dessert.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(QStringLiteral("1 su bardağı toz şeker\n1 paket vanilya\n2 yemek kaşığı nişasta")));
        dessert.insert(QStringLiteral("steps"), QStringLiteral("Süt ve şekerle pişirip fırında kızartın."));
        QCOMPARE(RecipeBookEngine::classifyRecipeCategory(dessert), QStringLiteral("Tatlı"));

        QVariantMap pastry;
        pastry.insert(QStringLiteral("title"), QStringLiteral("Peynirli Tepsi Böreği"));
        pastry.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(QStringLiteral("4 adet yufka\n200 g beyaz peynir")));
        pastry.insert(QStringLiteral("steps"), QStringLiteral("Yufkaları tepsiye serip fırınlayın."));
        QCOMPARE(RecipeBookEngine::classifyRecipeCategory(pastry), QStringLiteral("Hamur İşi & Börek"));

        QVariantMap mainDish;
        mainDish.insert(QStringLiteral("title"), QStringLiteral("Hünkar Beğendi"));
        mainDish.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(QStringLiteral("500 g kuşbaşı dana eti\n3 adet patlıcan")));
        mainDish.insert(QStringLiteral("steps"), QStringLiteral("Etleri soteleyip patlıcan beğendi üzerine alın."));
        QCOMPARE(RecipeBookEngine::classifyRecipeCategory(mainDish), QStringLiteral("Ana Yemek"));

        QVariantMap pasta;
        pasta.insert(QStringLiteral("title"), QStringLiteral("Fesleğenli Penne"));
        pasta.insert(QStringLiteral("ingredients"), RecipeBookEngine::parseIngredientsText(QStringLiteral("1 paket makarna\n3 yemek kaşığı pesto")));
        pasta.insert(QStringLiteral("steps"), QStringLiteral("Al dente haşlayıp sosla karıştırın."));
        QCOMPARE(RecipeBookEngine::classifyRecipeCategory(pasta), QStringLiteral("Pilav & Makarna"));
    }
};

QTEST_MAIN(RecipeBookEngineTest)
#include "RecipeBookEngineTest.moc"
