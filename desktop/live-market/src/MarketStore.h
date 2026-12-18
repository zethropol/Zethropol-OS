#pragma once

#include "MarketTypes.h"
#include <QSqlDatabase>
#include <QString>
#include <QVector>

namespace Zethropol::LiveMarket {

class MarketStore {
public:
    static constexpr int kSchemaVersion = 5;

    explicit MarketStore(QString dbPath);
    ~MarketStore();

    bool open(QString *errorOut = nullptr);
    void close();
    bool isOpen() const;
    int schemaVersion() const;
    QString journalMode() const;
    QStringList tableNames() const;

    bool upsertProvider(const ProviderCapabilities &caps, QString *errorOut = nullptr);
    bool upsertQuotes(const QVector<Quote> &quotes, QString *errorOut = nullptr);
    QVector<Quote> loadLatestQuotes(QString *errorOut = nullptr) const;
    bool setFavorite(const QString &symbol, bool favorite, QString *errorOut = nullptr);
    bool upsertCandles(const QString &symbol, const QString &interval, const QVector<Candle> &candles, QString *errorOut = nullptr);
    QVector<Candle> loadCandles(const QString &symbol, const QString &interval, int limit = 100) const;

    // Alerts CRUD
    int addAlert(const AlertRule &rule, QString *errorOut = nullptr);
    QVector<AlertRule> loadAlerts() const;
    bool updateAlertLastTriggered(int alertId, const QDateTime &tsUtc, QString *errorOut = nullptr);
    bool removeAlert(int alertId, QString *errorOut = nullptr);

    // Portfolios CRUD
    int createPortfolio(const QString &name, const QString &baseCurrency = QStringLiteral("USD"), QString *errorOut = nullptr);
    QVector<Portfolio> loadPortfolios() const;
    bool removePortfolio(int portfolioId, QString *errorOut = nullptr);
    int addPortfolioAsset(int portfolioId, const QString &symbol, double quantity, double avgCost, QString *errorOut = nullptr);
    QVector<PortfolioAsset> loadPortfolioAssets(int portfolioId) const;
    bool removePortfolioAsset(int assetId, QString *errorOut = nullptr);

    // Dashboard layout persistence
    bool saveDashboardLayout(const QString &layoutId, const QString &name, const QString &configJson, QString *errorOut = nullptr);
    QString loadDashboardLayoutJson(const QString &layoutId) const;

    // Stage 3: Global catalog, provider mappings, economic indicators
    bool upsertCatalogInstrument(const Instrument &inst, QString *errorOut = nullptr);
    bool deactivateCatalogInstrument(const QString &instrumentId, QString *errorOut = nullptr);
    QVector<Instrument> loadCatalogInstruments(bool includeInactive = false) const;
    bool upsertEconomicIndicator(const EconomicIndicator &ind, QString *errorOut = nullptr);
    QVector<EconomicIndicator> loadEconomicIndicators() const;

    // Stage 4: News & Economic Calendar persistence
    bool upsertNewsItems(const QVector<NewsItem> &items, QString *errorOut = nullptr);
    QVector<NewsItem> loadNewsItems(int limit = 100) const;
    bool upsertCalendarEvents(const QVector<EconomicCalendarEvent> &events, QString *errorOut = nullptr);
    QVector<EconomicCalendarEvent> loadCalendarEvents(int limit = 100) const;

    // Stage 5: Settings, Archive Stats, Transactional Retention Cleanup, Backup Metadata
    QString dbPath() const { return m_dbPath; }
    // Stage 8.7: Safely purges legacy DEMO rows from quotes/news/calendar/providers
    // while strictly preserving user favorites, portfolios, alerts, settings, and all real data.
    int purgeDemoData(QString *errorOut = nullptr);

    // Stage 8.14: Persistent per-provider quota state (non-sensitive metadata in app_settings)
    bool saveProviderQuotaState(const ProviderQuotaState &state);
    ProviderQuotaState loadProviderQuotaState(const QString &providerId) const;

    bool integrityCheckOk() const;
    bool saveAppSettings(const AppSettings &settings, QString *errorOut = nullptr);
    AppSettings loadAppSettings() const;
    ArchiveStats archiveStats() const;
    int applyRetentionPolicy(const RetentionPolicy &policy, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(), QString *errorOut = nullptr);
    bool recordBackupMetadata(const BackupRecord &rec, QString *errorOut = nullptr);
    QVector<BackupRecord> loadBackupHistory() const;
    bool removeBackupMetadata(const QString &backupId, QString *errorOut = nullptr);

private:
    bool initSchema(QString *errorOut);

    QString m_dbPath;
    QString m_connectionName;
    bool m_open = false;
};

} // namespace Zethropol::LiveMarket
