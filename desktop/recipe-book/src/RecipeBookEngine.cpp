#include "RecipeBookEngine.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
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
                                 const QString &steps)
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

    m_allRecipes.append(rec);
    saveToDisk();
    emit recipesChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Tarif eklendi: %1").arg(title.trimmed()));
    return true;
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
