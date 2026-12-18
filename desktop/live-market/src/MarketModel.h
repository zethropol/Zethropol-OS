#pragma once

#include "MarketEngine.h"
#include <QAbstractListModel>
#include <QVariantList>

namespace Zethropol::LiveMarket {

class MarketModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString selectedCategory READ selectedCategory WRITE setSelectedCategory NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString activeSymbol READ activeSymbol NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap activeAssetDetail READ activeAssetDetail NOTIFY statusChanged)
    Q_PROPERTY(QString connectionTestStatus READ connectionTestStatus NOTIFY connectionTestChanged)
    Q_PROPERTY(QString activeProvider READ activeProvider NOTIFY statusChanged)
    Q_PROPERTY(QString lastUpdatedText READ lastUpdatedText NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)
    Q_PROPERTY(QString providerStatusLabel READ providerStatusLabel NOTIFY statusChanged)
    Q_PROPERTY(int lastLatencyMs READ lastLatencyMs NOTIFY statusChanged)
    Q_PROPERTY(bool secretStoreAvailable READ secretStoreAvailable NOTIFY statusChanged)
    Q_PROPERTY(bool isDemoMode READ isDemoMode NOTIFY statusChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY summaryChanged)
    Q_PROPERTY(QVariantList favorites READ favorites NOTIFY summaryChanged)
    Q_PROPERTY(QVariantList gainers READ gainers NOTIFY summaryChanged)
    Q_PROPERTY(QVariantList losers READ losers NOTIFY summaryChanged)
    Q_PROPERTY(QVariantList marketSessions READ marketSessions NOTIFY summaryChanged)
    Q_PROPERTY(QVariantList activeCandlesVariant READ activeCandlesVariant NOTIFY candlesChanged)
    Q_PROPERTY(QVariantList providersList READ providersList NOTIFY statusChanged)
    Q_PROPERTY(QVariantList alertsList READ alertsList NOTIFY alertsChanged)
    Q_PROPERTY(QVariantList portfoliosList READ portfoliosList NOTIFY portfoliosChanged)
    Q_PROPERTY(QVariantList newsList READ newsList NOTIFY newsChanged)
    Q_PROPERTY(QVariantList calendarList READ calendarList NOTIFY calendarChanged)
    Q_PROPERTY(QVariantList economicIndicatorsList READ economicIndicatorsList NOTIFY economicIndicatorsChanged)
    Q_PROPERTY(QVariantList symbolDiagnosticsList READ symbolDiagnosticsList NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap archiveStatsMap READ archiveStatsMap NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap appSettingsMap READ appSettingsMap NOTIFY statusChanged)
    Q_PROPERTY(bool maintenanceBusy READ maintenanceBusy NOTIFY maintenanceChanged)
    Q_PROPERTY(QString maintenanceStatus READ maintenanceStatus NOTIFY maintenanceChanged)

public:
    enum Roles {
        SymbolRole = Qt::UserRole + 1,
        NameRole,
        CategoryRole,
        CurrencyRole,
        PriceRole,
        ChangePercentRole,
        HighRole,
        LowRole,
        VolumeRole,
        ProviderIdRole,
        IsDemoRole,
        IsFavoriteRole,
        HasPriceRole,
        StatusLabelRole,
    };

    explicit MarketModel(MarketEngine *engine, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString selectedCategory() const { return m_selectedCategory; }
    void setSelectedCategory(const QString &category);
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    QString activeSymbol() const;
    QVariantMap activeAssetDetail() const;
    QString connectionTestStatus() const { return m_connectionTestStatus; }
    QString activeProvider() const;
    QString lastUpdatedText() const;
    QString lastError() const;
    QString providerStatusLabel() const;
    int lastLatencyMs() const;
    bool secretStoreAvailable() const;
    bool isDemoMode() const;
    int totalCount() const { return m_filtered.size(); }

    QVariantList favorites() const;
    QVariantList gainers() const;
    QVariantList losers() const;
    QVariantList marketSessions() const;
    QVariantList activeCandlesVariant() const;
    QVariantList providersList() const;
    QVariantList alertsList() const;
    QVariantList portfoliosList() const;
    QVariantList newsList() const;
    QVariantList calendarList() const;
    QVariantList economicIndicatorsList() const;
    QVariantList symbolDiagnosticsList() const;
    QVariantMap archiveStatsMap() const;
    QVariantMap appSettingsMap() const;
    bool maintenanceBusy() const;
    QString maintenanceStatus() const;

    Q_INVOKABLE int runArchiveCleanup();
    Q_INVOKABLE bool startAsyncArchiveCleanup();
    Q_INVOKABLE QString createEncryptedBackupNow(const QString &backupDir);

    Q_INVOKABLE void setNewsFilter(const QString &language, const QString &country, const QString &importance);
    Q_INVOKABLE void setCalendarFilter(const QString &country, const QString &importance);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void switchProvider(const QString &providerId);
    Q_INVOKABLE void selectSymbol(const QString &symbol);
    Q_INVOKABLE void selectSymbolWithInterval(const QString &symbol, const QString &interval);
    Q_INVOKABLE void testProviderConnection(const QString &providerId);
    Q_INVOKABLE void toggleFavorite(const QString &symbol);
    Q_INVOKABLE bool hasApiKey(const QString &providerId) const;
    Q_INVOKABLE QString saveApiKey(const QString &providerId, const QString &apiKey);
    Q_INVOKABLE bool removeApiKey(const QString &providerId);
    Q_INVOKABLE int addAlert(const QString &symbol, const QString &condition, double threshold);
    Q_INVOKABLE bool removeAlert(int alertId);
    Q_INVOKABLE int createPortfolio(const QString &name, const QString &baseCurrency);
    Q_INVOKABLE bool removePortfolio(int portfolioId);
    Q_INVOKABLE int addPortfolioAsset(int portfolioId, const QString &symbol, double quantity, double avgCost);
    Q_INVOKABLE bool removePortfolioAsset(int assetId);
    Q_INVOKABLE QVariantList portfolioAssets(int portfolioId) const;
    Q_INVOKABLE QVariantList portfolioBreakdown(int portfolioId) const;
    Q_INVOKABLE bool saveDashboardLayout(const QString &configJson);
    Q_INVOKABLE QString loadDashboardLayout() const;
    Q_INVOKABLE QString exportDiagnosticsReportJson(const QString &filePath = QString()) const;

signals:
    void filterChanged();
    void statusChanged();
    void summaryChanged();
    void candlesChanged();
    void alertsChanged();
    void portfoliosChanged();
    void connectionTestChanged();
    void newsChanged();
    void calendarChanged();
    void economicIndicatorsChanged();
    void maintenanceChanged();

private:
    void rebuildFiltered();
    static QVariantMap quoteToMap(const Quote &q);

    MarketEngine *m_engine = nullptr;
    QString m_selectedCategory = QStringLiteral("all");
    QString m_searchQuery;
    QString m_connectionTestStatus;
    QString m_newsLang = QStringLiteral("all");
    QString m_newsCountry = QStringLiteral("all");
    QString m_newsImportance = QStringLiteral("all");
    QString m_calCountry = QStringLiteral("all");
    QString m_calImportance = QStringLiteral("all");
    QVector<Quote> m_filtered;
};

} // namespace Zethropol::LiveMarket
