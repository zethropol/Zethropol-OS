#include "RecipeBookEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace {

QString foldTurkishAscii(QString s)
{
    s = s.toLower();
    s.replace(QStringLiteral("ç"), QStringLiteral("c"));
    s.replace(QStringLiteral("ğ"), QStringLiteral("g"));
    s.replace(QStringLiteral("ı"), QStringLiteral("i"));
    s.replace(QStringLiteral("İ"), QStringLiteral("i"));
    s.replace(QStringLiteral("ö"), QStringLiteral("o"));
    s.replace(QStringLiteral("ş"), QStringLiteral("s"));
    s.replace(QStringLiteral("ü"), QStringLiteral("u"));
    s.replace(QRegularExpression(QStringLiteral("[^a-z0-9\\s]")), QStringLiteral(" "));
    s.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return s.trimmed();
}

QStringList stripTitleNoiseTokens(const QString &title)
{
    static const QSet<QString> kNoise = {
        QStringLiteral("tarifi"), QStringLiteral("tarif"), QStringLiteral("ev"), QStringLiteral("yapimi"),
        QStringLiteral("kolay"), QStringLiteral("pratik"), QStringLiteral("nefis"), QStringLiteral("enfes"),
        QStringLiteral("tam"), QStringLiteral("olculu"), QStringLiteral("lokanta"), QStringLiteral("anne"),
        QStringLiteral("usulu"), QStringLiteral("orijinal"), QStringLiteral("meshur"), QStringLiteral("gercek"),
        QStringLiteral("lezzetli"), QStringLiteral("ozel"), QStringLiteral("klasik"), QStringLiteral("geleneksel"),
        QStringLiteral("ve"), QStringLiteral("ile"), QStringLiteral("nasil"), QStringLiteral("yapilir")
    };
    QStringList out;
    for (const QString &tok : foldTurkishAscii(title).split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        if (tok.size() >= 2 && !kNoise.contains(tok)) {
            out << tok;
        }
    }
    return out;
}

QString regionalCanonicalGroup(const QString &title)
{
    const QString norm = foldTurkishAscii(title);
    struct GroupDef {
        const char *groupId;
        std::initializer_list<const char *> aliases;
    };
    static const GroupDef kGroups[] = {
        {"kuymak_mihlama", {"kuymak", "mihlama", "muhlama", "havitz", "yaglas"}},
        {"icli_kofte_oruk", {"icli kofte", "oruk", "kibbe", "kibbeh"}},
        {"keskek_herse", {"keskek", "herse"}},
        {"pisi_bisi", {"pisi", "bisi", "hamur kizartmasi", "lokma hamuru", "yagli ekmek"}},
        {"menemen", {"menemen", "melemen"}},
        {"fellah_koftesi", {"fellah koftesi", "sarimsakli kofte", "bulgur koftesi"}},
        {"kisir_batirik", {"kisir", "batirik", "sarma ici"}},
        {"gozleme_sikma", {"gozleme", "sikma", "sac boregi"}},
        {"cilbir", {"cilbir", "yogurtlu yumurta", "pose yumurta"}},
        {"yaprak_sarma", {"yaprak sarma", "yaprak sarmasi", "yaprak dolmasi", "zeytinyagli sarma"}},
        {"saksuka_kopoglu", {"saksuka", "kopoglu"}},
        {"manti_hingel", {"manti", "kayseri mantisi", "sinop mantisi", "hingel"}},
        {"sutlac", {"sutlac", "firin sutlac"}},
        {"karniyarik_imambayildi", {"karniyarik", "imam bayildi", "imambayildi"}},
        {"mercimek_corbasi", {"mercimek corbasi", "suzme mercimek", "kirmizi mercimek corbasi"}},
        {"analikizli", {"anali kizli", "analikizli", "eksi kofte"}},
        {"sini_koftesi", {"sini koftesi", "tepsi kebabi", "tepsi koftesi"}},
        {"mucver", {"mucver", "kabak mucveri", "kabak kizartmasi"}},
        {"cig_kofte", {"cig kofte", "etsiz cig kofte"}}
    };
    for (const GroupDef &g : kGroups) {
        for (const char *alias : g.aliases) {
            if (norm.contains(QLatin1String(alias))) {
                return QString::fromLatin1(g.groupId);
            }
        }
    }
    return {};
}

QString canonicalIngredientKey(const QString &rawName)
{
    const QString n = foldTurkishAscii(rawName);
    if (n.isEmpty()) return {};

    // Ignore universal pantry staples so they never create false-positive matches
    static const QStringList kPantryStaples = {
        QStringLiteral("tuz"), QStringLiteral("karabiber"), QStringLiteral("su"),
        QStringLiteral("sicak su"), QStringLiteral("ilik su"), QStringLiteral("soguk su"),
        QStringLiteral("sivi yag"), QStringLiteral("zeytinyagi"), QStringLiteral("aycicek yagi"),
        QStringLiteral("tereyagi"), QStringLiteral("margarin"), QStringLiteral("pul biber"),
        QStringLiteral("kirmizi toz biber"), QStringLiteral("toz biber"), QStringLiteral("kekik"),
        QStringLiteral("nane"), QStringLiteral("kimyon"), QStringLiteral("seker"), QStringLiteral("toz seker")
    };
    if (kPantryStaples.contains(n)) {
        return {};
    }

    // Synonym / regional ingredient canonicalization
    if (n.contains(QStringLiteral("kolot")) || n.contains(QStringLiteral("trabzon peynir"))
        || n.contains(QStringLiteral("cecil")) || n.contains(QStringLiteral("kasar"))
        || n.contains(QStringLiteral("dil peynir")) || n.contains(QStringLiteral("mozzarella"))) {
        return QStringLiteral("eriyen peynir");
    }
    if (n.contains(QStringLiteral("misir unu"))) return QStringLiteral("misir unu");
    if (n.contains(QStringLiteral("mercimek"))) return QStringLiteral("mercimek");
    if (n.contains(QStringLiteral("kiyma"))) return QStringLiteral("kiyma");
    if (n.contains(QStringLiteral("patlican"))) return QStringLiteral("patlican");
    if (n.contains(QStringLiteral("bulgur"))) return QStringLiteral("bulgur");
    if (n.contains(QStringLiteral("domates")) && !n.contains(QStringLiteral("salca"))) return QStringLiteral("domates");
    if (n.contains(QStringLiteral("salca"))) return QStringLiteral("salca");
    if (n.contains(QStringLiteral("biber")) && !n.contains(QStringLiteral("karabiber")) && !n.contains(QStringLiteral("pul"))) return QStringLiteral("biber");
    if (n.contains(QStringLiteral("sogan"))) return QStringLiteral("sogan");
    if (n.contains(QStringLiteral("sarimsak"))) return QStringLiteral("sarimsak");
    if (n.contains(QStringLiteral("yumurta"))) return QStringLiteral("yumurta");
    if (n.contains(QStringLiteral("tavuk"))) return QStringLiteral("tavuk");
    if (n.contains(QStringLiteral("patates"))) return QStringLiteral("patates");
    if (n.contains(QStringLiteral("yogurt"))) return QStringLiteral("yogurt");
    if (n.contains(QStringLiteral("pirinc"))) return QStringLiteral("pirinc");
    if (n.contains(QStringLiteral("kabak"))) return QStringLiteral("kabak");
    if (n.contains(QStringLiteral("fasulye"))) return QStringLiteral("fasulye");
    if (n.contains(QStringLiteral("nohut"))) return QStringLiteral("nohut");
    if (n.contains(QStringLiteral("sut"))) return QStringLiteral("sut");
    if (n.contains(QStringLiteral("un")) && !n.contains(QStringLiteral("misir"))) return QStringLiteral("bugday unu");
    if (n.contains(QStringLiteral("asma yaprag")) || n.contains(QStringLiteral("salamura yaprak"))) return QStringLiteral("asma yapragi");
    if (n.contains(QStringLiteral("yufka"))) return QStringLiteral("yufka");
    return n;
}

QSet<QString> extractCoreIngredients(const QVariantMap &recipe)
{
    QSet<QString> out;
    for (const QVariant &v : recipe.value(QStringLiteral("ingredients")).toList()) {
        const QString name = v.toMap().value(QStringLiteral("name")).toString();
        const QString key = canonicalIngredientKey(name);
        if (!key.isEmpty()) {
            out.insert(key);
        }
    }
    return out;
}

QSet<QString> extractCookingMethods(const QString &steps)
{
    const QString s = foldTurkishAscii(steps);
    QSet<QString> methods;
    if (s.contains(QStringLiteral("firin"))) methods.insert(QStringLiteral("firin"));
    if (s.contains(QStringLiteral("kizart"))) methods.insert(QStringLiteral("kizart"));
    if (s.contains(QStringLiteral("hasla"))) methods.insert(QStringLiteral("hasla"));
    if (s.contains(QStringLiteral("kavur")) || s.contains(QStringLiteral("sote"))) methods.insert(QStringLiteral("kavur"));
    if (s.contains(QStringLiteral("yogur"))) methods.insert(QStringLiteral("yogur"));
    if (s.contains(QStringLiteral("kaynat"))) methods.insert(QStringLiteral("kaynat"));
    return methods;
}

} // namespace

RecipeBookEngine::RecipeBookEngine(QObject *parent)
    : QObject(parent)
{
    loadFromDisk();
    if (m_allRecipes.isEmpty()) {
        seedDefaults();
    }
    if (!m_allRecipes.isEmpty()) {
        m_targetServings = m_allRecipes.first().toMap().value(QStringLiteral("servings"), 4).toInt();
    }
}

void RecipeBookEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}

void RecipeBookEngine::setBusy(bool b)
{
    if (m_busy == b) {
        return;
    }
    m_busy = b;
    emit busyChanged();
}

QString RecipeBookEngine::storageFilePath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("recipes.json"));
}

void RecipeBookEngine::seedDefaults()
{
    addRecipe(QStringLiteral("Mercimek Çorbası"),
              QStringLiteral("Çorba"),
              4,
              QStringLiteral("Kırmızı Mercimek | 1.5 | su bardağı\nSoğan | 1 | adet\nHavuç | 1 | adet\nSıvı Yağ | 2 | yemek kaşığı\nSu | 6 | su bardağı"),
              QStringLiteral("1. Soğan ve havucu doğrayıp yağda kavurun.\n2. Yıkanmış mercimeği ve suyu ekleyip yumuşayana kadar pişirin.\n3. Blenderdan geçirip sıcak servis edin."));

    addRecipe(QStringLiteral("Menemen"),
              QStringLiteral("Kahvaltı"),
              2,
              QStringLiteral("Domates | 3 | adet\nYeşil Biber | 2 | adet\nYumurta | 3 | adet\nZeytinyağı | 2 | yemek kaşığı"),
              QStringLiteral("1. Biberleri zeytinyağında kavurun.\n2. Doğranmış domatesleri ekleyip suyunu çekene kadar pişirin.\n3. Yumurtaları kırıp hafifçe karıştırarak pişirin."));

    addRecipe(QStringLiteral("Fırında Tavuk & Patates"),
              QStringLiteral("Ana Yemek"),
              4,
              QStringLiteral("Tavuk Baget | 800 | gram\nPatates | 4 | adet\nZeytinyağı | 3 | yemek kaşığı\nKekik | 1 | tatlı kaşığı"),
              QStringLiteral("1. Patatesleri elma dilim doğrayıp baharat ve yağla harmanlayın.\n2. Tavuklarla birlikte tepsiye dizin.\n3. 200°C fırında 40 dakika kızarana kadar pişirin."));
}

void RecipeBookEngine::loadFromDisk()
{
    QFile f(storageFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject root = doc.object();
    m_allRecipes = root.value(QStringLiteral("recipes")).toArray().toVariantList();
    m_shoppingList = root.value(QStringLiteral("shoppingList")).toArray().toVariantList();
}

void RecipeBookEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("recipes"), QJsonArray::fromVariantList(m_allRecipes));
    root.insert(QStringLiteral("shoppingList"), QJsonArray::fromVariantList(m_shoppingList));
    QFile f(storageFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.close();
    }
}

double RecipeBookEngine::scaleAmount(double baseAmount, int baseServings, int targetServings)
{
    if (baseServings <= 0 || targetServings <= 0) {
        return baseAmount;
    }
    const double scaled = baseAmount * (static_cast<double>(targetServings) / static_cast<double>(baseServings));
    return std::round(scaled * 100.0) / 100.0;
}

QVariantList RecipeBookEngine::parseIngredientsText(const QString &multiline)
{
    QVariantList list;
    for (const QString &rawLine : multiline.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        const QStringList parts = line.split(QLatin1Char('|'));
        QVariantMap ing;
        ing.insert(QStringLiteral("name"), parts.value(0).trimmed());
        ing.insert(QStringLiteral("amount"), parts.size() > 1 ? parts.value(1).trimmed().toDouble() : 1.0);
        ing.insert(QStringLiteral("unit"), parts.size() > 2 ? parts.value(2).trimmed() : QStringLiteral("adet"));
        list.append(ing);
    }
    return list;
}

QVariantList RecipeBookEngine::recipes() const
{
    const QString needle = m_searchQuery.trimmed().toLower();
    QVariantList filtered;
    for (const QVariant &v : m_allRecipes) {
        const QVariantMap m = v.toMap();
        if (m_categoryFilter != QStringLiteral("Tümü")
            && m.value(QStringLiteral("category")).toString() != m_categoryFilter) {
            continue;
        }
        if (!needle.isEmpty()) {
            const QString hay = (m.value(QStringLiteral("title")).toString() + QLatin1Char(' ')
                                 + m.value(QStringLiteral("category")).toString())
                                    .toLower();
            if (!hay.contains(needle)) {
                continue;
            }
        }
        filtered.append(m);
    }
    return filtered;
}

QVariantMap RecipeBookEngine::selectedRecipe() const
{
    const QVariantList list = recipes();
    if (m_selectedIndex < 0 || m_selectedIndex >= list.size()) {
        return {};
    }
    return list.at(m_selectedIndex).toMap();
}

QVariantList RecipeBookEngine::scaledIngredients() const
{
    const QVariantMap rec = selectedRecipe();
    if (rec.isEmpty()) {
        return {};
    }
    const int baseServings = rec.value(QStringLiteral("servings"), 4).toInt();
    const QVariantList rawIngs = rec.value(QStringLiteral("ingredients")).toList();
    QVariantList out;
    for (const QVariant &v : rawIngs) {
        const QVariantMap ing = v.toMap();
        const double amt = scaleAmount(ing.value(QStringLiteral("amount")).toDouble(), baseServings, m_targetServings);
        QVariantMap row = ing;
        row.insert(QStringLiteral("scaledAmount"), amt);
        row.insert(QStringLiteral("displayText"),
                   QStringLiteral("%1 %2 %3")
                       .arg(QString::number(amt),
                            ing.value(QStringLiteral("unit")).toString(),
                            ing.value(QStringLiteral("name")).toString()));
        out.append(row);
    }
    return out;
}

void RecipeBookEngine::setSearchQuery(const QString &q)
{
    if (m_searchQuery == q) {
        return;
    }
    m_searchQuery = q;
    m_selectedIndex = 0;
    emit recipesChanged();
    emit selectionChanged();
}

void RecipeBookEngine::setCategoryFilter(const QString &cat)
{
    if (m_categoryFilter == cat) {
        return;
    }
    m_categoryFilter = cat;
    m_selectedIndex = 0;
    emit recipesChanged();
    emit selectionChanged();
}

void RecipeBookEngine::setSelectedIndex(int idx)
{
    const QVariantList list = recipes();
    if (idx < 0 || idx >= list.size()) {
        return;
    }
    m_selectedIndex = idx;
    m_targetServings = list.at(idx).toMap().value(QStringLiteral("servings"), 4).toInt();
    emit selectionChanged();
}

void RecipeBookEngine::setTargetServings(int servings)
{
    const int clamped = qBound(1, servings, 24);
    if (m_targetServings == clamped) {
        return;
    }
    m_targetServings = clamped;
    emit selectionChanged();
}

bool RecipeBookEngine::addRecipe(const QString &title,
                                 const QString &category,
                                 int baseServings,
                                 const QString &ingredientsMultiline,
                                 const QString &steps,
                                 const QString &videoUrl,
                                 bool forceDuplicate)
{
    if (title.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Tarif adı boş olamaz."));
        return false;
    }
    QVariantMap rec;
    rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    rec.insert(QStringLiteral("title"), title.trimmed());
    rec.insert(QStringLiteral("servings"), qBound(1, baseServings, 24));
    rec.insert(QStringLiteral("ingredients"), parseIngredientsText(ingredientsMultiline));
    rec.insert(QStringLiteral("steps"), steps.trimmed());
    if (!videoUrl.trimmed().isEmpty()) {
        rec.insert(QStringLiteral("videoUrl"), videoUrl.trimmed());
    }
    const QString trimmedCat = category.trimmed();
    rec.insert(QStringLiteral("category"),
               (trimmedCat.isEmpty() || trimmedCat.compare(QStringLiteral("Otomatik"), Qt::CaseInsensitive) == 0)
                   ? classifyRecipeCategory(rec)
                   : trimmedCat);

    if (!forceDuplicate) {
        const QVariantList dups = findPotentialDuplicates(rec, 62);
        if (!dups.isEmpty()) {
            m_pendingDuplicateCandidate = rec;
            m_pendingDuplicates = dups;
            emit pendingDuplicateChanged();
            const QVariantMap top = dups.first().toMap();
            setStatus(QStringLiteral("Benzer tarif tespit edildi (%1%): %2")
                          .arg(top.value(QStringLiteral("score")).toInt())
                          .arg(top.value(QStringLiteral("existingTitle")).toString()));
            return false;
        }
    }

    m_allRecipes.append(rec);
    saveToDisk();
    emit recipesChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Tarif eklendi: %1").arg(title.trimmed()));
    return true;
}

QVariantMap RecipeBookEngine::evaluateRecipeSimilarity(const QVariantMap &candidate, const QVariantMap &existing)
{
    const QString cTitle = candidate.value(QStringLiteral("title")).toString().trimmed();
    const QString eTitle = existing.value(QStringLiteral("title")).toString().trimmed();
    const QString cNorm = foldTurkishAscii(cTitle);
    const QString eNorm = foldTurkishAscii(eTitle);

    const QStringList cTokens = stripTitleNoiseTokens(cTitle);
    const QStringList eTokens = stripTitleNoiseTokens(eTitle);
    const QSet<QString> cTitleSet(cTokens.begin(), cTokens.end());
    const QSet<QString> eTitleSet(eTokens.begin(), eTokens.end());

    const QSet<QString> titleInter = cTitleSet & eTitleSet;
    const QSet<QString> titleUnion = cTitleSet | eTitleSet;
    const double titleJaccard = titleUnion.isEmpty() ? 0.0 : static_cast<double>(titleInter.size()) / titleUnion.size();

    const QString cReg = regionalCanonicalGroup(cTitle);
    const QString eReg = regionalCanonicalGroup(eTitle);
    const bool sameRegionalGroup = !cReg.isEmpty() && (cReg == eReg);

    const QSet<QString> cIngs = extractCoreIngredients(candidate);
    const QSet<QString> eIngs = extractCoreIngredients(existing);
    const QSet<QString> ingInter = cIngs & eIngs;
    const QSet<QString> ingUnion = cIngs | eIngs;
    const double ingJaccard = ingUnion.isEmpty() ? 0.0 : static_cast<double>(ingInter.size()) / ingUnion.size();
    const double ingDice = (cIngs.size() + eIngs.size()) == 0
        ? 0.0
        : (2.0 * ingInter.size()) / (cIngs.size() + eIngs.size());

    const QSet<QString> cMethods = extractCookingMethods(candidate.value(QStringLiteral("steps")).toString());
    const QSet<QString> eMethods = extractCookingMethods(existing.value(QStringLiteral("steps")).toString());
    const double methodOverlap = (cMethods.isEmpty() || eMethods.isEmpty())
        ? 0.5
        : static_cast<double>((cMethods & eMethods).size()) / (cMethods | eMethods).size();

    const bool sameCategory = !candidate.value(QStringLiteral("category")).toString().isEmpty()
        && candidate.value(QStringLiteral("category")).toString().compare(existing.value(QStringLiteral("category")).toString(), Qt::CaseInsensitive) == 0;

    int score = 0;
    QStringList reasons;

    if (!cNorm.isEmpty() && cNorm == eNorm) {
        score = 98;
        reasons << QStringLiteral("Birebir aynı tarif adı");
    } else if (!cTokens.isEmpty() && cTokens == eTokens) {
        score = 95;
        reasons << QStringLiteral("Aynı çekirdek tarif adı");
    } else {
        double raw = titleJaccard * 32.0 + ingDice * 52.0 + methodOverlap * 8.0 + (sameCategory ? 8.0 : 0.0);
        if (sameRegionalGroup) {
            raw = std::max(raw + 28.0, 74.0 + ingDice * 22.0);
            reasons << QStringLiteral("Yöresel isim eşleşmesi (%1 ↔ %2)").arg(cTitle, eTitle);
        } else if (titleJaccard >= 0.5) {
            reasons << QStringLiteral("Benzer başlık");
        }
        if (ingDice >= 0.72 && ingInter.size() >= 2) {
            raw = std::max(raw, 68.0 + ingJaccard * 27.0);
            reasons << QStringLiteral("Yüksek malzeme örtüşmesi (%%1)").arg(static_cast<int>(std::round(ingDice * 100.0)));
        } else if (ingDice >= 0.5 && ingInter.size() >= 2) {
            reasons << QStringLiteral("Ortak ana malzemeler");
        }
        score = qBound(0, static_cast<int>(std::round(raw)), 99);
    }

    QStringList sharedList(ingInter.begin(), ingInter.end());
    std::sort(sharedList.begin(), sharedList.end());
    QStringList extraInCandidate((cIngs - eIngs).begin(), (cIngs - eIngs).end());
    std::sort(extraInCandidate.begin(), extraInCandidate.end());
    QStringList missingInCandidate((eIngs - cIngs).begin(), (eIngs - cIngs).end());
    std::sort(missingInCandidate.begin(), missingInCandidate.end());

    QString diffSummary;
    if (!extraInCandidate.isEmpty() || !missingInCandidate.isEmpty()) {
        QStringList parts;
        if (!extraInCandidate.isEmpty()) parts << QStringLiteral("Yeni tarifte ek: %1").arg(extraInCandidate.join(QStringLiteral(", ")));
        if (!missingInCandidate.isEmpty()) parts << QStringLiteral("Mevcutta ek: %1").arg(missingInCandidate.join(QStringLiteral(", ")));
        diffSummary = parts.join(QStringLiteral(" • "));
    }

    return QVariantMap{
        {QStringLiteral("existingId"), existing.value(QStringLiteral("id")).toString()},
        {QStringLiteral("existingTitle"), eTitle},
        {QStringLiteral("existingCategory"), existing.value(QStringLiteral("category")).toString()},
        {QStringLiteral("score"), score},
        {QStringLiteral("sameRegionalGroup"), sameRegionalGroup},
        {QStringLiteral("reason"), reasons.isEmpty() ? QStringLiteral("İçerik benzerliği") : reasons.join(QStringLiteral(" • "))},
        {QStringLiteral("sharedIngredients"), sharedList.join(QStringLiteral(", "))},
        {QStringLiteral("diffSummary"), diffSummary}
    };
}

QVariantList RecipeBookEngine::findPotentialDuplicates(const QVariantMap &candidateRecipe, int minScore) const
{
    QList<QVariantMap> matches;
    for (const QVariant &v : m_allRecipes) {
        const QVariantMap existing = v.toMap();
        const QVariantMap eval = evaluateRecipeSimilarity(candidateRecipe, existing);
        if (eval.value(QStringLiteral("score")).toInt() >= minScore) {
            matches.append(eval);
        }
    }
    std::sort(matches.begin(), matches.end(), [](const QVariantMap &a, const QVariantMap &b) {
        return a.value(QStringLiteral("score")).toInt() > b.value(QStringLiteral("score")).toInt();
    });
    QVariantList out;
    for (int i = 0; i < qMin(5, matches.size()); ++i) {
        out.append(matches.at(i));
    }
    return out;
}

QVariantList RecipeBookEngine::scanExistingDuplicates(int minScore) const
{
    QVariantList pairs;
    for (int i = 0; i < m_allRecipes.size(); ++i) {
        const QVariantMap a = m_allRecipes.at(i).toMap();
        for (int j = i + 1; j < m_allRecipes.size(); ++j) {
            const QVariantMap b = m_allRecipes.at(j).toMap();
            const QVariantMap eval = evaluateRecipeSimilarity(a, b);
            const int sc = eval.value(QStringLiteral("score")).toInt();
            if (sc >= minScore) {
                pairs.append(QVariantMap{
                    {QStringLiteral("firstId"), a.value(QStringLiteral("id")).toString()},
                    {QStringLiteral("firstTitle"), a.value(QStringLiteral("title")).toString()},
                    {QStringLiteral("secondId"), b.value(QStringLiteral("id")).toString()},
                    {QStringLiteral("secondTitle"), b.value(QStringLiteral("title")).toString()},
                    {QStringLiteral("score"), sc},
                    {QStringLiteral("reason"), eval.value(QStringLiteral("reason")).toString()},
                    {QStringLiteral("diffSummary"), eval.value(QStringLiteral("diffSummary")).toString()}
                });
            }
        }
    }
    return pairs;
}

bool RecipeBookEngine::selectRecipeById(const QString &recipeId)
{
    if (recipeId.trimmed().isEmpty()) return false;
    m_searchQuery.clear();
    m_categoryFilter = QStringLiteral("Tümü");
    emit recipesChanged();
    const QVariantList list = recipes();
    for (int i = 0; i < list.size(); ++i) {
        if (list.at(i).toMap().value(QStringLiteral("id")).toString() == recipeId) {
            setSelectedIndex(i);
            return true;
        }
    }
    return false;
}

bool RecipeBookEngine::resolvePendingDuplicate(const QString &action, const QString &targetRecipeId)
{
    if (m_pendingDuplicateCandidate.isEmpty()) {
        return false;
    }
    const QVariantMap cand = m_pendingDuplicateCandidate;
    const QString fallbackTargetId = !targetRecipeId.trimmed().isEmpty()
        ? targetRecipeId.trimmed()
        : (m_pendingDuplicates.isEmpty() ? QString() : m_pendingDuplicates.first().toMap().value(QStringLiteral("existingId")).toString());

    m_pendingDuplicateCandidate.clear();
    m_pendingDuplicates.clear();
    emit pendingDuplicateChanged();

    if (action == QStringLiteral("add_anyway")) {
        m_allRecipes.prepend(cand);
        m_selectedIndex = 0;
        m_targetServings = cand.value(QStringLiteral("servings"), 4).toInt();
        saveToDisk();
        emit recipesChanged();
        emit selectionChanged();
        setStatus(QStringLiteral("Ayrı varyant olarak eklendi: %1").arg(cand.value(QStringLiteral("title")).toString()));
        return true;
    }

    if (action == QStringLiteral("merge") && !fallbackTargetId.isEmpty()) {
        for (int i = 0; i < m_allRecipes.size(); ++i) {
            QVariantMap existing = m_allRecipes.at(i).toMap();
            if (existing.value(QStringLiteral("id")).toString() != fallbackTargetId) continue;

            // Enrich existing recipe without losing its identity
            if (existing.value(QStringLiteral("videoUrl")).toString().trimmed().isEmpty()
                && !cand.value(QStringLiteral("videoUrl")).toString().trimmed().isEmpty()) {
                existing.insert(QStringLiteral("videoUrl"), cand.value(QStringLiteral("videoUrl")).toString().trimmed());
            }
            const QString newSteps = cand.value(QStringLiteral("steps")).toString().trimmed();
            if (newSteps.size() > existing.value(QStringLiteral("steps")).toString().trimmed().size()) {
                existing.insert(QStringLiteral("steps"), newSteps);
            }
            m_allRecipes[i] = existing;
            saveToDisk();
            selectRecipeById(fallbackTargetId);
            setStatus(QStringLiteral("Mevcut tarif zenginleştirildi: %1").arg(existing.value(QStringLiteral("title")).toString()));
            return true;
        }
    }

    // Default ("cancel"): open existing recipe
    if (!fallbackTargetId.isEmpty()) {
        selectRecipeById(fallbackTargetId);
    }
    setStatus(QStringLiteral("Tekrar ekleme iptal edildi; mevcut tarif açıldı."));
    return true;
}

bool RecipeBookEngine::updateSelectedRecipe(const QString &title,
                                            const QString &category,
                                            int baseServings,
                                            const QString &ingredientsMultiline,
                                            const QString &steps,
                                            const QString &videoUrl)
{
    if (title.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Tarif adı boş olamaz."));
        return false;
    }
    const QVariantMap sel = selectedRecipe();
    if (sel.isEmpty()) {
        setStatus(QStringLiteral("Düzenlenecek tarif seçili değil."));
        return false;
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allRecipes.size(); ++i) {
        QVariantMap rec = m_allRecipes.at(i).toMap();
        if (rec.value(QStringLiteral("id")).toString() == id) {
            rec.insert(QStringLiteral("title"), title.trimmed());
            rec.insert(QStringLiteral("category"), category.trimmed().isEmpty() ? QStringLiteral("Ana Yemek") : category.trimmed());
            rec.insert(QStringLiteral("servings"), qBound(1, baseServings, 24));
            rec.insert(QStringLiteral("ingredients"), parseIngredientsText(ingredientsMultiline));
            rec.insert(QStringLiteral("steps"), steps.trimmed());
            if (videoUrl.trimmed().isEmpty()) {
                rec.remove(QStringLiteral("videoUrl"));
            } else {
                rec.insert(QStringLiteral("videoUrl"), videoUrl.trimmed());
            }
            m_allRecipes[i] = rec;
            m_targetServings = qBound(1, baseServings, 24);
            saveToDisk();
            emit recipesChanged();
            emit selectionChanged();
            setStatus(QStringLiteral("Tarif güncellendi: %1").arg(title.trimmed()));
            return true;
        }
    }
    return false;
}

QString RecipeBookEngine::formatSelectedIngredientsForEdit() const
{
    const QVariantMap sel = selectedRecipe();
    if (sel.isEmpty()) {
        return {};
    }
    QStringList lines;
    for (const QVariant &v : sel.value(QStringLiteral("ingredients")).toList()) {
        const QVariantMap ing = v.toMap();
        lines << QStringLiteral("%1 | %2 | %3")
                     .arg(ing.value(QStringLiteral("name")).toString(),
                          QString::number(ing.value(QStringLiteral("amount")).toDouble()),
                          ing.value(QStringLiteral("unit")).toString());
    }
    return lines.join(QLatin1Char('\n'));
}

void RecipeBookEngine::deleteSelectedRecipe()
{
    const QVariantMap sel = selectedRecipe();
    if (sel.isEmpty()) {
        return;
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allRecipes.size(); ++i) {
        if (m_allRecipes.at(i).toMap().value(QStringLiteral("id")).toString() == id) {
            m_allRecipes.removeAt(i);
            break;
        }
    }
    m_selectedIndex = 0;
    saveToDisk();
    emit recipesChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Tarif silindi."));
}

void RecipeBookEngine::addSelectedToShoppingList()
{
    const QVariantList ings = scaledIngredients();
    if (ings.isEmpty()) {
        return;
    }
    for (const QVariant &v : ings) {
        const QVariantMap ing = v.toMap();
        QVariantMap item;
        item.insert(QStringLiteral("text"), ing.value(QStringLiteral("displayText")).toString());
        item.insert(QStringLiteral("checked"), false);
        m_shoppingList.append(item);
    }
    saveToDisk();
    emit shoppingListChanged();
    setStatus(QStringLiteral("%1 malzeme alışveriş listesine eklendi.").arg(ings.size()));
}

void RecipeBookEngine::toggleShoppingItem(int index)
{
    if (index < 0 || index >= m_shoppingList.size()) {
        return;
    }
    QVariantMap item = m_shoppingList.at(index).toMap();
    item.insert(QStringLiteral("checked"), !item.value(QStringLiteral("checked")).toBool());
    m_shoppingList[index] = item;
    saveToDisk();
    emit shoppingListChanged();
}

void RecipeBookEngine::clearShoppingList()
{
    m_shoppingList.clear();
    saveToDisk();
    emit shoppingListChanged();
    setStatus(QStringLiteral("Alışveriş listesi temizlendi."));
}

QVariantMap RecipeBookEngine::parseSingleIngredientLine(const QString &line)
{
    const QString t = line.trimmed();
    QVariantMap ing;
    const QRegularExpression re(QStringLiteral("^(\\d+(?:\\s*[.,/]\\s*\\d+)?)\\s+([A-Za-zÇĞİÖŞÜçğıöşü]+)?\\s*(.*)$"));
    const auto m = re.match(t);
    if (m.hasMatch() && !m.captured(3).trimmed().isEmpty()) {
        QString numStr = m.captured(1).simplified().remove(QLatin1Char(' ')).replace(QLatin1Char(','), QLatin1Char('.'));
        double amt = 1.0;
        if (numStr.contains(QLatin1Char('/'))) {
            const QStringList frac = numStr.split(QLatin1Char('/'));
            if (frac.size() == 2 && frac[1].toDouble() > 0.0) {
                amt = frac[0].toDouble() / frac[1].toDouble();
            }
        } else {
            amt = numStr.toDouble();
        }
        ing.insert(QStringLiteral("amount"), amt > 0.0 ? amt : 1.0);
        ing.insert(QStringLiteral("unit"), m.captured(2).trimmed().isEmpty() ? QStringLiteral("adet") : m.captured(2).trimmed());
        ing.insert(QStringLiteral("name"), m.captured(3).trimmed());
    } else {
        ing.insert(QStringLiteral("amount"), 1.0);
        ing.insert(QStringLiteral("unit"), QStringLiteral("adet"));
        ing.insert(QStringLiteral("name"), t);
    }
    return ing;
}

static QJsonObject findRecipeObject(const QJsonValue &val)
{
    if (val.isObject()) {
        const QJsonObject obj = val.toObject();
        const QJsonValue t = obj.value(QStringLiteral("@type"));
        if (t.isString() && t.toString().compare(QStringLiteral("Recipe"), Qt::CaseInsensitive) == 0) {
            return obj;
        }
        if (t.isArray()) {
            for (const QJsonValue &tv : t.toArray()) {
                if (tv.toString().compare(QStringLiteral("Recipe"), Qt::CaseInsensitive) == 0) {
                    return obj;
                }
            }
        }
        if (obj.contains(QStringLiteral("@graph"))) {
            const QJsonObject found = findRecipeObject(obj.value(QStringLiteral("@graph")));
            if (!found.isEmpty()) {
                return found;
            }
        }
    } else if (val.isArray()) {
        for (const QJsonValue &item : val.toArray()) {
            const QJsonObject found = findRecipeObject(item);
            if (!found.isEmpty()) {
                return found;
            }
        }
    }
    return {};
}

static QString decodeHtmlEntities(QString text)
{
    text.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&apos;"), QStringLiteral("'"));

    const QRegularExpression decRe(QStringLiteral("&#(\\d+);"));
    auto dit = decRe.globalMatch(text);
    QList<QPair<QString, QString>> replacements;
    while (dit.hasNext()) {
        const auto m = dit.next();
        const uint cp = m.captured(1).toUInt();
        if (cp > 0 && cp <= 0x10FFFF) {
            replacements.append({m.captured(0), QString::fromUcs4(reinterpret_cast<const char32_t *>(&cp), 1)});
        }
    }
    const QRegularExpression hexRe(QStringLiteral("&#x([0-9a-fA-F]+);"));
    auto hit = hexRe.globalMatch(text);
    while (hit.hasNext()) {
        const auto m = hit.next();
        bool ok = false;
        const uint cp = m.captured(1).toUInt(&ok, 16);
        if (ok && cp > 0 && cp <= 0x10FFFF) {
            replacements.append({m.captured(0), QString::fromUcs4(reinterpret_cast<const char32_t *>(&cp), 1)});
        }
    }
    for (const auto &pair : replacements) {
        text.replace(pair.first, pair.second);
    }
    return text;
}

static QString stripHtmlTags(const QString &raw)
{
    QString s = raw;
    s.remove(QRegularExpression(QStringLiteral("<[^>]+>")));
    return decodeHtmlEntities(s).simplified();
}

static QString mapRecipeCategory(const QString &rawCatInput)
{
    const QString rawCat = rawCatInput.toLower();
    if (rawCat.contains(QStringLiteral("tatlı")) || rawCat.contains(QStringLiteral("dessert"))
        || rawCat.contains(QStringLiteral("cake")) || rawCat.contains(QStringLiteral("pasta"))
        || rawCat.contains(QStringLiteral("kek")) || rawCat.contains(QStringLiteral("kurabiye"))
        || rawCat.contains(QStringLiteral("sütlü"))) {
        return QStringLiteral("Tatlı");
    }
    if (rawCat.contains(QStringLiteral("çorba")) || rawCat.contains(QStringLiteral("soup"))) {
        return QStringLiteral("Çorba");
    }
    if (rawCat.contains(QStringLiteral("kahvaltı")) || rawCat.contains(QStringLiteral("breakfast"))) {
        return QStringLiteral("Kahvaltı");
    }
    if (rawCat.contains(QStringLiteral("salata")) || rawCat.contains(QStringLiteral("salad"))) {
        return QStringLiteral("Salata");
    }
    if (rawCat.contains(QStringLiteral("drink")) || rawCat.contains(QStringLiteral("coffee"))
        || rawCat.contains(QStringLiteral("içecek")) || rawCat.contains(QStringLiteral("kahve"))) {
        return QStringLiteral("Kahve & İçecek");
    }
    return QStringLiteral("Ana Yemek");
}

static QString extractMicrodataMetaOrTag(const QString &html, const QString &propName)
{
    const QRegularExpression metaRe1(
        QStringLiteral("<meta[^>]*itemprop=[\"']%1[\"'][^>]*content=[\"']([^\"']+)[\"'][^>]*>").arg(propName),
        QRegularExpression::CaseInsensitiveOption);
    const auto m1 = metaRe1.match(html);
    if (m1.hasMatch()) {
        return decodeHtmlEntities(m1.captured(1)).simplified();
    }
    const QRegularExpression metaRe2(
        QStringLiteral("<meta[^>]*content=[\"']([^\"']+)[\"'][^>]*itemprop=[\"']%1[\"'][^>]*>").arg(propName),
        QRegularExpression::CaseInsensitiveOption);
    const auto m2 = metaRe2.match(html);
    if (m2.hasMatch()) {
        return decodeHtmlEntities(m2.captured(1)).simplified();
    }
    const QRegularExpression tagRe(
        QStringLiteral("<([a-z0-9]+)[^>]*itemprop=[\"']%1[\"'][^>]*>(.*?)</\\1>").arg(propName),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const auto m3 = tagRe.match(html);
    if (m3.hasMatch()) {
        return stripHtmlTags(m3.captured(2));
    }
    return {};
}

static QVariantMap parseMicrodataRecipeFromHtml(const QString &html, const QString &sourceUrl)
{
    QVariantList ingredients;
    const QRegularExpression ingRe(
        QStringLiteral("<([a-z0-9]+)[^>]*itemprop=[\"'](?:recipeIngredient|ingredients)[\"'][^>]*>(.*?)</\\1>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto ingIt = ingRe.globalMatch(html);
    while (ingIt.hasNext()) {
        const QString line = stripHtmlTags(ingIt.next().captured(2));
        if (!line.isEmpty()) {
            ingredients.append(RecipeBookEngine::parseSingleIngredientLine(line));
        }
    }

    QStringList stepsList;
    int stepNo = 1;
    const QRegularExpression instrBlockRe(
        QStringLiteral("<([a-z0-9]+)[^>]*itemprop=[\"']recipeInstructions[\"'][^>]*>(.*?)</\\1>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression liRe(
        QStringLiteral("<li[^>]*>(.*?)</li>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression pRe(
        QStringLiteral("<p[^>]*>(.*?)</p>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);

    auto instrIt = instrBlockRe.globalMatch(html);
    while (instrIt.hasNext()) {
        const QString block = instrIt.next().captured(2);
        bool addedFromInner = false;
        auto liIt = liRe.globalMatch(block);
        while (liIt.hasNext()) {
            const QString text = stripHtmlTags(liIt.next().captured(1));
            if (!text.isEmpty()) {
                stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(text);
                addedFromInner = true;
            }
        }
        if (!addedFromInner) {
            auto pIt = pRe.globalMatch(block);
            while (pIt.hasNext()) {
                const QString text = stripHtmlTags(pIt.next().captured(1));
                if (!text.isEmpty()) {
                    stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(text);
                    addedFromInner = true;
                }
            }
        }
        if (!addedFromInner) {
            const QString text = stripHtmlTags(block);
            if (!text.isEmpty()) {
                stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(text);
            }
        }
    }

    if (ingredients.isEmpty() && stepsList.isEmpty()) {
        return {};
    }

    QString title;
    const QRegularExpression h1Re(
        QStringLiteral("<h1[^>]*>(.*?)</h1>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const auto h1Match = h1Re.match(html);
    if (h1Match.hasMatch()) {
        title = stripHtmlTags(h1Match.captured(1));
    }
    if (title.isEmpty()) {
        const QRegularExpression ogTitleRe(
            QStringLiteral("<meta[^>]*property=[\"']og:title[\"'][^>]*content=[\"']([^\"']+)[\"'][^>]*>"),
            QRegularExpression::CaseInsensitiveOption);
        const auto ogMatch = ogTitleRe.match(html);
        if (ogMatch.hasMatch()) {
            title = decodeHtmlEntities(ogMatch.captured(1)).simplified();
        }
    }
    if (title.isEmpty()) {
        const QRegularExpression titleTagRe(
            QStringLiteral("<title[^>]*>(.*?)</title>"),
            QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
        const auto tMatch = titleTagRe.match(html);
        if (tMatch.hasMatch()) {
            title = stripHtmlTags(tMatch.captured(1));
        }
    }
    if (title.isEmpty()) {
        return {};
    }

    int servings = 4;
    const QString yieldStr = extractMicrodataMetaOrTag(html, QStringLiteral("recipeYield"));
    const auto ym = QRegularExpression(QStringLiteral("(\\d+)")).match(yieldStr);
    if (ym.hasMatch()) {
        servings = qBound(1, ym.captured(1).toInt(), 24);
    }

    const QString rawCat = extractMicrodataMetaOrTag(html, QStringLiteral("recipeCategory"));

    QVariantMap out;
    out.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    out.insert(QStringLiteral("title"), title);
    out.insert(QStringLiteral("category"), mapRecipeCategory(rawCat + QLatin1Char(' ') + title));
    out.insert(QStringLiteral("servings"), servings);
    out.insert(QStringLiteral("ingredients"), ingredients);
    out.insert(QStringLiteral("steps"), stepsList.join(QLatin1Char('\n')));
    if (!sourceUrl.isEmpty()) {
        out.insert(QStringLiteral("sourceUrl"), sourceUrl);
    }
    return out;
}

static QString normalizeVideoUrl(QString url)
{
    url = decodeHtmlEntities(url).trimmed();
    if (url.startsWith(QStringLiteral("//"))) {
        url = QStringLiteral("https:") + url;
    }
    if (!url.startsWith(QStringLiteral("http://")) && !url.startsWith(QStringLiteral("https://"))) {
        return {};
    }
    // Normalize youtube/youtube-nocookie embed or watch/?v= to standard watch?v= URL
    const QRegularExpression ytEmbedRe(QStringLiteral("youtube(?:-nocookie)?\\.com/embed/([A-Za-z0-9_-]{6,})"));
    const auto em = ytEmbedRe.match(url);
    if (em.hasMatch()) {
        return QStringLiteral("https://www.youtube.com/watch?v=%1").arg(em.captured(1));
    }
    const QRegularExpression ytWatchSlashRe(QStringLiteral("youtube\\.com/watch/\\?v=([A-Za-z0-9_-]{6,})"));
    const auto wm = ytWatchSlashRe.match(url);
    if (wm.hasMatch()) {
        return QStringLiteral("https://www.youtube.com/watch?v=%1").arg(wm.captured(1));
    }
    const QRegularExpression ytShortRe(QStringLiteral("youtu\\.be/([A-Za-z0-9_-]{6,})"));
    const auto sm = ytShortRe.match(url);
    if (sm.hasMatch()) {
        return QStringLiteral("https://www.youtube.com/watch?v=%1").arg(sm.captured(1));
    }
    return url;
}

static QString extractVideoUrlFromJsonValue(const QJsonValue &val)
{
    if (val.isString()) {
        return normalizeVideoUrl(val.toString());
    }
    if (val.isObject()) {
        const QJsonObject obj = val.toObject();
        const QString c = normalizeVideoUrl(obj.value(QStringLiteral("contentUrl")).toString());
        if (!c.isEmpty()) return c;
        const QString e = normalizeVideoUrl(obj.value(QStringLiteral("embedUrl")).toString());
        if (!e.isEmpty()) return e;
        const QString u = normalizeVideoUrl(obj.value(QStringLiteral("url")).toString());
        if (!u.isEmpty()) return u;
    }
    if (val.isArray()) {
        for (const QJsonValue &item : val.toArray()) {
            const QString found = extractVideoUrlFromJsonValue(item);
            if (!found.isEmpty()) return found;
        }
    }
    return {};
}

static QString extractVideoUrlFromHtml(const QString &html)
{
    // 1. Check JSON-LD VideoObject or Recipe.video
    const QRegularExpression scriptRe(
        QStringLiteral("<script[^>]*type=[\"']application/ld\\+json[\"'][^>]*>(.*?)</script>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto sit = scriptRe.globalMatch(html);
    while (sit.hasNext()) {
        const QJsonDocument doc = QJsonDocument::fromJson(sit.next().captured(1).trimmed().toUtf8());
        if (doc.isNull()) continue;
        const auto checkObj = [](const QJsonObject &o) -> QString {
            const QString t = o.value(QStringLiteral("@type")).toString();
            if (t.compare(QStringLiteral("VideoObject"), Qt::CaseInsensitive) == 0) {
                return extractVideoUrlFromJsonValue(o);
            }
            if (o.contains(QStringLiteral("video"))) {
                return extractVideoUrlFromJsonValue(o.value(QStringLiteral("video")));
            }
            return {};
        };
        if (doc.isObject()) {
            const QString v = checkObj(doc.object());
            if (!v.isEmpty()) return v;
            if (doc.object().contains(QStringLiteral("@graph"))) {
                for (const QJsonValue &gv : doc.object().value(QStringLiteral("@graph")).toArray()) {
                    const QString gvUrl = checkObj(gv.toObject());
                    if (!gvUrl.isEmpty()) return gvUrl;
                }
            }
        }
    }

    // 2. Check OpenGraph og:video meta tag
    const QRegularExpression ogVideoRe(
        QStringLiteral("<meta[^>]*property=[\"']og:video(?::url|:secure_url)?[\"'][^>]*content=[\"']([^\"']+)[\"'][^>]*>"),
        QRegularExpression::CaseInsensitiveOption);
    const auto ogm = ogVideoRe.match(html);
    if (ogm.hasMatch()) {
        const QString v = normalizeVideoUrl(ogm.captured(1));
        if (!v.isEmpty()) return v;
    }

    // 3. Fallback: embedded YouTube / youtube-nocookie / Vimeo iframe or direct watch URL
    const QRegularExpression iframeRe(
        QStringLiteral("(?:https?:)?//(?:www\\.)?(?:youtube(?:-nocookie)?\\.com/(?:embed/|watch/?\\?v=)[A-Za-z0-9_-]{6,}|youtu\\.be/[A-Za-z0-9_-]{6,}|player\\.vimeo\\.com/video/\\d+)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto im = iframeRe.match(html);
    if (im.hasMatch()) {
        return normalizeVideoUrl(im.captured(0));
    }

    // 4. Escaped JS/JSON YouTube embed or lazy-loaded YouTube thumbnail / data-video-id
    const QRegularExpression escapedYtRe(
        QStringLiteral("youtube(?:-nocookie)?\\.com\\\\/embed\\\\/([A-Za-z0-9_-]{6,})"),
        QRegularExpression::CaseInsensitiveOption);
    const auto eym = escapedYtRe.match(html);
    if (eym.hasMatch()) {
        return QStringLiteral("https://www.youtube.com/watch?v=%1").arg(eym.captured(1));
    }

    const QRegularExpression ytImgRe(
        QStringLiteral("(?:i\\.ytimg\\.com/vi/|data-(?:youtube|video)-id=[\"'])([A-Za-z0-9_-]{11})"),
        QRegularExpression::CaseInsensitiveOption);
    const auto yim = ytImgRe.match(html);
    if (yim.hasMatch()) {
        return QStringLiteral("https://www.youtube.com/watch?v=%1").arg(yim.captured(1));
    }
    return {};
}

static QStringList extractListItemsAfterHeading(const QString &html, const QString &headingPattern)
{
    const QRegularExpression headingRe(
        QStringLiteral("<h[1-6][^>]*>[^<]*(?:%1)[^<]*</h[1-6]>").arg(headingPattern),
        QRegularExpression::CaseInsensitiveOption);
    const auto hm = headingRe.match(html);
    if (!hm.hasMatch()) {
        return {};
    }
    const QString after = html.mid(hm.capturedEnd(), 8000);
    const QRegularExpression listRe(
        QStringLiteral("<(?:ul|ol)[^>]*>(.*?)</(?:ul|ol)>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const auto lm = listRe.match(after);
    if (!lm.hasMatch()) {
        return {};
    }
    QStringList items;
    const QRegularExpression liRe(
        QStringLiteral("<li[^>]*>(.*?)</li>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto it = liRe.globalMatch(lm.captured(1));
    while (it.hasNext()) {
        const QString txt = stripHtmlTags(it.next().captured(1));
        if (!txt.isEmpty()) {
            items << txt;
        }
    }
    return items;
}

static QVariantMap parseHeadingFallbackRecipeFromHtml(const QString &html, const QString &sourceUrl)
{
    const QStringList rawIngs = extractListItemsAfterHeading(
        html, QStringLiteral("MALZEMELER|Malzemeler|İÇİNDEKİLER|İçindekiler|INGREDIENTS|Ingredients"));
    const QStringList rawSteps = extractListItemsAfterHeading(
        html, QStringLiteral("HAZIRLANIŞI|Hazırlanışı|YAPILIŞI|Yapılışı|NASIL YAPILIR|Nasıl Yapılır|INSTRUCTIONS|Instructions"));
    if (rawIngs.isEmpty() && rawSteps.isEmpty()) {
        return {};
    }

    QString title;
    const QRegularExpression h1Re(
        QStringLiteral("<h1[^>]*>(.*?)</h1>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const auto h1m = h1Re.match(html);
    if (h1m.hasMatch()) {
        title = stripHtmlTags(h1m.captured(1));
    }
    if (title.isEmpty()) {
        return {};
    }

    QVariantList ingredients;
    for (const QString &line : rawIngs) {
        ingredients.append(RecipeBookEngine::parseSingleIngredientLine(line));
    }
    QStringList stepsList;
    int stepNo = 1;
    for (const QString &s : rawSteps) {
        stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(s);
    }

    QVariantMap out;
    out.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    out.insert(QStringLiteral("title"), title);
    out.insert(QStringLiteral("category"), mapRecipeCategory(title));
    out.insert(QStringLiteral("servings"), 4);
    out.insert(QStringLiteral("ingredients"), ingredients);
    out.insert(QStringLiteral("steps"), stepsList.join(QLatin1Char('\n')));
    if (!sourceUrl.isEmpty()) {
        out.insert(QStringLiteral("sourceUrl"), sourceUrl);
    }
    const QString videoUrl = extractVideoUrlFromHtml(html);
    if (!videoUrl.isEmpty()) {
        out.insert(QStringLiteral("videoUrl"), videoUrl);
    }
    return out;
}

QVariantMap RecipeBookEngine::parseRecipeFromHtml(const QString &html, const QString &sourceUrl)
{
    const QString pageVideoUrl = extractVideoUrlFromHtml(html);
    const QRegularExpression scriptRe(
        QStringLiteral("<script[^>]*type=[\"']application/ld\\+json[\"'][^>]*>(.*?)</script>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);

    auto it = scriptRe.globalMatch(html);
    while (it.hasNext()) {
        const QString jsonText = it.next().captured(1).trimmed();
        const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8());
        if (doc.isNull()) {
            continue;
        }
        const QJsonObject recObj = doc.isObject() ? findRecipeObject(doc.object()) : findRecipeObject(doc.array());
        if (recObj.isEmpty()) {
            continue;
        }

        const QString title = decodeHtmlEntities(recObj.value(QStringLiteral("name")).toString()).simplified();
        if (title.isEmpty()) {
            continue;
        }

        int servings = 4;
        const QJsonValue yieldVal = recObj.value(QStringLiteral("recipeYield"));
        QString yieldStr = yieldVal.isArray() ? yieldVal.toArray().first().toString() : yieldVal.toString();
        if (yieldVal.isDouble()) {
            servings = qBound(1, static_cast<int>(yieldVal.toDouble()), 24);
        } else {
            const auto ym = QRegularExpression(QStringLiteral("(\\d+)")).match(yieldStr);
            if (ym.hasMatch()) {
                servings = qBound(1, ym.captured(1).toInt(), 24);
            }
        }

        QVariantList ingredients;
        const QJsonArray ingArr = recObj.value(QStringLiteral("recipeIngredient")).toArray();
        for (const QJsonValue &iv : ingArr) {
            const QString line = decodeHtmlEntities(iv.toString()).simplified();
            if (!line.isEmpty()) {
                ingredients.append(parseSingleIngredientLine(line));
            }
        }
        // Fallback: some sites (e.g. Pakmaya) emit an empty JSON-LD Recipe skeleton while real lists are under HTML headings
        if (ingredients.isEmpty()) {
            const QStringList htmlIngs = extractListItemsAfterHeading(
                html, QStringLiteral("MALZEMELER|Malzemeler|İÇİNDEKİLER|İçindekiler|INGREDIENTS|Ingredients"));
            for (const QString &line : htmlIngs) {
                ingredients.append(parseSingleIngredientLine(line));
            }
        }

        QStringList stepsList;
        const QJsonValue instrVal = recObj.value(QStringLiteral("recipeInstructions"));
        if (instrVal.isString()) {
            const QString t = decodeHtmlEntities(instrVal.toString()).trimmed();
            if (!t.isEmpty()) {
                stepsList << t;
            }
        } else if (instrVal.isArray()) {
            int stepNo = 1;
            for (const QJsonValue &sv : instrVal.toArray()) {
                if (sv.isString()) {
                    const QString text = decodeHtmlEntities(sv.toString()).simplified();
                    if (!text.isEmpty()) {
                        stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(text);
                    }
                } else if (sv.isObject()) {
                    const QJsonObject stepObj = sv.toObject();
                    if (stepObj.contains(QStringLiteral("itemListElement"))) {
                        for (const QJsonValue &sub : stepObj.value(QStringLiteral("itemListElement")).toArray()) {
                            const QString subText = decodeHtmlEntities(
                                sub.isString() ? sub.toString() : sub.toObject().value(QStringLiteral("text")).toString())
                                                        .simplified();
                            if (!subText.isEmpty()) {
                                stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(subText);
                            }
                        }
                    } else {
                        const QString text = decodeHtmlEntities(stepObj.value(QStringLiteral("text")).toString()).simplified();
                        if (!text.isEmpty()) {
                            stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(text);
                        }
                    }
                }
            }
        }
        if (stepsList.isEmpty()) {
            const QStringList htmlSteps = extractListItemsAfterHeading(
                html, QStringLiteral("HAZIRLANIŞI|Hazırlanışı|YAPILIŞI|Yapılışı|NASIL YAPILIR|Nasıl Yapılır|INSTRUCTIONS|Instructions"));
            int stepNo = 1;
            for (const QString &s : htmlSteps) {
                stepsList << QStringLiteral("%1. %2").arg(stepNo++).arg(s);
            }
        }

        if (ingredients.isEmpty() && stepsList.isEmpty()) {
            continue;
        }

        QVariantMap out;
        out.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
        out.insert(QStringLiteral("title"), title);
        const QString rawCat = recObj.value(QStringLiteral("recipeCategory")).toString();
        out.insert(QStringLiteral("category"), mapRecipeCategory(rawCat + QLatin1Char(' ') + title));
        out.insert(QStringLiteral("servings"), servings);
        out.insert(QStringLiteral("ingredients"), ingredients);
        out.insert(QStringLiteral("steps"), stepsList.join(QLatin1Char('\n')));
        if (!sourceUrl.isEmpty()) {
            out.insert(QStringLiteral("sourceUrl"), sourceUrl);
        }
        const QString recVideo = extractVideoUrlFromJsonValue(recObj.value(QStringLiteral("video")));
        const QString finalVideo = !recVideo.isEmpty() ? recVideo : pageVideoUrl;
        if (!finalVideo.isEmpty()) {
            out.insert(QStringLiteral("videoUrl"), finalVideo);
        }
        return out;
    }

    QVariantMap micro = parseMicrodataRecipeFromHtml(html, sourceUrl);
    if (!micro.isEmpty()) {
        if (!pageVideoUrl.isEmpty() && !micro.contains(QStringLiteral("videoUrl"))) {
            micro.insert(QStringLiteral("videoUrl"), pageVideoUrl);
        }
        return micro;
    }

    return parseHeadingFallbackRecipeFromHtml(html, sourceUrl);
}

void RecipeBookEngine::importFromUrl(const QString &urlText)
{
    const QUrl url(urlText.trimmed());
    if (!url.isValid() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))) {
        setStatus(QStringLiteral("Geçerli bir http/https tarif bağlantısı girin."));
        return;
    }
    setBusy(true);
    setStatus(QStringLiteral("Tarif indiriliyor: %1").arg(url.host()));
    tryImportCandidateUrls({url.toString()}, 0);
}

void RecipeBookEngine::tryImportCandidateUrls(const QStringList &urls,
                                              int idx,
                                              const QVariantMap &fallbackRecipe,
                                              const QString &fallbackVideoUrl)
{
    auto commitRecipe = [this](QVariantMap rec, const QString &extraVideoUrl) {
        if (!rec.contains(QStringLiteral("videoUrl")) && !extraVideoUrl.isEmpty()) {
            rec.insert(QStringLiteral("videoUrl"), extraVideoUrl);
        }
        const QVariantList dups = findPotentialDuplicates(rec, 62);
        if (!dups.isEmpty()) {
            m_pendingDuplicateCandidate = rec;
            m_pendingDuplicates = dups;
            setBusy(false);
            emit pendingDuplicateChanged();
            const QVariantMap top = dups.first().toMap();
            setStatus(QStringLiteral("İnternetten gelen tarif mevcut '%1' tarifiyle %%2 benzer.")
                          .arg(top.value(QStringLiteral("existingTitle")).toString())
                          .arg(top.value(QStringLiteral("score")).toInt()));
            return;
        }
        m_allRecipes.prepend(rec);
        m_selectedIndex = 0;
        m_targetServings = rec.value(QStringLiteral("servings"), 4).toInt();
        saveToDisk();
        setBusy(false);
        emit recipesChanged();
        emit selectionChanged();
        const bool hasVideo = !rec.value(QStringLiteral("videoUrl")).toString().trimmed().isEmpty();
        setStatus(hasVideo
                      ? QStringLiteral("İnternetten videolu tarif eklendi: %1").arg(rec.value(QStringLiteral("title")).toString())
                      : QStringLiteral("İnternetten eklendi: %1").arg(rec.value(QStringLiteral("title")).toString()));
    };

    if (idx >= urls.size()) {
        if (!fallbackRecipe.isEmpty()) {
            commitRecipe(fallbackRecipe, fallbackVideoUrl);
            return;
        }
        setBusy(false);
        setStatus(QStringLiteral("Uygun schema.org/Recipe verisi içeren tarif sayfası bulunamadı."));
        return;
    }

    QNetworkRequest req(QUrl(urls.at(idx)));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolRecipeBook/0.1 (+https://zethropol.org)"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, urls, idx, fallbackRecipe, fallbackVideoUrl, commitRecipe]() {
        const QString html = QString::fromUtf8(reply->readAll());
        const bool ok = (reply->error() == QNetworkReply::NoError);
        reply->deleteLater();

        QVariantMap nextFallback = fallbackRecipe;
        if (ok) {
            const QVariantMap parsed = parseRecipeFromHtml(html, urls.at(idx));
            if (!parsed.isEmpty()) {
                const bool hasVideo = !parsed.value(QStringLiteral("videoUrl")).toString().trimmed().isEmpty();
                // Single-URL direct import or a recipe that already includes a video: commit immediately.
                if (urls.size() == 1 || hasVideo) {
                    commitRecipe(parsed, fallbackVideoUrl);
                    return;
                }
                // Multi-candidate search: keep first valid recipe as fallback while checking remaining results for a video recipe.
                if (nextFallback.isEmpty()) {
                    nextFallback = parsed;
                }
            }
        }
        tryImportCandidateUrls(urls, idx + 1, nextFallback, fallbackVideoUrl);
    });
}

void RecipeBookEngine::searchAndImportRecipe(const QString &query)
{
    const QString q = query.trimmed();
    if (q.isEmpty()) {
        setStatus(QStringLiteral("Aranacak yemek veya içecek adını girin."));
        return;
    }
    if (q.startsWith(QStringLiteral("http://")) || q.startsWith(QStringLiteral("https://"))) {
        importFromUrl(q);
        return;
    }

    setBusy(true);
    setStatus(QStringLiteral("İnternette tarif aranıyor: %1...").arg(q));

    QUrl searchUrl(QStringLiteral("https://html.duckduckgo.com/html/"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), q + QStringLiteral(" tarifi"));
    searchUrl.setQuery(uq);

    QNetworkRequest req(searchUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolRecipeBook/0.1"));
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        const QString html = QString::fromUtf8(reply->readAll());
        const bool ok = (reply->error() == QNetworkReply::NoError);
        reply->deleteLater();

        if (!ok) {
            setBusy(false);
            setStatus(QStringLiteral("İnternet araması yapılamadı (bağlantı yok veya engellendi)."));
            return;
        }

        QStringList candidates;
        QString searchVideoUrl;
        const QRegularExpression uddgRe(QStringLiteral("uddg=([^&\"']+)"));
        auto it = uddgRe.globalMatch(html);
        while (it.hasNext() && candidates.size() < 6) {
            const QString decoded = QUrl::fromPercentEncoding(it.next().captured(1).toUtf8());
            if (!decoded.startsWith(QStringLiteral("http"))) {
                continue;
            }
            const QString lowerUrl = decoded.toLower();
            if (lowerUrl.contains(QStringLiteral("youtube.com/watch"))
                || lowerUrl.contains(QStringLiteral("youtu.be/"))) {
                if (searchVideoUrl.isEmpty()) {
                    searchVideoUrl = normalizeVideoUrl(decoded);
                }
                continue;
            }
            candidates.append(decoded);
        }

        if (candidates.isEmpty()) {
            setBusy(false);
            setStatus(QStringLiteral("Arama sonucu bulunamadı; doğrudan tarif URL'si yapıştırabilirsiniz."));
            return;
        }
        tryImportCandidateUrls(candidates, 0, QVariantMap(), searchVideoUrl);
    });
}

static QString normalizeLocalPath(const QString &pathOrUrl)
{
    const QString t = pathOrUrl.trimmed();
    return t.startsWith(QStringLiteral("file://")) ? QUrl(t).toLocalFile() : t;
}

bool RecipeBookEngine::exportAllRecipes(const QString &format, const QString &outputPathOrUrl)
{
    const QString outPath = normalizeLocalPath(outputPathOrUrl);
    if (outPath.isEmpty()) {
        return false;
    }

    const QString fmt = format.trimmed().toLower();
    QByteArray data;
    if (fmt == QStringLiteral("md") || fmt == QStringLiteral("markdown")) {
        QString md = QStringLiteral("# Zethropol RecipeBook — Tarif Kitabı\n\n");
        for (const QVariant &v : m_allRecipes) {
            const QVariantMap r = v.toMap();
            md += QStringLiteral("## %1\n").arg(r.value(QStringLiteral("title")).toString());
            md += QStringLiteral("Kategori: %1 | Porsiyon: %2\n\n")
                      .arg(r.value(QStringLiteral("category")).toString())
                      .arg(r.value(QStringLiteral("servings"), 4).toInt());
            md += QStringLiteral("Malzemeler:\n");
            for (const QVariant &iv : r.value(QStringLiteral("ingredients")).toList()) {
                const QVariantMap ing = iv.toMap();
                md += QStringLiteral("- %1 %2 %3\n")
                          .arg(QString::number(ing.value(QStringLiteral("amount")).toDouble()),
                               ing.value(QStringLiteral("unit")).toString(),
                               ing.value(QStringLiteral("name")).toString());
            }
            md += QStringLiteral("\nHazırlanışı:\n") + r.value(QStringLiteral("steps")).toString()
                  + QStringLiteral("\n\n---\n\n");
        }
        data = md.toUtf8();
    } else {
        QJsonObject root;
        root.insert(QStringLiteral("format"), QStringLiteral("zethropol-recipe-book-v1"));
        root.insert(QStringLiteral("recipes"), QJsonArray::fromVariantList(m_allRecipes));
        data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    }

    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("Dışa aktarım dosyası yazılamadı: %1").arg(outPath));
        return false;
    }
    f.write(data);
    f.close();
    setStatus(QStringLiteral("%1 tarif dışa aktarıldı: %2").arg(m_allRecipes.size()).arg(QFileInfo(outPath).fileName()));
    return true;
}

QVariantList RecipeBookEngine::parseRecipesFromBookText(const QString &bookText)
{
    QVariantList result;

    // Repair legacy Turkish PDF font glyph shifts (common in MEB / older Windows PDFs)
    QString normalizedText = bookText;
    normalizedText.replace(QChar(0x0120), QChar(0x0130)); // Ġ -> İ
    normalizedText.replace(QChar(0x0121), QChar(0x015E)); // ġ -> Ş
    normalizedText.replace(QChar(0x0122), QChar(0x015F)); // Ģ -> ş
    normalizedText.replace(QChar(0xF0D8), QLatin1Char('-')); // Wingdings  -> -
    normalizedText.replace(QChar(0xF0B7), QLatin1Char('-')); // Symbol  -> -

    auto inferBookCategory = [](const QString &text, const QString &fallback) -> QString {
        const QString low = foldTurkishAscii(text);
        if (low.contains(QStringLiteral("corba"))) return QStringLiteral("Çorba");
        if (low.contains(QStringLiteral("salata")) || low.contains(QStringLiteral("meze")) || low.contains(QStringLiteral("soguk baslangic"))) return QStringLiteral("Salata");
        if (low.contains(QStringLiteral("tatli")) || low.contains(QStringLiteral("pasta")) || low.contains(QStringLiteral("kek"))
            || low.contains(QStringLiteral("kurabiye")) || low.contains(QStringLiteral("pelte")) || low.contains(QStringLiteral("kup"))
            || low.contains(QStringLiteral("melba")) || low.contains(QStringLiteral("elma")) || low.contains(QStringLiteral("ayva"))
            || low.contains(QStringLiteral("incir")) || low.contains(QStringLiteral("kayisi"))) return QStringLiteral("Tatlı");
        if (low.contains(QStringLiteral("kahvalti"))) return QStringLiteral("Kahvaltı");
        if (low.contains(QStringLiteral("icecek")) || low.contains(QStringLiteral("kahve")) || low.contains(QStringLiteral("smoothie"))) return QStringLiteral("Kahve & İçecek");
        if (low.contains(QStringLiteral("atistirmalik")) || low.contains(QStringLiteral("borek")) || low.contains(QStringLiteral("baslangic"))) return QStringLiteral("Atıştırmalık");
        if (low.contains(QStringLiteral("ana yemek")) || low.contains(QStringLiteral("pilav")) || low.contains(QStringLiteral("kofte"))) return QStringLiteral("Ana Yemek");
        return fallback;
    };

    auto isPageNumberOnly = [](const QString &s) -> bool {
        static const QRegularExpression numRe(QStringLiteral("^\\d{1,4}$"));
        return numRe.match(s.trimmed()).hasMatch();
    };

    auto isSectionHeadingText = [](const QString &s) -> QString {
        const QString low = foldTurkishAscii(s);
        if (low.contains(QStringLiteral("corbalar"))) return QStringLiteral("Çorba");
        if (low.contains(QStringLiteral("soguk baslangiclar")) || low.contains(QStringLiteral("salatalar")) || low.contains(QStringLiteral("mezeler"))) return QStringLiteral("Salata");
        if (low.contains(QStringLiteral("tatlilar")) || low.contains(QStringLiteral("meyve tatli"))) return QStringLiteral("Tatlı");
        if (low.contains(QStringLiteral("kahvaltilik"))) return QStringLiteral("Kahvaltı");
        if (low.contains(QStringLiteral("sicak baslangiclar")) || low.contains(QStringLiteral("atistirmaliklar"))) return QStringLiteral("Atıştırmalık");
        if (low.contains(QStringLiteral("ana yemekler")) || low.contains(QStringLiteral("pilavlar"))) return QStringLiteral("Ana Yemek");
        return {};
    };

    const QRegularExpression servingsRe(QStringLiteral("(\\d{1,2})\\s*(?:kişilik|kisilik|KİŞİLİK|KISILIK|porsiyon|servings?)"),
                                        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression dualColHeaderRe(
        QStringLiteral("^\\s*(MALZEMELER|Malzemeler|İÇİNDEKİLER|İçindekiler|INGREDIENTS|Ingredients)\\s{3,}(HAZIRLANIŞI|Hazırlanışı|HAZIRLANMASI|Hazırlanması|YAPILIŞI|Yapılışı|HAZIRLANIS|INSTRUCTIONS|Instructions)\\s*$"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);

    // Fast path ONLY when the paginated PDF actually uses 2-column ("MALZEMELER    HAZIRLANIŞI") layout
    if (normalizedText.contains(QLatin1Char('\f')) && dualColHeaderRe.match(normalizedText).hasMatch()) {
        const QStringList pages = normalizedText.split(QLatin1Char('\f'));
        QString currentSectionCategory = QStringLiteral("Ana Yemek");
        int pendingServings = 4;

        for (const QString &page : pages) {
            const QStringList rawLines = page.split(QLatin1Char('\n'));

            QStringList nonEmptyTrimmed;
            for (const QString &rl : rawLines) {
                const QString t = rl.trimmed();
                if (!t.isEmpty() && !isPageNumberOnly(t)) nonEmptyTrimmed << t;
            }
            if (nonEmptyTrimmed.isEmpty()) continue;

            const QString joinedPage = nonEmptyTrimmed.join(QLatin1Char(' '));
            const auto smPage = servingsRe.match(joinedPage);
            if (smPage.hasMatch() && nonEmptyTrimmed.size() <= 8
                && !joinedPage.contains(QStringLiteral("MALZEMELER"), Qt::CaseInsensitive)) {
                pendingServings = qBound(1, smPage.captured(1).toInt(), 24);
                continue;
            }
            if (nonEmptyTrimmed.size() <= 4 && !joinedPage.contains(QStringLiteral("MALZEMELER"), Qt::CaseInsensitive)) {
                const QString secCat = isSectionHeadingText(joinedPage);
                if (!secCat.isEmpty()) {
                    currentSectionCategory = secCat;
                }
                continue;
            }

            // Check for 2-column recipe header ("MALZEMELER     HAZIRLANIŞI")
            int headerIdx = -1;
            int splitCol = -1;
            for (int i = 0; i < rawLines.size(); ++i) {
                const auto m = dualColHeaderRe.match(rawLines.at(i));
                if (m.hasMatch()) {
                    headerIdx = i;
                    splitCol = qMax(18, static_cast<int>((m.capturedEnd(1) + m.capturedStart(2)) / 2));
                    break;
                }
            }

            if (headerIdx >= 0 && splitCol > 0) {
                QStringList titleParts;
                for (int i = 0; i < headerIdx; ++i) {
                    const QString t = rawLines.at(i).trimmed();
                    if (!t.isEmpty() && !isPageNumberOnly(t)) {
                        titleParts << t;
                    }
                }
                const QString title = titleParts.join(QLatin1Char(' ')).simplified();
                if (title.isEmpty()) continue;

                int servings = pendingServings;
                QVariantList ings;
                QStringList steps;
                QStringList footerNotes;
                bool leftInFooterNote = false;
                const QRegularExpression wideGapRe(QStringLiteral("^(.*\\S)\\s{3,}(\\S.*)$"));

                for (int i = headerIdx + 1; i < rawLines.size(); ++i) {
                    const QString &rl = rawLines.at(i);
                    const QString fullTrim = rl.trimmed();
                    if (fullTrim.isEmpty() || isPageNumberOnly(fullTrim)) continue;

                    const auto sm = servingsRe.match(fullTrim);
                    if (sm.hasMatch() && fullTrim.size() <= 20) {
                        servings = qBound(1, sm.captured(1).toInt(), 24);
                        continue;
                    }

                    // Split line cleanly using wide column gap first, falling back to midpoint column
                    QString leftPart;
                    QString rightPart;
                    int leadingSpaces = 0;
                    while (leadingSpaces < rl.size() && rl.at(leadingSpaces) == QLatin1Char(' ')) ++leadingSpaces;

                    const auto gapMatch = wideGapRe.match(rl);
                    if (gapMatch.hasMatch() && leadingSpaces < splitCol - 6) {
                        leftPart = gapMatch.captured(1).trimmed();
                        rightPart = gapMatch.captured(2).trimmed();
                    } else if (leadingSpaces >= splitCol - 6) {
                        rightPart = fullTrim;
                    } else {
                        leftPart = (rl.size() > splitCol ? rl.left(splitCol) : rl).trimmed();
                        rightPart = (rl.size() > splitCol ? rl.mid(splitCol) : QString()).trimmed();
                    }

                    if (isPageNumberOnly(leftPart)) leftPart.clear();
                    if (isPageNumberOnly(rightPart)) rightPart.clear();

                    if (!leftPart.isEmpty()) {
                        const QString lLow = leftPart.toLower();
                        if (lLow.startsWith(QStringLiteral("servise sunarken"))
                            || lLow.startsWith(QStringLiteral("lezzetin tadına"))
                            || lLow.startsWith(QStringLiteral("not:"))
                            || lLow.startsWith(QStringLiteral("püf nokta"))) {
                            leftInFooterNote = true;
                        }
                        if (leftInFooterNote) {
                            footerNotes << leftPart;
                        } else {
                            if (leadingSpaces >= 18 && rightPart.isEmpty() && leftPart.size() > 24) {
                                footerNotes << leftPart;
                            } else {
                                leftPart.remove(QRegularExpression(QStringLiteral("^[-*•]\\s*")));
                                if (!leftPart.isEmpty()) {
                                    ings.append(parseSingleIngredientLine(leftPart));
                                }
                            }
                        }
                    }

                    if (!rightPart.isEmpty()) {
                        const auto smR = servingsRe.match(rightPart);
                        if (smR.hasMatch() && rightPart.size() <= 20) {
                            servings = qBound(1, smR.captured(1).toInt(), 24);
                        } else {
                            steps << rightPart;
                        }
                    }
                }

                if (!footerNotes.isEmpty()) {
                    steps << QString();
                    steps << footerNotes.join(QLatin1Char(' '));
                }

                if (!ings.isEmpty() || !steps.isEmpty()) {
                    QVariantMap rec;
                    rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
                    rec.insert(QStringLiteral("title"), title);
                    rec.insert(QStringLiteral("category"), inferBookCategory(title, currentSectionCategory));
                    rec.insert(QStringLiteral("servings"), servings);
                    rec.insert(QStringLiteral("ingredients"), ings);
                    rec.insert(QStringLiteral("steps"), steps.join(QLatin1Char('\n')).trimmed());
                    result.append(rec);
                }
                pendingServings = 4;
            }
        }
        if (!result.isEmpty()) {
            return result;
        }
    }

    // Unified single-column multi-page PDF / MEB textbook / Markdown / TXT book parser
    normalizedText.replace(QLatin1Char('\f'), QLatin1Char('\n'));
    const QStringList lines = normalizedText.split(QLatin1Char('\n'));

    const QRegularExpression tocDotLineRe(QStringLiteral("\\.{4,}\\s*\\d+\\s*$"));
    const QRegularExpression numberedHeadingRe(QStringLiteral("^\\d+\\.\\d+(?:\\.\\d+)?\\.?\\s+(.+)$"));
    const QRegularExpression resCaptionRe(QStringLiteral("^(?:Resim|Şekil|Tablo)\\s+\\d"), QRegularExpression::CaseInsensitiveOption);

    QString currentSectionCategory = QStringLiteral("Ana Yemek");
    QString lastCandidateHeading;
    QString currentTitle;
    int currentServings = 4;
    QVariantList currentIngs;
    QStringList currentSteps;
    int mode = 0; // 0 = idle/header, 1 = ingredients, 2 = steps

    auto flush = [&]() {
        if (currentTitle.trimmed().isEmpty() || (currentIngs.isEmpty() && currentSteps.isEmpty())) {
            currentTitle.clear();
            currentServings = 4;
            currentIngs.clear();
            currentSteps.clear();
            mode = 0;
            return;
        }
        QVariantMap rec;
        rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
        rec.insert(QStringLiteral("title"), currentTitle.trimmed());
        rec.insert(QStringLiteral("category"), inferBookCategory(currentTitle, currentSectionCategory));
        rec.insert(QStringLiteral("servings"), currentServings);
        rec.insert(QStringLiteral("ingredients"), currentIngs);
        rec.insert(QStringLiteral("steps"), currentSteps.join(QLatin1Char('\n')).trimmed());
        result.append(rec);

        currentTitle.clear();
        currentServings = 4;
        currentIngs.clear();
        currentSteps.clear();
        mode = 0;
    };

    for (const QString &raw : lines) {
        QString line = raw.trimmed();
        if (line.isEmpty() || isPageNumberOnly(line) || tocDotLineRe.match(line).hasMatch() || resCaptionRe.match(line).hasMatch()) {
            continue;
        }

        const QString folded = foldTurkishAscii(line);

        // End active recipe when textbook assessment/evaluation/non-recipe sections start
        if (folded.startsWith(QStringLiteral("uygulama faaliyeti"))
            || folded.startsWith(QStringLiteral("olcme ve degerlendirme"))
            || folded.startsWith(QStringLiteral("modul degerlendirme"))
            || folded.startsWith(QStringLiteral("cevap anahtarlari"))
            || folded.startsWith(QStringLiteral("kaynakca"))
            || folded.startsWith(QStringLiteral("pisen urunde aranan"))) {
            flush();
            lastCandidateHeading.clear();
            continue;
        }

        if (line == QStringLiteral("---") || line.startsWith(QStringLiteral("### ")) || line.startsWith(QStringLiteral("## "))
            || line.startsWith(QStringLiteral("TARİF:")) || line.startsWith(QStringLiteral("Tarif:"))) {
            flush();
            if (line != QStringLiteral("---")) {
                line.remove(QRegularExpression(QStringLiteral("^(#+\\s*|TARİF:\\s*|Tarif:\\s*)")));
                currentTitle = line.trimmed();
                lastCandidateHeading = currentTitle;
            }
            continue;
        }

        const auto numHead = numberedHeadingRe.match(line);
        if (numHead.hasMatch()) {
            const QString headingTitle = numHead.captured(1).trimmed();
            const QString secCat = isSectionHeadingText(headingTitle);
            if (!secCat.isEmpty()) {
                currentSectionCategory = secCat;
            }
            if (!currentIngs.isEmpty() || !currentSteps.isEmpty()) {
                flush();
            }
            lastCandidateHeading = headingTitle;
            continue;
        }

        if (folded.startsWith(QStringLiteral("malzemeler")) || folded.startsWith(QStringLiteral("ingredients"))) {
            if (!currentIngs.isEmpty() || !currentSteps.isEmpty()) {
                flush();
            }
            if (currentTitle.isEmpty()) {
                currentTitle = lastCandidateHeading;
            }
            const auto sm = servingsRe.match(line);
            if (sm.hasMatch()) {
                currentServings = qBound(1, sm.captured(1).toInt(), 24);
            }
            mode = 1;
            continue;
        }

        if (folded.startsWith(QStringLiteral("hazirlanis"))
            || folded.startsWith(QStringLiteral("hazirlanma"))
            || folded.startsWith(QStringLiteral("yapilis"))
            || folded.startsWith(QStringLiteral("nasil yapilir"))
            || folded.startsWith(QStringLiteral("instructions"))) {
            if (mode == 1 || !currentTitle.isEmpty()) {
                mode = 2;
            }
            continue;
        }

        if (mode == 0) {
            if (line.size() >= 3 && line.size() <= 72 && !line.endsWith(QLatin1Char('.'))) {
                lastCandidateHeading = line;
            }
            continue;
        }

        if (mode == 1) {
            line.remove(QRegularExpression(QStringLiteral("^[-*•]\\s*")));
            if (!line.isEmpty()) {
                currentIngs.append(parseSingleIngredientLine(line));
            }
        } else if (mode == 2) {
            line.remove(QRegularExpression(QStringLiteral("^[-*•]\\s*")));
            if (!line.isEmpty()) {
                currentSteps.append(line);
            }
        }
    }
    flush();
    return result;
}

int RecipeBookEngine::importRecipesFromFile(const QString &filePathOrUrl)
{
    const QString path = normalizeLocalPath(filePathOrUrl);
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) {
        setStatus(QStringLiteral("Dosya bulunamadı: %1").arg(path));
        return 0;
    }

    const QString ext = fi.suffix().toLower();
    QVariantList imported;

    if (ext == QStringLiteral("json")) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            if (doc.isObject()) {
                imported = doc.object().value(QStringLiteral("recipes")).toArray().toVariantList();
            } else if (doc.isArray()) {
                imported = doc.array().toVariantList();
            }
        }
    } else if (ext == QStringLiteral("pdf")) {
        QProcess proc;
        proc.start(QStringLiteral("pdftotext"), {QStringLiteral("-layout"), path, QStringLiteral("-")});
        if (!proc.waitForFinished(30000) || proc.exitCode() != 0) {
            setStatus(QStringLiteral("PDF okunamadı (pdftotext / poppler kurulu olmalıdır)."));
            return 0;
        }
        QString extracted = QString::fromUtf8(proc.readAllStandardOutput());
        QString stripped = extracted;
        stripped.remove(QRegularExpression(QStringLiteral("[\\s\\f]+")));

        if (stripped.isEmpty()) {
            // Scanned image-only PDF detected (zero embedded text layer): try local OCR fallback
            const QString ppmBin = QStandardPaths::findExecutable(QStringLiteral("pdftoppm"));
            const QString tessBin = QStandardPaths::findExecutable(QStringLiteral("tesseract"));
            if (ppmBin.isEmpty() || tessBin.isEmpty()) {
                setStatus(QStringLiteral("Bu PDF taranmış görsel (metin katmanı yok). OCR için 'tesseract' ve 'tesseract-data-tur' paketleri gereklidir."));
                return 0;
            }

            // Detect whether Turkish OCR language pack is installed
            QString ocrLang = QStringLiteral("eng");
            QProcess langProc;
            langProc.start(tessBin, {QStringLiteral("--list-langs")});
            if (langProc.waitForFinished(5000)) {
                const QString langs = QString::fromUtf8(langProc.readAllStandardOutput() + langProc.readAllStandardError());
                if (langs.contains(QRegularExpression(QStringLiteral("\\btur\\b")))) {
                    ocrLang = QStringLiteral("tur+eng");
                }
            }

            QDir tmpBase(QDir::tempPath());
            const QString tmpSub = QStringLiteral("zepica_recipe_ocr_") + QUuid::createUuid().toString(QUuid::WithoutBraces);
            if (!tmpBase.mkpath(tmpSub)) {
                setStatus(QStringLiteral("Taranmış PDF için geçici OCR dizini oluşturulamadı."));
                return 0;
            }
            const QString tmpDirPath = tmpBase.filePath(tmpSub);
            QProcess ppmProc;
            ppmProc.start(ppmBin, {QStringLiteral("-png"), QStringLiteral("-r"), QStringLiteral("150"),
                                   path, QDir(tmpDirPath).filePath(QStringLiteral("page"))});
            if (!ppmProc.waitForFinished(60000) || ppmProc.exitCode() != 0) {
                QDir(tmpDirPath).removeRecursively();
                setStatus(QStringLiteral("Taranmış PDF görsellere dönüştürülemedi."));
                return 0;
            }

            QStringList pageImgs = QDir(tmpDirPath).entryList({QStringLiteral("page*.png")}, QDir::Files, QDir::Name);
            QStringList ocrPages;
            for (const QString &imgName : pageImgs) {
                QProcess ocrProc;
                ocrProc.start(tessBin, {QDir(tmpDirPath).filePath(imgName), QStringLiteral("stdout"),
                                        QStringLiteral("-l"), ocrLang, QStringLiteral("--psm"), QStringLiteral("3")});
                if (ocrProc.waitForFinished(15000) && ocrProc.exitCode() == 0) {
                    ocrPages << QString::fromUtf8(ocrProc.readAllStandardOutput());
                }
            }
            QDir(tmpDirPath).removeRecursively();

            extracted = ocrPages.join(QLatin1Char('\f'));
            imported = parseRecipesFromBookText(extracted);
            if (imported.isEmpty()) {
                setStatus(ocrLang == QStringLiteral("eng")
                              ? QStringLiteral("Taranmış görsel PDF (metin katmanı yok) OCR ile taranamadı; Türkçe OCR için 'tesseract-data-tur' kurmanız önerilir.")
                              : QStringLiteral("Taranmış görsel PDF OCR ile okundu ancak karmaşık dergi düzeninden temiz tarif ayrılamadı."));
                return 0;
            }
        } else {
            imported = parseRecipesFromBookText(extracted);
        }
    } else {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            imported = parseRecipesFromBookText(QString::fromUtf8(f.readAll()));
        }
    }

    if (imported.isEmpty()) {
        setStatus(QStringLiteral("Dosyada içe aktarılacak tarif bulunamadı."));
        return 0;
    }

    int added = 0;
    int skippedDuplicates = 0;
    for (const QVariant &v : imported) {
        QVariantMap rec = v.toMap();
        if (rec.value(QStringLiteral("title")).toString().trimmed().isEmpty()) {
            continue;
        }
        if (rec.value(QStringLiteral("id")).toString().isEmpty()) {
            rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
        }
        const QString existingCat = rec.value(QStringLiteral("category")).toString().trimmed();
        if (existingCat.isEmpty() || existingCat == QStringLiteral("Ana Yemek")) {
            rec.insert(QStringLiteral("category"), classifyRecipeCategory(rec));
        }
        if (!findPotentialDuplicates(rec, 80).isEmpty()) {
            ++skippedDuplicates;
            continue;
        }
        m_allRecipes.prepend(rec);
        added++;
    }

    if (added > 0) {
        m_selectedIndex = 0;
        saveToDisk();
        emit recipesChanged();
        emit selectionChanged();
    }
    setStatus(skippedDuplicates > 0
                  ? QStringLiteral("%1 tarif içe aktarıldı, %2 benzer/tekrar tarif atlandı (%3).").arg(added).arg(skippedDuplicates).arg(fi.fileName())
                  : QStringLiteral("%1 tarif içe aktarıldı (%2).").arg(added).arg(fi.fileName()));
    return added;
}

QStringList RecipeBookEngine::categories() const
{
    return {
        QStringLiteral("Çorba"),
        QStringLiteral("Ana Yemek"),
        QStringLiteral("Pilav & Makarna"),
        QStringLiteral("Hamur İşi & Börek"),
        QStringLiteral("Salata"),
        QStringLiteral("Kahvaltı"),
        QStringLiteral("Tatlı"),
        QStringLiteral("Atıştırmalık"),
        QStringLiteral("Kahve & İçecek")
    };
}

QVariantMap RecipeBookEngine::categoryCounts() const
{
    QVariantMap counts;
    counts.insert(QStringLiteral("Tümü"), m_allRecipes.size());
    for (const QString &cat : categories()) {
        counts.insert(cat, 0);
    }
    for (const QVariant &v : m_allRecipes) {
        const QString cat = v.toMap().value(QStringLiteral("category")).toString().trimmed();
        if (!cat.isEmpty()) {
            counts.insert(cat, counts.value(cat).toInt() + 1);
        }
    }
    return counts;
}

QStringList RecipeBookEngine::filterCategories() const
{
    QStringList list;
    list << QStringLiteral("Tümü");
    list << categories();
    return list;
}

static QString normalizeTurkishLower(QString text)
{
    text.replace(QChar(0x0130), QLatin1Char('i')); // İ -> i
    text.replace(QLatin1Char('I'), QChar(0x0131)); // I -> ı
    return text.toLower();
}

QString RecipeBookEngine::classifyRecipeCategory(const QVariantMap &recipe)
{
    const QString title = normalizeTurkishLower(recipe.value(QStringLiteral("title")).toString());
    const QString steps = normalizeTurkishLower(recipe.value(QStringLiteral("steps")).toString());

    QStringList ingParts;
    const QVariantList ings = recipe.value(QStringLiteral("ingredients")).toList();
    for (const QVariant &v : ings) {
        const QVariantMap m = v.toMap();
        const QString name = m.value(QStringLiteral("name")).toString();
        if (!name.isEmpty()) {
            ingParts << normalizeTurkishLower(name);
        }
    }
    const QString ingredients = ingParts.join(QLatin1Char(' '));

    struct CategoryRule {
        QString name;
        QStringList keywords;
    };

    static const QList<CategoryRule> rules = {
        {QStringLiteral("Çorba"), {
            QStringLiteral("çorba"), QStringLiteral("soup"), QStringLiteral("yayla"), QStringLiteral("ezogelin"),
            QStringLiteral("tarhana"), QStringLiteral("işkembe"), QStringLiteral("kelle paça"), QStringLiteral("düğün çorba"),
            QStringLiteral("şehriye çorba"), QStringLiteral("mercimek çorba"), QStringLiteral("domates çorba"),
            QStringLiteral("brokoli çorba"), QStringLiteral("mantar çorba"), QStringLiteral("et suyu"),
            QStringLiteral("tavuk suyu"), QStringLiteral("kemik suyu"), QStringLiteral("terbiye"),
            QStringLiteral("blenderdan geçir")
        }},
        {QStringLiteral("Tatlı"), {
            QStringLiteral("tatlı"), QStringLiteral("dessert"), QStringLiteral("kek"), QStringLiteral("cake"),
            QStringLiteral("pasta"), QStringLiteral("kurabiye"), QStringLiteral("cookie"), QStringLiteral("baklava"),
            QStringLiteral("sütlaç"), QStringLiteral("muhallebi"), QStringLiteral("kazandibi"), QStringLiteral("keşkül"),
            QStringLiteral("puding"), QStringLiteral("tiramisu"), QStringLiteral("cheesecake"), QStringLiteral("brownie"),
            QStringLiteral("sufle"), QStringLiteral("profiterol"), QStringLiteral("ekler"), QStringLiteral("helva"),
            QStringLiteral("aşure"), QStringLiteral("lokma"), QStringLiteral("revani"), QStringLiteral("tulumba"),
            QStringLiteral("künefe"), QStringLiteral("kadayıf"), QStringLiteral("güllaç"), QStringLiteral("şekerpare"),
            QStringLiteral("komposto"), QStringLiteral("hoşaf"), QStringLiteral("mousse"), QStringLiteral("tart"),
            QStringLiteral("turta"), QStringLiteral("waffle"), QStringLiteral("dondurma"), QStringLiteral("şerbet"),
            QStringLiteral("toz şeker"), QStringLiteral("pudra şekeri"), QStringLiteral("vanilya"), QStringLiteral("vanilin"),
            QStringLiteral("kabartma tozu"), QStringLiteral("kakao"), QStringLiteral("bitter çikolata"),
            QStringLiteral("sütlü çikolata"), QStringLiteral("krem şanti"), QStringLiteral("nişasta"),
            QStringLiteral("hindistan cevizi"), QStringLiteral("damla çikolata"), QStringLiteral("karamel"),
            QStringLiteral("magnolia"), QStringLiteral("trileçe"), QStringLiteral("türbanlı elma")
        }},
        {QStringLiteral("Kahve & İçecek"), {
            QStringLiteral("kahve"), QStringLiteral("coffee"), QStringLiteral("espresso"), QStringLiteral("latte"),
            QStringLiteral("cappuccino"), QStringLiteral("americano"), QStringLiteral("mocha"), QStringLiteral("v60"),
            QStringLiteral("chemex"), QStringLiteral("aeropress"), QStringLiteral("french press"), QStringLiteral("cold brew"),
            QStringLiteral("çay"), QStringLiteral("tea"), QStringLiteral("matcha"), QStringLiteral("limonata"),
            QStringLiteral("smoothie"), QStringLiteral("milkshake"), QStringLiteral("ayran"), QStringLiteral("şalgam"),
            QStringLiteral("boza"), QStringLiteral("sahlep"), QStringLiteral("salep"), QStringLiteral("sıcak çikolata"),
            QStringLiteral("kokteyl"), QStringLiteral("meyve suyu"), QStringLiteral("detoks suyu"), QStringLiteral("içecek"),
            QStringLiteral("drink")
        }},
        {QStringLiteral("Kahvaltı"), {
            QStringLiteral("kahvaltı"), QStringLiteral("breakfast"), QStringLiteral("menemen"), QStringLiteral("omlet"),
            QStringLiteral("sahanda"), QStringLiteral("mıhlama"), QStringLiteral("kuymak"), QStringLiteral("çılbır"),
            QStringLiteral("sucuklu"), QStringLiteral("pastırmalı"), QStringLiteral("tost"), QStringLiteral("krep"),
            QStringLiteral("pancake"), QStringLiteral("pankek"), QStringLiteral("granola"), QStringLiteral("yulaf lapası"),
            QStringLiteral("reçel"), QStringLiteral("marmelat"), QStringLiteral("kahvaltılık")
        }},
        {QStringLiteral("Hamur İşi & Börek"), {
            QStringLiteral("börek"), QStringLiteral("poğaça"), QStringLiteral("açma"), QStringLiteral("simit"),
            QStringLiteral("çörek"), QStringLiteral("gözleme"), QStringLiteral("katmer"), QStringLiteral("pide"),
            QStringLiteral("lahmacun"), QStringLiteral("pizza"), QStringLiteral("mantı"), QStringLiteral("ekmek"),
            QStringLiteral("bazlama"), QStringLiteral("lavaş"), QStringLiteral("milföy"), QStringLiteral("yufka"),
            QStringLiteral("hamur"), QStringLiteral("instant maya"), QStringLiteral("kuru maya"), QStringLiteral("yaş maya"),
            QStringLiteral("mayalan"), QStringLiteral("oklava"), QStringLiteral("merdane"), QStringLiteral("focaccia"),
            QStringLiteral("kruvasan"), QStringLiteral("pişi")
        }},
        {QStringLiteral("Pilav & Makarna"), {
            QStringLiteral("pilav"), QStringLiteral("makarna"), QStringLiteral("spagetti"), QStringLiteral("penne"),
            QStringLiteral("fettuccine"), QStringLiteral("lazanya"), QStringLiteral("risotto"), QStringLiteral("kuskus"),
            QStringLiteral("noodle"), QStringLiteral("tagliatelle"), QStringLiteral("ravioli"), QStringLiteral("gnocchi"),
            QStringLiteral("erişte"), QStringLiteral("al dente"), QStringLiteral("baldo pirinç"), QStringLiteral("basmati"),
            QStringLiteral("pesto")
        }},
        {QStringLiteral("Salata"), {
            QStringLiteral("salata"), QStringLiteral("salad"), QStringLiteral("kısır"), QStringLiteral("piyaz"),
            QStringLiteral("cacık"), QStringLiteral("humus"), QStringLiteral("haydari"), QStringLiteral("babagannuş"),
            QStringLiteral("şakşuka"), QStringLiteral("mücver"), QStringLiteral("meze"), QStringLiteral("tarator"),
            QStringLiteral("fava"), QStringLiteral("deniz börülcesi"), QStringLiteral("gavurdağı"), QStringLiteral("semizotu"),
            QStringLiteral("roka"), QStringLiteral("marul"), QStringLiteral("nar ekşisi"), QStringLiteral("sumak"),
            QStringLiteral("tabule"), QStringLiteral("fattuş")
        }},
        {QStringLiteral("Atıştırmalık"), {
            QStringLiteral("atıştırmalık"), QStringLiteral("snack"), QStringLiteral("cips"), QStringLiteral("kraker"),
            QStringLiteral("enerji topu"), QStringLiteral("patlamış mısır"), QStringLiteral("nugget"),
            QStringLiteral("soğan halkası"), QStringLiteral("patates kızartması"), QStringLiteral("kanepe"),
            QStringLiteral("bruschetta"), QStringLiteral("dip sos"), QStringLiteral("guacamole"), QStringLiteral("nachos"),
            QStringLiteral("grissini")
        }},
        {QStringLiteral("Ana Yemek"), {
            QStringLiteral("ana yemek"), QStringLiteral("köfte"), QStringLiteral("kebap"), QStringLiteral("kebab"),
            QStringLiteral("güveç"), QStringLiteral("sote"), QStringLiteral("haşlama"), QStringLiteral("fırında"),
            QStringLiteral("ızgara"), QStringLiteral("kavurma"), QStringLiteral("yahni"), QStringLiteral("türlü"),
            QStringLiteral("dolma"), QStringLiteral("sarma"), QStringLiteral("karnıyarık"), QStringLiteral("imam bayıldı"),
            QStringLiteral("musakka"), QStringLiteral("hünkar beğendi"), QStringLiteral("ali nazik"), QStringLiteral("iskender"),
            QStringLiteral("tantuni"), QStringLiteral("döner"), QStringLiteral("kuzu"), QStringLiteral("dana"),
            QStringLiteral("kıyma"), QStringLiteral("kuşbaşı"), QStringLiteral("biftek"), QStringLiteral("antrikot"),
            QStringLiteral("bonfile"), QStringLiteral("tavuk"), QStringLiteral("hindi"), QStringLiteral("balık"),
            QStringLiteral("somon"), QStringLiteral("levrek"), QStringLiteral("çipura"), QStringLiteral("hamsi"),
            QStringLiteral("karides"), QStringLiteral("kuru fasulye"), QStringLiteral("nohut"), QStringLiteral("barbunya"),
            QStringLiteral("taze fasulye"), QStringLiteral("bamya"), QStringLiteral("bezelye"), QStringLiteral("pırasa"),
            QStringLiteral("karnabahar"), QStringLiteral("patlıcan"), QStringLiteral("içli köfte"), QStringLiteral("oruk"),
            QStringLiteral("fajita"), QStringLiteral("köri"), QStringLiteral("şinitzel"), QStringLiteral("schnitzel"),
            QStringLiteral("steak"), QStringLiteral("stew"), QStringLiteral("curry")
        }}
    };

    QString bestCategory;
    int bestScore = 0;

    for (const auto &rule : rules) {
        int score = 0;
        for (const QString &kw : rule.keywords) {
            if (title.contains(kw)) {
                score += 4;
            }
            if (ingredients.contains(kw)) {
                score += 2;
            }
            if (steps.contains(kw)) {
                score += 1;
            }
        }
        if (score > bestScore) {
            bestScore = score;
            bestCategory = rule.name;
        }
    }

    if (bestScore > 0) {
        return bestCategory;
    }

    const QString existing = recipe.value(QStringLiteral("category")).toString().trimmed();
    return existing.isEmpty() ? QStringLiteral("Ana Yemek") : existing;
}

int RecipeBookEngine::recategorizeAllRecipes()
{
    int updated = 0;
    for (int i = 0; i < m_allRecipes.size(); ++i) {
        QVariantMap rec = m_allRecipes.at(i).toMap();
        const QString oldCat = rec.value(QStringLiteral("category")).toString().trimmed();
        const QString newCat = classifyRecipeCategory(rec);
        if (!newCat.isEmpty() && newCat != oldCat) {
            rec.insert(QStringLiteral("category"), newCat);
            m_allRecipes[i] = rec;
            ++updated;
        }
    }

    if (updated > 0) {
        saveToDisk();
        emit recipesChanged();
        emit selectionChanged();
        setStatus(QStringLiteral("%1 tarif tarandı, %2 tarifin kategorisi içeriklerine göre güncellendi.")
                      .arg(m_allRecipes.size())
                      .arg(updated));
    } else {
        setStatus(QStringLiteral("%1 tarif tarandı; tüm kategoriler zaten içerikleriyle uyumlu.")
                      .arg(m_allRecipes.size()));
    }
    return updated;
}
