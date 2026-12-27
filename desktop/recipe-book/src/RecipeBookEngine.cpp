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
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <cmath>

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
                                 const QString &videoUrl)
{
    if (title.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Tarif adı boş olamaz."));
        return false;
    }
    QVariantMap rec;
    rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    rec.insert(QStringLiteral("title"), title.trimmed());
    rec.insert(QStringLiteral("category"), category.trimmed().isEmpty() ? QStringLiteral("Ana Yemek") : category.trimmed());
    rec.insert(QStringLiteral("servings"), qBound(1, baseServings, 24));
    rec.insert(QStringLiteral("ingredients"), parseIngredientsText(ingredientsMultiline));
    rec.insert(QStringLiteral("steps"), steps.trimmed());
    if (!videoUrl.trimmed().isEmpty()) {
        rec.insert(QStringLiteral("videoUrl"), videoUrl.trimmed());
    }

    m_allRecipes.append(rec);
    saveToDisk();
    emit recipesChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Tarif eklendi: %1").arg(title.trimmed()));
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
    const QStringList lines = bookText.split(QLatin1Char('\n'));

    QString currentTitle;
    QVariantList currentIngs;
    QStringList currentSteps;
    int mode = 0; // 0 = header/title, 1 = ingredients, 2 = steps

    auto flush = [&]() {
        if (currentTitle.trimmed().isEmpty() || (currentIngs.isEmpty() && currentSteps.isEmpty())) {
            currentTitle.clear();
            currentIngs.clear();
            currentSteps.clear();
            mode = 0;
            return;
        }
        QVariantMap rec;
        rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
        rec.insert(QStringLiteral("title"), currentTitle.trimmed());
        rec.insert(QStringLiteral("category"), QStringLiteral("Ana Yemek"));
        rec.insert(QStringLiteral("servings"), 4);
        rec.insert(QStringLiteral("ingredients"), currentIngs);
        rec.insert(QStringLiteral("steps"), currentSteps.join(QLatin1Char('\n')));
        result.append(rec);

        currentTitle.clear();
        currentIngs.clear();
        currentSteps.clear();
        mode = 0;
    };

    for (const QString &raw : lines) {
        QString line = raw.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        if (line == QStringLiteral("---") || line.startsWith(QStringLiteral("### ")) || line.startsWith(QStringLiteral("## "))
            || line.startsWith(QStringLiteral("TARİF:")) || line.startsWith(QStringLiteral("Tarif:"))) {
            if (!currentTitle.isEmpty()) {
                flush();
            }
            if (line != QStringLiteral("---")) {
                line.remove(QRegularExpression(QStringLiteral("^(#+\\s*|TARİF:\\s*|Tarif:\\s*)")));
                currentTitle = line.trimmed();
            }
            continue;
        }

        const QString lower = line.toLower();
        if (lower.startsWith(QStringLiteral("malzemeler")) || lower.startsWith(QStringLiteral("ingredients"))) {
            mode = 1;
            continue;
        }
        if (lower.startsWith(QStringLiteral("hazırlanış")) || lower.startsWith(QStringLiteral("yapılış"))
            || lower.startsWith(QStringLiteral("instructions")) || lower.startsWith(QStringLiteral("hazirlanis"))) {
            mode = 2;
            continue;
        }

        if (currentTitle.isEmpty()) {
            currentTitle = line;
            continue;
        }
        if (mode == 1) {
            line.remove(QRegularExpression(QStringLiteral("^[-*•]\\s*")));
            if (!line.isEmpty()) {
                currentIngs.append(parseSingleIngredientLine(line));
            }
        } else if (mode == 2) {
            currentSteps.append(line);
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
        proc.start(QStringLiteral("pdftotext"), {path, QStringLiteral("-")});
        if (!proc.waitForFinished(30000) || proc.exitCode() != 0) {
            setStatus(QStringLiteral("PDF okunamadı (pdftotext / poppler kurulu olmalıdır)."));
            return 0;
        }
        imported = parseRecipesFromBookText(QString::fromUtf8(proc.readAllStandardOutput()));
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
    for (const QVariant &v : imported) {
        QVariantMap rec = v.toMap();
        if (rec.value(QStringLiteral("title")).toString().trimmed().isEmpty()) {
            continue;
        }
        if (rec.value(QStringLiteral("id")).toString().isEmpty()) {
            rec.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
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
    setStatus(QStringLiteral("%1 tarif içe aktarıldı (%2).").arg(added).arg(fi.fileName()));
    return added;
}
