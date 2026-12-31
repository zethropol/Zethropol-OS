#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class RecipeBookEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList recipes READ recipes NOTIFY recipesChanged)
    Q_PROPERTY(int totalRecipeCount READ totalRecipeCount NOTIFY recipesChanged)
    Q_PROPERTY(QVariantMap categoryCounts READ categoryCounts NOTIFY recipesChanged)
    Q_PROPERTY(QStringList categories READ categories CONSTANT)
    Q_PROPERTY(QStringList filterCategories READ filterCategories CONSTANT)
    Q_PROPERTY(QVariantList shoppingList READ shoppingList NOTIFY shoppingListChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY recipesChanged)
    Q_PROPERTY(QString categoryFilter READ categoryFilter WRITE setCategoryFilter NOTIFY recipesChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectionChanged)
    Q_PROPERTY(int targetServings READ targetServings WRITE setTargetServings NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedRecipe READ selectedRecipe NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList scaledIngredients READ scaledIngredients NOTIFY selectionChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QVariantMap pendingDuplicateCandidate READ pendingDuplicateCandidate NOTIFY pendingDuplicateChanged)
    Q_PROPERTY(QVariantList pendingDuplicates READ pendingDuplicates NOTIFY pendingDuplicateChanged)
    Q_PROPERTY(bool hasPendingDuplicate READ hasPendingDuplicate NOTIFY pendingDuplicateChanged)

public:
    explicit RecipeBookEngine(QObject *parent = nullptr);

    QVariantList recipes() const;
    int totalRecipeCount() const { return m_allRecipes.size(); }
    QVariantMap categoryCounts() const;
    QStringList categories() const;
    QStringList filterCategories() const;
    QVariantList shoppingList() const { return m_shoppingList; }
    QString searchQuery() const { return m_searchQuery; }
    QString categoryFilter() const { return m_categoryFilter; }
    int selectedIndex() const { return m_selectedIndex; }
    int targetServings() const { return m_targetServings; }
    QVariantMap selectedRecipe() const;
    QVariantList scaledIngredients() const;
    QString statusMessage() const { return m_statusMessage; }
    bool busy() const { return m_busy; }
    QVariantMap pendingDuplicateCandidate() const { return m_pendingDuplicateCandidate; }
    QVariantList pendingDuplicates() const { return m_pendingDuplicates; }
    bool hasPendingDuplicate() const { return !m_pendingDuplicateCandidate.isEmpty() && !m_pendingDuplicates.isEmpty(); }

    void setSearchQuery(const QString &q);
    void setCategoryFilter(const QString &cat);
    void setSelectedIndex(int idx);
    void setTargetServings(int servings);

    Q_INVOKABLE bool addRecipe(const QString &title,
                               const QString &category,
                               int baseServings,
                               const QString &ingredientsMultiline,
                               const QString &steps,
                               const QString &videoUrl = QString(),
                               bool forceDuplicate = false);
    Q_INVOKABLE QVariantList findPotentialDuplicates(const QVariantMap &candidateRecipe, int minScore = 62) const;
    Q_INVOKABLE QVariantList scanExistingDuplicates(int minScore = 65) const;
    Q_INVOKABLE bool resolvePendingDuplicate(const QString &action, const QString &targetRecipeId = QString());
    Q_INVOKABLE bool selectRecipeById(const QString &recipeId);
    Q_INVOKABLE bool updateSelectedRecipe(const QString &title,
                                          const QString &category,
                                          int baseServings,
                                          const QString &ingredientsMultiline,
                                          const QString &steps,
                                          const QString &videoUrl = QString());
    Q_INVOKABLE QString formatSelectedIngredientsForEdit() const;
    Q_INVOKABLE void deleteSelectedRecipe();
    Q_INVOKABLE void addSelectedToShoppingList();
    Q_INVOKABLE void toggleShoppingItem(int index);
    Q_INVOKABLE void clearShoppingList();
    Q_INVOKABLE void importFromUrl(const QString &urlText);
    Q_INVOKABLE void searchAndImportRecipe(const QString &query);
    Q_INVOKABLE bool exportAllRecipes(const QString &format, const QString &outputPathOrUrl);
    Q_INVOKABLE int importRecipesFromFile(const QString &filePathOrUrl);
    Q_INVOKABLE int recategorizeAllRecipes();

    static double scaleAmount(double baseAmount, int baseServings, int targetServings);
    static QVariantList parseIngredientsText(const QString &multiline);
    static QVariantMap parseRecipeFromHtml(const QString &html, const QString &sourceUrl = QString());
    static QVariantMap parseSingleIngredientLine(const QString &line);
    static QVariantList parseRecipesFromBookText(const QString &bookText);
    static QVariantMap evaluateRecipeSimilarity(const QVariantMap &candidate, const QVariantMap &existing);
    static QString classifyRecipeCategory(const QVariantMap &recipe);

signals:
    void recipesChanged();
    void shoppingListChanged();
    void selectionChanged();
    void statusMessageChanged();
    void busyChanged();
    void pendingDuplicateChanged();

private:
    void setStatus(const QString &msg);
    void setBusy(bool b);
    void tryImportCandidateUrls(const QStringList &urls,
                                int idx,
                                const QVariantMap &fallbackRecipe = QVariantMap(),
                                const QString &fallbackVideoUrl = QString());
    void seedDefaults();
    void loadFromDisk();
    void saveToDisk() const;
    QString storageFilePath() const;

    QVariantList m_allRecipes;
    QVariantList m_shoppingList;
    QString m_searchQuery;
    QString m_categoryFilter = QStringLiteral("Tümü");
    int m_selectedIndex = 0;
    int m_targetServings = 4;
    QString m_statusMessage = QStringLiteral("Tarif defteri hazır.");
    bool m_busy = false;
    QVariantMap m_pendingDuplicateCandidate;
    QVariantList m_pendingDuplicates;
    QNetworkAccessManager m_nam;
};
