#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QTimeZone>
#include <QVector>

namespace Zethropol::LiveMarket {

enum class AssetCategory {
    Crypto,
    Forex,
    Metals,
    Bist,
    UsEquities,
    EuEquities,
    AsiaEquities,
    Indices,
    Energy,
    Agriculture,
    Economic,
};

inline QString categoryToString(AssetCategory cat)
{
    switch (cat) {
    case AssetCategory::Crypto: return QStringLiteral("crypto");
    case AssetCategory::Forex: return QStringLiteral("forex");
    case AssetCategory::Metals: return QStringLiteral("metals");
    case AssetCategory::Bist: return QStringLiteral("bist");
    case AssetCategory::UsEquities: return QStringLiteral("us");
    case AssetCategory::EuEquities: return QStringLiteral("eu");
    case AssetCategory::AsiaEquities: return QStringLiteral("asia");
    case AssetCategory::Indices: return QStringLiteral("indices");
    case AssetCategory::Energy: return QStringLiteral("energy");
    case AssetCategory::Agriculture: return QStringLiteral("agriculture");
    case AssetCategory::Economic: return QStringLiteral("economic");
    }
    return QStringLiteral("crypto");
}

enum class DataFreshness {
    Fresh,
    Stale,
    Offline,
    MarketClosed,
};

inline QString freshnessToString(DataFreshness f)
{
    switch (f) {
    case DataFreshness::Fresh: return QStringLiteral("fresh");
    case DataFreshness::Stale: return QStringLiteral("stale");
    case DataFreshness::Offline: return QStringLiteral("offline");
    case DataFreshness::MarketClosed: return QStringLiteral("market_closed");
    }
    return QStringLiteral("offline");
}

struct ProviderCapabilities {
    QString providerId;
    QString displayName;
    bool requiresApiKey = false;
    bool supportsBatch = false;
    bool supportsOhlc = false;
    int recommendedRefreshSeconds = 15;
    QStringList supportedCategories;
    QString licenseNote;
    QString delayNote;
};

struct Instrument {
    QString instrumentId; // Unique: e.g. "BINANCE:BTCUSDT", "NASDAQ:AAPL", "BIST:THYAO"
    QString symbol;
    QString name;
    QString category; // crypto, forex, metals, bist, us, eu, asia, indices, energy, agriculture, economic
    QString exchange;
    QString currency = QStringLiteral("USD");
    QString providerId;
    bool active = true;
    bool isFavorite = false;
};

struct ProviderSymbolMapping {
    QString instrumentId;
    QString providerId;
    QString providerSymbol;
    int priority = 1; // 1 = primary, 2 = fallback
    bool supportsQuote = true;
    bool supportsOhlc = false;
};

struct EconomicIndicator {
    QString indicatorId;
    QString name;
    QString country;
    double value = 0.0;
    QString unit;
    QString releaseDate;
    QString source;
    int refreshIntervalSec = 86400; // Periodic (daily/monthly), never 15s live polling
    QString observationDate;        // Period of the observation (distinct from releaseDate)
    QDateTime fetchedUtc;           // Local fetch timestamp
    QString dataKind = QStringLiteral("official_statistic"); // Never disguised as live futures
};

struct Quote {
    QString instrumentId;
    QString symbol;
    QString name;
    QString category;
    QString exchange;
    QString currency = QStringLiteral("USD");
    double price = 0.0;
    double dailyChange = 0.0;
    double changePercent24h = 0.0;
    double high24h = 0.0;
    double low24h = 0.0;
    double volume24h = 0.0;
    QString providerId;
    QDateTime timestampUtc;         // Source timestamp
    QDateTime receivedTimestampUtc; // Local receipt timestamp
    DataFreshness freshness = DataFreshness::Fresh;
    bool isDemo = false;
    bool isFavorite = false;
    QString dataKind = QStringLiteral("market_price"); // "market_price" vs "official_statistic"
    QString delayNote;
    QString licenseNote;
    bool hasPrice = true;
    QString statusLabel;
};

struct Candle {
    qint64 timestampMs = 0;
    double open = 0.0;
    double high = 0.0;
    double low = 0.0;
    double close = 0.0;
    double volume = 0.0;
};

struct MarketSessionStatus {
    QString marketId;
    QString label;
    bool isOpen = false;
    QString detail;
};

struct AlertRule {
    int id = 0;
    QString symbol;
    QString condition; // "above", "below", "pct_change"
    double threshold = 0.0;
    bool enabled = true;
    int cooldownSec = 300;
    QDateTime lastTriggeredUtc;
};

struct Portfolio {
    int id = 0;
    QString name;
    QString baseCurrency = QStringLiteral("USD");
};

struct PortfolioAsset {
    int id = 0;
    int portfolioId = 0;
    QString symbol;
    double quantity = 0.0;
    double avgCost = 0.0;
};

struct DashboardLayoutConfig {
    QString layoutId = QStringLiteral("default");
    QString name = QStringLiteral("Varsayılan");
    QString configJson;
};

struct NewsItem {
    QString dedupKey;      // Normalized hash/key for cross-source deduplication
    QString title;
    QString summary;       // Short snippet only (never unauthorized full-text scraping)
    QString source;
    QString url;           // Original publication URL preserved
    QDateTime publishedUtc;
    QString language;      // "tr", "en"
    QString country;       // "TR", "US", "EU", "GLOBAL"
    QString category;      // "crypto", "forex", "bist", "us", "macro", ...
    QString importance;    // "high", "medium", "low"
    QStringList relatedSymbols;
    bool isDemo = false;
};

struct EconomicCalendarEvent {
    QString eventId;
    QString title;
    QString country;       // "TR", "US", "EU", ...
    QString language;      // "tr", "en"
    QString category;      // "macro", "rates", "inflation", "employment"
    QDateTime scheduledUtc;
    QString timeZoneId;
    QString importance;    // "high", "medium", "low"
    QString previousValue; // Empty if unavailable (never fabricated)
    QString forecastValue; // Empty if unavailable
    QString actualValue;   // Empty when not yet released
    bool isReleased = false;
    QString source;
    QDateTime lastUpdatedUtc;
    bool isDemo = false;
    QString currency;      // "TRY", "USD", "EUR", ...
    QString sourceUrl;     // Original official publication URL
    QDateTime publishedUtc; // Source publication timestamp
    QString eventType = QStringLiteral("scheduled_event"); // "scheduled_event" vs "official_release"
    QString status = QStringLiteral("scheduled");          // "scheduled", "released"
};

struct RetentionPolicy {
    int priceHistoryDays = 90;
    int newsDays = 30;
    int calendarDays = 60;
    int economicIndicatorDays = 365;
    bool autoCleanupEnabled = true;
};

struct AppSettings {
    QString defaultCurrency = QStringLiteral("USD");
    int refreshIntervalSec = 15; // Minimum 15s enforced (never bypasses provider limits)
    int maxTrackedAssets = 50;
    RetentionPolicy retention;
    bool autoBackupEnabled = false;
    int autoBackupIntervalHours = 24;
    QString backupDirectory;
    int maxBackupCount = 5;
};

struct ArchiveStats {
    int priceHistoryCount = 0;
    int candlesCount = 0;
    int newsCount = 0;
    int calendarCount = 0;
    int economicIndicatorsCount = 0;
    qint64 databaseSizeBytes = 0;
};

struct BackupRecord {
    QString backupId;
    QString filePath;
    QDateTime createdUtc;
    qint64 sizeBytes = 0;
    QString status; // "verified", "failed"
};

// Stage 8.14: Persistent per-provider quota & credit budget state (non-sensitive metadata only, UTC).
struct ProviderQuotaState {
    QString providerId;
    int minuteUsed = 0;
    int minuteLimit = 8;
    int minuteReserve = 2; // Safety margin: 8/min Basic plan -> max 6 credits/min app budget
    int dailyUsed = 0;
    int dailyLimit = 800;
    int dailyReserve = 40;
    QDateTime minuteResetUtc;
    QDateTime dailyResetUtc;
    QDateTime cooldownUntilUtc;
    QString quotaScope; // "", "minute", "daily"
    QDateTime lastSuccessUtc;

    int effectiveMinuteBudget() const
    {
        if (minuteLimit <= 0) return 0;
        return qMax(1, minuteLimit - qMin(minuteReserve, minuteLimit - 1));
    }

    static QDateTime nextUtcMidnight(const QDateTime &nowUtc)
    {
        const QDate nextDay = nowUtc.toUTC().date().addDays(1);
        return QDateTime(nextDay, QTime(0, 0, 0), QTimeZone::utc());
    }

    bool isDailyExhausted(const QDateTime &nowUtc) const
    {
        if (dailyResetUtc.isValid() && nowUtc >= dailyResetUtc)
            return false;
        if (quotaScope == QStringLiteral("daily") && cooldownUntilUtc.isValid() && nowUtc < cooldownUntilUtc)
            return true;
        return dailyLimit > 0 && dailyUsed >= qMax(1, dailyLimit - dailyReserve);
    }

    bool isMinuteExhausted(const QDateTime &nowUtc) const
    {
        if (minuteResetUtc.isValid() && nowUtc >= minuteResetUtc)
            return false;
        if (quotaScope == QStringLiteral("minute") && cooldownUntilUtc.isValid() && nowUtc < cooldownUntilUtc)
            return true;
        const int budget = effectiveMinuteBudget();
        return budget > 0 && minuteUsed >= budget;
    }

    bool canSpendCredits(int cost, const QDateTime &nowUtc) const
    {
        if (cost <= 0) return true;
        if (isDailyExhausted(nowUtc) || isMinuteExhausted(nowUtc))
            return false;
        if (dailyLimit > 0 && (!dailyResetUtc.isValid() || nowUtc < dailyResetUtc)
            && (dailyUsed + cost) > qMax(1, dailyLimit - dailyReserve))
            return false;
        const int minBudget = effectiveMinuteBudget();
        if (minBudget > 0 && (!minuteResetUtc.isValid() || nowUtc < minuteResetUtc)
            && (minuteUsed + cost) > minBudget)
            return false;
        return true;
    }

    QString quotaStatusLabel(const QDateTime &nowUtc) const
    {
        if (isDailyExhausted(nowUtc))
            return QStringLiteral("GÜNLÜK KOTA AŞIMI");
        if (isMinuteExhausted(nowUtc))
            return QStringLiteral("DAKİKALIK KOTA AŞIMI");
        return {};
    }
};

struct SymbolDiagnostic {
    QString symbol;
    QString providerId;
    bool inQueue = false;
    bool requestSent = false;
    int httpStatus = 0;
    QString apiError;
    double parsedPrice = 0.0;
    bool savedToSqlite = false;
    QDateTime updatedUtc;
};

} // namespace Zethropol::LiveMarket
