#pragma once

#include "AlertEngine.h"
#include "ISecretStore.h"
#include "MarketStore.h"
#include "ProviderManager.h"
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <atomic>

namespace Zethropol::LiveMarket {

class MarketEngine : public QObject {
    Q_OBJECT
public:
    MarketEngine(ProviderManager *providers, MarketStore *store, ISecretStore *secrets = nullptr, QNetworkAccessManager *nam = nullptr, QObject *parent = nullptr);

    void setRefreshIntervalSeconds(int seconds);
    int refreshIntervalSeconds() const;
    void setFallbackProviderId(const QString &providerId) { m_fallbackProviderId = providerId; }
    QString fallbackProviderId() const { return m_fallbackProviderId; }
    void start();
    void stop();
    void refreshNow(const QString &providerId = QStringLiteral("bitstamp"));
    void fetchCandlesFor(const QString &symbol, const QString &providerId = QStringLiteral("bitstamp"), const QString &interval = QStringLiteral("1h"));
    void testProviderConnection(const QString &providerId, std::function<void(bool ok, const QString &message)> callback);

    QVector<Quote> cachedQuotes() const { return m_quotes; }
    QVector<Candle> activeCandles() const { return m_candles; }
    QString activeSymbol() const { return m_activeSymbol; }
    QString activeProviderId() const { return m_activeProviderId; }
    QDateTime lastUpdatedUtc() const { return m_lastUpdatedUtc; }
    QString lastError() const { return m_lastError; }
    QString providerStatusLabel() const;
    bool isProviderInQuotaCooldown(const QString &providerId, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc()) const;
    QString providerQuotaStatusLabel(const QString &providerId, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc()) const;
    ProviderQuotaState providerQuotaState(const QString &providerId) const;
    void markProviderQuotaCooldown(const QString &providerId, int retryAfterSec = 60, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(), bool isDaily = false);
    void recordProviderCreditsSpent(const QString &providerId, int cost, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    bool tryReserveProviderCredits(const QString &providerId, int cost, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    void reconcileProviderCreditHeaders(const QString &providerId, int creditsUsed, int creditsLeft, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    int computeTwelveDataRefreshIntervalMs() const;
    QStringList nextTwelveDataRoundRobinBatch(int maxCount = 4);
    QStringList twelveDataQueue() const { return m_twelveDataQueue; }
    QVector<SymbolDiagnostic> symbolDiagnostics() const;
    void applyProviderQuotaState(const ProviderQuotaState &state);
    void syncTwelveDataQuota();
    int lastLatencyMs() const { return m_lastLatencyMs; }
    bool isDemoMode() const { return m_isDemoMode; }
    bool toggleFavorite(const QString &symbol);

    // BYOK secret management (strictly via ISecretStore, fail-closed)
    bool isSecretStoreAvailable() const;
    bool hasProviderApiKey(const QString &providerId) const;
    bool saveProviderApiKey(const QString &providerId, const QString &apiKey, QString *errorOut = nullptr);
    bool removeProviderApiKey(const QString &providerId, QString *errorOut = nullptr);

    // Alerts, Portfolios, Dashboard layouts
    QVector<AlertRule> alerts() const;
    int addAlert(const QString &symbol, const QString &condition, double threshold, int cooldownSec = 300);
    bool removeAlert(int alertId);

    QVector<Portfolio> portfolios() const;
    int createPortfolio(const QString &name, const QString &baseCurrency = QStringLiteral("USD"));
    bool removePortfolio(int portfolioId);
    int addPortfolioAsset(int portfolioId, const QString &symbol, double quantity, double avgCost);
    QVector<PortfolioAsset> portfolioAssets(int portfolioId) const;
    bool removePortfolioAsset(int assetId);
    double computePortfolioValue(int portfolioId) const;
    QVariantList computePortfolioBreakdown(int portfolioId) const;
    QVariantMap assetDetail(const QString &symbol) const;

    bool saveDashboardLayout(const QString &layoutId, const QString &configJson);
    QString loadDashboardLayout(const QString &layoutId) const;
    QVector<ProviderCapabilities> providerCapabilities() const;

    // Stage 5: Settings, Archive Stats & Retention
    AppSettings loadSettings() const;
    bool saveSettings(const AppSettings &settings);
    ArchiveStats archiveStats() const;
    int runRetentionCleanup();
    bool isMaintenanceBusy() const { return m_maintenanceBusy.load(); }
    QString maintenanceStatus() const { return m_maintenanceStatus; }
    bool startAsyncBackup(const QString &backupDir);
    bool startAsyncRetentionCleanup();
    bool checkScheduledMaintenance(const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    void refreshLiveNews();
    void refreshLiveCalendar();
    void refreshEcbIndicator();
    void refreshWorldBankIndicators();
    void refreshFredIndicators();
    void refreshTcmbEvdsIndicators();
    void refreshEiaEnergyStatistics();
    QVector<NewsItem> cachedNews() const;
    QVector<EconomicCalendarEvent> cachedCalendarEvents() const;
    QVector<EconomicIndicator> cachedEconomicIndicators() const;
    MarketStore *store() const { return m_store; }
    ISecretStore *secretStore() const { return m_secrets; }

signals:
    void quotesUpdated();
    void candlesUpdated();
    void statusChanged();
    void alertsChanged();
    void portfoliosChanged();
    void maintenanceChanged();
    void newsUpdated();
    void calendarUpdated();
    void economicIndicatorsUpdated();
    void errorOccurred(const QString &message);

private:
    static QString secretKeyForProvider(const QString &providerId);
    void evaluateAlerts();

    ProviderManager *m_providers = nullptr;
    MarketStore *m_store = nullptr;
    ISecretStore *m_secrets = nullptr;
    QNetworkAccessManager *m_nam = nullptr;
    AlertEngine m_alertEngine;
    QTimer m_timer;
    QTimer m_twelveDataTimer;
    QTimer m_maintenanceTimer;
    QTimer m_newsTimer;
    QTimer m_calendarTimer;
    QTimer m_economicTimer;
    std::atomic<bool> m_maintenanceBusy{false};
    QString m_maintenanceStatus;
    QDateTime m_lastAutoBackupUtc;
    QVector<Quote> m_quotes;
    QVector<Candle> m_candles;
    QString m_activeSymbol = QStringLiteral("BTCUSDT");
    QString m_activeProviderId = QStringLiteral("bitstamp");
    QString m_fallbackProviderId;
    QHash<QString, QDateTime> m_providerCooldownUntilUtc;
    QHash<QString, ProviderQuotaState> m_quotaStates;
    QHash<QString, QDateTime> m_providerLastRefreshUtc;
    QStringList m_twelveDataQueue;
    int m_twelveDataCursor = 0;
    QHash<QString, SymbolDiagnostic> m_symbolDiagnostics;
    QDateTime m_lastUpdatedUtc;
    QString m_lastError;
    int m_lastLatencyMs = 0;
    bool m_isDemoMode = false;
};

} // namespace Zethropol::LiveMarket
