#pragma once

#include "IMarketProvider.h"
#include "ISecretStore.h"
#include <QNetworkAccessManager>

namespace Zethropol::LiveMarket {

// Explicit DEMO provider for offline/initial preview. Never disguised as live market data.
class DemoMarketProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit DemoMarketProvider(QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return true; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;
};

// Binance public REST API adapter foundation (zero API key required).
class BinanceProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit BinanceProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return m_nam != nullptr; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseTicker24hrJson(const QByteArray &json, QString *errorOut = nullptr);
    static QVector<Candle> parseKlinesJson(const QByteArray &json, QString *errorOut = nullptr);

private:
    void fetchQuotesFromHost(const QString &baseUrl, const QStringList &symbols, bool allowFallback, QuoteCallback callback);
    QNetworkAccessManager *m_nam = nullptr;
    bool m_quotesInFlight = false;
    bool m_candlesInFlight = false;
};

// Kraken public REST API adapter (zero API key required; Ticker + OHLC).
class KrakenProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit KrakenProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return m_nam != nullptr; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseTickerJson(const QByteArray &json, QString *errorOut = nullptr);
    static QVector<Candle> parseOhlcJson(const QByteArray &json, QString *errorOut = nullptr);

private:
    QNetworkAccessManager *m_nam = nullptr;
    bool m_quotesInFlight = false;
    bool m_candlesInFlight = false;
};

// Bitstamp public REST API v2 adapter (zero API key required; real-time Spot Ticker + OHLC).
class BitstampProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit BitstampProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return m_nam != nullptr; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseTickerJson(const QByteArray &json, const QString &pair, QString *errorOut = nullptr);
    static QVector<Candle> parseOhlcJson(const QByteArray &json, QString *errorOut = nullptr);

private:
    QNetworkAccessManager *m_nam = nullptr;
    bool m_quotesInFlight = false;
    bool m_candlesInFlight = false;
};

// Crypto.com Exchange public REST API v1 adapter (zero API key required; BTC_USDT, ETH_USDT, SOL_USDT Ticker + OHLC).
class CryptoComProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit CryptoComProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return m_nam != nullptr; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseTickersJson(const QByteArray &json, QString *errorOut = nullptr);
    static QVector<Candle> parseCandlestickJson(const QByteArray &json, QString *errorOut = nullptr);

private:
    QNetworkAccessManager *m_nam = nullptr;
    bool m_quotesInFlight = false;
    bool m_candlesInFlight = false;
};

// Frankfurter (ECB) public reference FX adapter foundation (zero API key required).
class FrankfurterProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit FrankfurterProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return m_nam != nullptr; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

private:
    QNetworkAccessManager *m_nam = nullptr;
    bool m_quotesInFlight = false;
};

// Twelve Data BYOK adapter foundation (reads API key strictly from ISecretStore).
class TwelveDataProvider final : public IMarketProvider {
    Q_OBJECT
public:
    TwelveDataProvider(QNetworkAccessManager *nam, ISecretStore *secrets, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override;
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseQuoteJson(const QByteArray &json, QString *errorOut = nullptr);
    static QVector<Candle> parseTimeSeriesJson(const QByteArray &json, QString *errorOut = nullptr);

    // Stage 8.15: Sync real plan & usage from Twelve Data /api_usage (supports paid plans without daily cap
    // and detects external consumption of the same API key).
    using ApiUsageCallback = std::function<void(const ProviderQuotaState &state, const QString &error)>;
    void fetchApiUsage(ApiUsageCallback callback);
    static bool parseApiUsageJson(const QByteArray &json, ProviderQuotaState *outState, const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(), QString *errorOut = nullptr);

signals:
    void creditHeadersReceived(int creditsUsed, int creditsLeft);

private:
    QNetworkAccessManager *m_nam = nullptr;
    ISecretStore *m_secrets = nullptr;
    bool m_quotesInFlight = false;
};

// Finnhub BYOK adapter foundation (reads API key strictly from ISecretStore).
class FinnhubProvider final : public IMarketProvider {
    Q_OBJECT
public:
    FinnhubProvider(QNetworkAccessManager *nam, ISecretStore *secrets, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override;
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseQuoteJson(const QByteArray &json, const QString &symbol, QString *errorOut = nullptr);

private:
    QNetworkAccessManager *m_nam = nullptr;
    ISecretStore *m_secrets = nullptr;
    bool m_quotesInFlight = false;
};

// Yahoo Finance public v8 chart API adapter (zero API key required; Forex, Metals, BIST, EU, Asia, Indices, Energy, Agriculture).
class YahooFinanceProvider final : public IMarketProvider {
    Q_OBJECT
public:
    explicit YahooFinanceProvider(QNetworkAccessManager *nam, QObject *parent = nullptr);
    ProviderCapabilities capabilities() const override;
    bool isConfigured() const override { return m_nam != nullptr; }
    void fetchQuotes(const QStringList &symbols, QuoteCallback callback) override;
    void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) override;

    static QVector<Quote> parseChartJson(
        const QByteArray &json,
        const QString &catalogSymbol,
        const QString &name,
        const QString &category,
        QString *errorOut = nullptr);
    static QVector<Candle> parseOhlcJson(const QByteArray &json, QString *errorOut = nullptr);

private:
    QNetworkAccessManager *m_nam = nullptr;
    bool m_quotesInFlight = false;
};

} // namespace Zethropol::LiveMarket
