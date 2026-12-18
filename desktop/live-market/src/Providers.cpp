#include "Providers.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QUrl>
#include <QUrlQuery>
#include <cmath>

namespace Zethropol::LiveMarket {

// --- DemoMarketProvider ---
DemoMarketProvider::DemoMarketProvider(QObject *parent) : IMarketProvider(parent) {}

ProviderCapabilities DemoMarketProvider::capabilities() const
{
    return {
        QStringLiteral("demo"),
        QStringLiteral("DEMO (Örnek Veri)"),
        false,
        true,
        true,
        15,
        {QStringLiteral("crypto"), QStringLiteral("forex"), QStringLiteral("metals"),
         QStringLiteral("bist"), QStringLiteral("us"), QStringLiteral("eu"), QStringLiteral("asia")},
        QStringLiteral("Yalnızca çevrimdışı örnek veri — gerçek piyasa verisi değildir."),
        QStringLiteral("Simülasyon"),
    };
}

void DemoMarketProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    auto mk = [&](const char *id, const char *sym, const char *name, const char *cat, const char *ex, const char *cur,
                  double px, double chg, double hi, double lo, double vol, bool fav) {
        Quote q;
        q.instrumentId = QString::fromUtf8(id);
        q.symbol = QString::fromUtf8(sym);
        q.name = QString::fromUtf8(name);
        q.category = QString::fromUtf8(cat);
        q.exchange = QString::fromUtf8(ex);
        q.currency = QString::fromUtf8(cur);
        q.price = px; q.changePercent24h = chg; q.high24h = hi; q.low24h = lo; q.volume24h = vol;
        q.providerId = QStringLiteral("demo");
        q.timestampUtc = now;
        q.receivedTimestampUtc = now;
        q.freshness = DataFreshness::Fresh;
        q.isDemo = true;
        q.isFavorite = fav;
        return q;
    };
    const QVector<Quote> seed = {
        mk("BINANCE:BTCUSDT", "BTCUSDT", "Bitcoin (DEMO)", "crypto", "BINANCE", "USD", 94250.40, 2.45, 95100.0, 91800.0, 28450000000.0, true),
        mk("BINANCE:ETHUSDT", "ETHUSDT", "Ethereum (DEMO)", "crypto", "BINANCE", "USD", 3412.80, 1.82, 3490.0, 3310.0, 14200000000.0, true),
        mk("BINANCE:SOLUSDT", "SOLUSDT", "Solana (DEMO)", "crypto", "BINANCE", "USD", 218.65, -1.35, 224.0, 212.1, 4100000000.0, false),
        mk("FX:USD/TRY", "USD/TRY", "ABD Doları / TL (DEMO)", "forex", "FX", "TRY", 34.85, 0.14, 34.92, 34.71, 0.0, true),
        mk("FX:EUR/TRY", "EUR/TRY", "Euro / TL (DEMO)", "forex", "FX", "TRY", 36.92, -0.22, 37.10, 36.80, 0.0, false),
        mk("FX:EUR/USD", "EUR/USD", "Euro / ABD Doları (DEMO)", "forex", "FX", "USD", 1.0594, -0.36, 1.0640, 1.0570, 0.0, false),
        mk("COMEX:XAU/USD", "XAU/USD", "Ons Altın (DEMO)", "metals", "COMEX", "USD", 2648.50, 0.94, 2662.0, 2621.0, 0.0, true),
        mk("COMEX:XAG/USD", "XAG/USD", "Ons Gümüş (DEMO)", "metals", "COMEX", "USD", 31.42, 1.25, 31.80, 30.95, 0.0, false),
        mk("BIST:THYAO", "THYAO.IS", "Türk Hava Yolları (DEMO)", "bist", "BIST", "TRY", 298.50, 3.12, 301.0, 289.25, 9200000000.0, false),
        mk("NASDAQ:AAPL", "AAPL", "Apple Inc. (DEMO)", "us", "NASDAQ", "USD", 229.40, 0.78, 231.2, 227.1, 45000000.0, false),
    };

    if (symbols.isEmpty()) {
        callback(seed, {});
        return;
    }
    QVector<Quote> filtered;
    for (const auto &q : seed) {
        if (symbols.contains(q.symbol))
            filtered.push_back(q);
    }
    callback(filtered, {});
}

void DemoMarketProvider::fetchCandles(const QString &symbol, const QString &, int limit, CandleCallback callback)
{
    const int count = qBound(10, limit, 200);
    double base = 100.0;
    if (symbol.startsWith(QStringLiteral("BTC"))) base = 93000.0;
    else if (symbol.startsWith(QStringLiteral("ETH"))) base = 3350.0;
    else if (symbol.startsWith(QStringLiteral("XAU"))) base = 2630.0;
    else if (symbol.startsWith(QStringLiteral("USD"))) base = 34.70;

    QVector<Candle> out;
    out.reserve(count);
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    double prev = base;
    for (int i = 0; i < count; ++i) {
        const double wave = std::sin(i * 0.35) * (base * 0.008) + std::cos(i * 0.17) * (base * 0.004);
        const double open = prev;
        const double close = open + wave * 0.25;
        const double high = qMax(open, close) + std::abs(base * 0.003);
        const double low = qMin(open, close) - std::abs(base * 0.003);
        out.push_back({nowMs - (count - i) * 3600000LL, open, high, low, close, 1000.0 + (i % 7) * 250.0});
        prev = close;
    }
    callback(out, {});
}

// --- BinanceProvider ---
BinanceProvider::BinanceProvider(QNetworkAccessManager *nam, QObject *parent)
    : IMarketProvider(parent), m_nam(nam)
{
}

ProviderCapabilities BinanceProvider::capabilities() const
{
    return {
        QStringLiteral("binance"),
        QStringLiteral("Binance Public"),
        false,
        true,
        true,
        15,
        {QStringLiteral("crypto")},
        QStringLiteral("Ücretsiz kamuya açık REST API (API anahtarı gerekmez; IP ağırlık limitine tabidir)."),
        QStringLiteral("Gerçek zamanlı (anlık)"),
    };
}

QVector<Quote> BinanceProvider::parseTicker24hrJson(const QByteArray &json, QString *errorOut)
{
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || (!doc.isArray() && !doc.isObject())) {
        if (errorOut) *errorOut = QStringLiteral("Unexpected Binance response format.");
        return {};
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QJsonArray arr = doc.isArray() ? doc.array() : QJsonArray{doc.object()};
    QVector<Quote> quotes;
    for (const auto &val : arr) {
        const QJsonObject obj = val.toObject();
        const double price = obj.value(QStringLiteral("lastPrice")).toString().toDouble();
        if (!std::isfinite(price) || price <= 0.0)
            continue;
        Quote item;
        item.symbol = obj.value(QStringLiteral("symbol")).toString();
        item.instrumentId = QStringLiteral("BINANCE:") + item.symbol;
        item.name = item.symbol;
        item.category = QStringLiteral("crypto");
        item.exchange = QStringLiteral("BINANCE");
        item.currency = QStringLiteral("USD");
        item.price = price;
        item.changePercent24h = obj.value(QStringLiteral("priceChangePercent")).toString().toDouble();
        item.high24h = obj.value(QStringLiteral("highPrice")).toString().toDouble();
        item.low24h = obj.value(QStringLiteral("lowPrice")).toString().toDouble();
        item.volume24h = obj.value(QStringLiteral("quoteVolume")).toString().toDouble();
        item.providerId = QStringLiteral("binance");
        const qint64 closeTimeMs = static_cast<qint64>(obj.value(QStringLiteral("closeTime")).toDouble());
        item.timestampUtc = closeTimeMs > 0 ? QDateTime::fromMSecsSinceEpoch(closeTimeMs, Qt::UTC) : now;
        item.receivedTimestampUtc = now;
        item.freshness = DataFreshness::Fresh;
        item.isDemo = false;
        if (!item.symbol.isEmpty())
            quotes.push_back(item);
    }
    return quotes;
}

QVector<Candle> BinanceProvider::parseKlinesJson(const QByteArray &json, QString *errorOut)
{
    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isArray()) {
        if (errorOut) *errorOut = QStringLiteral("Unexpected Binance klines payload.");
        return {};
    }
    QVector<Candle> candles;
    for (const auto &row : doc.array()) {
        const QJsonArray a = row.toArray();
        if (a.size() < 6) continue;
        const double o = a.at(1).toString().toDouble();
        const double h = a.at(2).toString().toDouble();
        const double l = a.at(3).toString().toDouble();
        const double c = a.at(4).toString().toDouble();
        const double v = a.at(5).toString().toDouble();
        if (!std::isfinite(o) || !std::isfinite(h) || !std::isfinite(l) || !std::isfinite(c) || h < l || c <= 0.0)
            continue;
        candles.push_back({static_cast<qint64>(a.at(0).toDouble()), o, h, l, c, std::isfinite(v) ? v : 0.0});
    }
    return candles;
}

void BinanceProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    if (!m_nam || symbols.isEmpty()) {
        callback({}, QStringLiteral("Binance provider requires network manager and symbols."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Binance quote request already in progress."));
        return;
    }
    m_quotesInFlight = true;
    fetchQuotesFromHost(QStringLiteral("https://api.binance.com"), symbols, true, std::move(callback));
}

void BinanceProvider::fetchQuotesFromHost(const QString &baseUrl, const QStringList &symbols, bool allowFallback, QuoteCallback callback)
{
    QJsonArray arr;
    for (const auto &s : symbols)
        arr.append(s);
    QUrl url(baseUrl + QStringLiteral("/api/v3/ticker/24hr"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("symbols"), QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, symbols, allowFallback, callback = std::move(callback)]() mutable {
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            m_quotesInFlight = false;
            callback({}, QStringLiteral("Binance rate-limit (HTTP 429); backing off."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            if (allowFallback) {
                // Official Binance public market-data mirror (strict TLS preserved)
                fetchQuotesFromHost(QStringLiteral("https://data-api.binance.vision"), symbols, false, std::move(callback));
                return;
            }
            m_quotesInFlight = false;
            callback({}, reply->errorString());
            return;
        }
        m_quotesInFlight = false;
        QString err;
        const auto quotes = parseTicker24hrJson(reply->readAll(), &err);
        callback(quotes, err);
    });
}

void BinanceProvider::fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback)
{
    if (!m_nam || symbol.isEmpty()) {
        callback({}, QStringLiteral("Binance klines requires symbol."));
        return;
    }
    if (m_candlesInFlight) {
        callback({}, QStringLiteral("Binance candles request already in progress."));
        return;
    }
    m_candlesInFlight = true;
    QUrl url(QStringLiteral("https://api.binance.com/api/v3/klines"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("symbol"), symbol);
    q.addQueryItem(QStringLiteral("interval"), interval.isEmpty() ? QStringLiteral("1h") : interval);
    q.addQueryItem(QStringLiteral("limit"), QString::number(qBound(10, limit, 500)));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_candlesInFlight = false;
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Binance klines rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QString err;
        const auto candles = parseKlinesJson(reply->readAll(), &err);
        callback(candles, err);
    });
}

// --- KrakenProvider ---
KrakenProvider::KrakenProvider(QNetworkAccessManager *nam, QObject *parent)
    : IMarketProvider(parent), m_nam(nam)
{
}

ProviderCapabilities KrakenProvider::capabilities() const
{
    return {
        QStringLiteral("kraken"),
        QStringLiteral("Kraken Public"),
        false,
        true,
        true,
        15,
        {QStringLiteral("crypto")},
        QStringLiteral("Ücretsiz kamuya açık REST API (API anahtarı gerekmez; çağrı hız limitine tabidir)."),
        QStringLiteral("Gerçek zamanlı (anlık)"),
    };
}

QVector<Quote> KrakenProvider::parseTickerJson(const QByteArray &json, QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Kraken Ticker JSON yanıtı.");
        return {};
    }
    const QJsonObject root = doc.object();
    const QJsonArray errs = root.value(QStringLiteral("error")).toArray();
    if (!errs.isEmpty()) {
        if (errorOut) *errorOut = errs.first().toString();
        return {};
    }
    const QJsonObject result = root.value(QStringLiteral("result")).toObject();
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QVector<Quote> out;
    for (auto it = result.begin(); it != result.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        const QJsonArray cArr = o.value(QStringLiteral("c")).toArray();
        if (cArr.isEmpty()) continue;
        const double price = cArr.at(0).toString().toDouble();
        if (!std::isfinite(price) || price <= 0.0) continue;

        const QString rawKey = it.key().toUpper();
        QString sym = rawKey;
        QString name = rawKey;
        if (rawKey == QStringLiteral("XXBTZUSD") || rawKey == QStringLiteral("XBTUSD")) {
            sym = QStringLiteral("BTC/USD");
            name = QStringLiteral("Bitcoin (Kraken)");
        } else if (rawKey == QStringLiteral("XETHZUSD") || rawKey == QStringLiteral("ETHUSD")) {
            sym = QStringLiteral("ETH/USD");
            name = QStringLiteral("Ethereum (Kraken)");
        }

        const double openPx = o.value(QStringLiteral("o")).toString().toDouble();
        const double chgPct = (std::isfinite(openPx) && openPx > 0.0) ? ((price - openPx) / openPx) * 100.0 : 0.0;
        const QJsonArray hArr = o.value(QStringLiteral("h")).toArray();
        const QJsonArray lArr = o.value(QStringLiteral("l")).toArray();
        const QJsonArray vArr = o.value(QStringLiteral("v")).toArray();

        Quote q;
        q.instrumentId = QStringLiteral("KRAKEN:") + sym;
        q.symbol = sym;
        q.name = name;
        q.category = QStringLiteral("crypto");
        q.exchange = QStringLiteral("KRAKEN");
        q.currency = QStringLiteral("USD");
        q.price = price;
        q.changePercent24h = chgPct;
        q.high24h = hArr.size() >= 2 ? hArr.at(1).toString().toDouble() : price;
        q.low24h = lArr.size() >= 2 ? lArr.at(1).toString().toDouble() : price;
        q.volume24h = vArr.size() >= 2 ? vArr.at(1).toString().toDouble() : 0.0;
        q.providerId = QStringLiteral("kraken");
        q.timestampUtc = now;
        q.receivedTimestampUtc = now;
        q.freshness = DataFreshness::Fresh;
        q.isDemo = false;
        out.push_back(q);
    }
    return out;
}

QVector<Candle> KrakenProvider::parseOhlcJson(const QByteArray &json, QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Kraken OHLC JSON yanıtı.");
        return {};
    }
    const QJsonObject root = doc.object();
    const QJsonArray errs = root.value(QStringLiteral("error")).toArray();
    if (!errs.isEmpty()) {
        if (errorOut) *errorOut = errs.first().toString();
        return {};
    }
    const QJsonObject result = root.value(QStringLiteral("result")).toObject();
    QVector<Candle> out;
    for (auto it = result.begin(); it != result.end(); ++it) {
        if (it.key() == QStringLiteral("last") || !it.value().isArray())
            continue;
        for (const auto &row : it.value().toArray()) {
            const QJsonArray a = row.toArray();
            if (a.size() < 7) continue;
            const qint64 tsMs = static_cast<qint64>(a.at(0).toDouble()) * 1000LL;
            const double o = a.at(1).toString().toDouble();
            const double h = a.at(2).toString().toDouble();
            const double l = a.at(3).toString().toDouble();
            const double c = a.at(4).toString().toDouble();
            const double v = a.at(6).toString().toDouble();
            if (!std::isfinite(o) || !std::isfinite(h) || !std::isfinite(l) || !std::isfinite(c) || h < l)
                continue;
            out.push_back({tsMs, o, h, l, c, std::isfinite(v) ? v : 0.0});
        }
    }
    return out;
}

void KrakenProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Kraken quote request already in progress."));
        return;
    }
    m_quotesInFlight = true;
    const QString pairs = symbols.isEmpty() ? QStringLiteral("XBTUSD,ETHUSD") : symbols.join(QLatin1Char(','));
    QUrl url(QStringLiteral("https://api.kraken.com/0/public/Ticker"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("pair"), pairs);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_quotesInFlight = false;
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Kraken rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QString err;
        const auto quotes = parseTickerJson(reply->readAll(), &err);
        callback(quotes, err);
    });
}

void KrakenProvider::fetchCandles(const QString &symbol, const QString &interval, int, CandleCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_candlesInFlight) {
        callback({}, QStringLiteral("Kraken OHLC request already in progress."));
        return;
    }
    m_candlesInFlight = true;
    QString pair = QStringLiteral("XBTUSD");
    if (symbol.contains(QStringLiteral("ETH"), Qt::CaseInsensitive))
        pair = QStringLiteral("ETHUSD");
    int intervalMin = 60;
    if (interval == QStringLiteral("15m")) intervalMin = 15;
    else if (interval == QStringLiteral("1d")) intervalMin = 1440;

    QUrl url(QStringLiteral("https://api.kraken.com/0/public/OHLC"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("pair"), pair);
    q.addQueryItem(QStringLiteral("interval"), QString::number(intervalMin));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_candlesInFlight = false;
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Kraken OHLC rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QString err;
        const auto candles = parseOhlcJson(reply->readAll(), &err);
        callback(candles, err);
    });
}

// --- FrankfurterProvider ---
FrankfurterProvider::FrankfurterProvider(QNetworkAccessManager *nam, QObject *parent)
    : IMarketProvider(parent), m_nam(nam)
{
}

ProviderCapabilities FrankfurterProvider::capabilities() const
{
    return {
        QStringLiteral("frankfurter"),
        QStringLiteral("Frankfurter (ECB)"),
        false,
        true,
        false,
        300,
        {QStringLiteral("forex")},
        QStringLiteral("Ücretsiz, anahtarsız ECB referans döviz kurları (açık kaynak)."),
        QStringLiteral("Günlük ECB referans kuru (~16:00 CET)"),
    };
}

void FrankfurterProvider::fetchQuotes(const QStringList &, QuoteCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Frankfurter request already in progress."));
        return;
    }
    m_quotesInFlight = true;
    QUrl url(QStringLiteral("https://api.frankfurter.dev/v1/latest?base=USD&symbols=TRY,EUR,GBP"));
    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_quotesInFlight = false;
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Frankfurter rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QJsonParseError parseErr;
        const QJsonObject root = QJsonDocument::fromJson(reply->readAll(), &parseErr).object();
        if (parseErr.error != QJsonParseError::NoError || !root.contains(QStringLiteral("rates"))) {
            callback({}, QStringLiteral("Unexpected Frankfurter response format."));
            return;
        }
        const QJsonObject rates = root.value(QStringLiteral("rates")).toObject();
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const QDate refDate = QDate::fromString(root.value(QStringLiteral("date")).toString(), Qt::ISODate);
        const QDateTime srcUtc = refDate.isValid() ? QDateTime(refDate, QTime(15, 0), QTimeZone::utc()) : now;
        const auto caps = capabilities();
        QVector<Quote> out;
        for (auto it = rates.begin(); it != rates.end(); ++it) {
            const double val = it.value().toDouble();
            if (!std::isfinite(val) || val <= 0.0)
                continue;
            Quote q;
            q.instrumentId = QStringLiteral("FX:USD/") + it.key();
            q.symbol = QStringLiteral("USD/") + it.key();
            q.name = q.symbol;
            q.category = QStringLiteral("forex");
            q.exchange = QStringLiteral("ECB");
            q.currency = it.key();
            q.price = val;
            q.providerId = QStringLiteral("frankfurter");
            q.timestampUtc = srcUtc;
            q.receivedTimestampUtc = now;
            q.freshness = DataFreshness::Fresh;
            q.isDemo = false;
            q.dataKind = QStringLiteral("official_statistic");
            q.delayNote = caps.delayNote;
            q.licenseNote = caps.licenseNote;
            out.push_back(q);
            // Stage 8.21: Also emit EUR/USD directly from ECB USD/EUR rate (zero Twelve Data credits!)
            if (it.key() == QStringLiteral("EUR") && val > 1e-9) {
                Quote eurUsd = q;
                eurUsd.instrumentId = QStringLiteral("FX:EUR/USD");
                eurUsd.symbol = QStringLiteral("EUR/USD");
                eurUsd.name = QStringLiteral("Euro / ABD Doları");
                eurUsd.currency = QStringLiteral("USD");
                eurUsd.price = 1.0 / val;
                out.push_back(eurUsd);
            }
        }
        callback(out, {});
    });
}

void FrankfurterProvider::fetchCandles(const QString &, const QString &, int, CandleCallback callback)
{
    callback({}, QStringLiteral("Frankfurter provides daily reference rates, not intraday OHLC candles."));
}

// --- TwelveDataProvider (BYOK) ---
TwelveDataProvider::TwelveDataProvider(QNetworkAccessManager *nam, ISecretStore *secrets, QObject *parent)
    : IMarketProvider(parent), m_nam(nam), m_secrets(secrets)
{
}

ProviderCapabilities TwelveDataProvider::capabilities() const
{
    return {
        QStringLiteral("twelvedata"),
        QStringLiteral("Twelve Data (BYOK)"),
        true,
        true,
        true,
        60,
        {QStringLiteral("forex"), QStringLiteral("metals"), QStringLiteral("bist"),
         QStringLiteral("us"), QStringLiteral("eu"), QStringLiteral("asia"),
         QStringLiteral("indices"), QStringLiteral("energy"), QStringLiteral("agriculture"), QStringLiteral("crypto")},
        QStringLiteral("BYOK (KWallet): Ücretsiz plan 8 istek/dk, 800 kredi/gün; bazı borsalar/endeksler ücretli plan gerektirir."),
        QStringLiteral("Plan bazlı (ücretsiz planda gecikmeli olabilir)"),
    };
}

QVector<Quote> TwelveDataProvider::parseQuoteJson(const QByteArray &json, QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Twelve Data JSON yanıtı.");
        return {};
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("status")).toString() == QStringLiteral("error")) {
        if (errorOut) *errorOut = root.value(QStringLiteral("message")).toString();
        return {};
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QVector<Quote> out;
    auto parseObj = [&](const QJsonObject &o) {
        if (o.value(QStringLiteral("status")).toString() == QStringLiteral("error"))
            return;
        auto readNum = [&](const QString &k) -> double {
            const QJsonValue v = o.value(k);
            if (v.isDouble()) return v.toDouble();
            bool ok = false;
            const double d = v.toString().trimmed().toDouble(&ok);
            return ok ? d : 0.0;
        };
        double price = readNum(QStringLiteral("close"));
        bool usedPrevClose = false;
        if (!std::isfinite(price) || price <= 0.0)
            price = readNum(QStringLiteral("price"));
        if (!std::isfinite(price) || price <= 0.0) {
            price = readNum(QStringLiteral("previous_close"));
            usedPrevClose = (std::isfinite(price) && price > 0.0);
        }
        if (!std::isfinite(price) || price <= 0.0) return;
        Quote item;
        QString rawSym = o.value(QStringLiteral("symbol")).toString().trimmed();
        item.exchange = o.value(QStringLiteral("exchange")).toString();
        const int colonIdx = rawSym.indexOf(QLatin1Char(':'));
        if (colonIdx > 0) {
            if (item.exchange.isEmpty())
                item.exchange = rawSym.mid(colonIdx + 1).trimmed();
            rawSym = rawSym.left(colonIdx).trimmed();
        }
        item.symbol = rawSym;
        item.name = o.value(QStringLiteral("name")).toString(item.symbol);
        const QString symUp = item.symbol.toUpper();
        if (symUp == QStringLiteral("SPX") || symUp == QStringLiteral("IXIC") || symUp == QStringLiteral("DJI")
            || symUp == QStringLiteral("GDAXI") || symUp == QStringLiteral("FTSE") || symUp == QStringLiteral("N225")
            || symUp == QStringLiteral("XU100") || symUp.startsWith(QStringLiteral("XU100:"))) {
            item.category = QStringLiteral("indices");
        } else if (symUp == QStringLiteral("WTI") || symUp == QStringLiteral("BRENT") || symUp == QStringLiteral("NG")) {
            item.category = QStringLiteral("energy");
        } else if (symUp == QStringLiteral("ZW") || symUp == QStringLiteral("ZC") || symUp == QStringLiteral("ZS")
                   || symUp == QStringLiteral("KC") || symUp == QStringLiteral("SB")) {
            item.category = QStringLiteral("agriculture");
        } else if (symUp == QStringLiteral("XAU/USD") || symUp == QStringLiteral("XAG/USD")) {
            item.category = QStringLiteral("metals");
        } else if (item.exchange.compare(QStringLiteral("BIST"), Qt::CaseInsensitive) == 0) {
            item.category = QStringLiteral("bist");
        } else if (item.exchange.compare(QStringLiteral("XETRA"), Qt::CaseInsensitive) == 0) {
            item.category = QStringLiteral("eu");
        } else if (item.exchange.compare(QStringLiteral("TSE"), Qt::CaseInsensitive) == 0 || item.exchange.compare(QStringLiteral("JPX"), Qt::CaseInsensitive) == 0) {
            item.category = QStringLiteral("asia");
        } else if (item.symbol.contains(QLatin1Char('/'))) {
            item.category = QStringLiteral("forex");
        } else {
            item.category = QStringLiteral("us");
        }
        item.currency = o.value(QStringLiteral("currency")).toString(QStringLiteral("USD"));
        item.price = price;
        item.dailyChange = readNum(QStringLiteral("change"));
        item.changePercent24h = readNum(QStringLiteral("percent_change"));
        item.high24h = readNum(QStringLiteral("high"));
        item.low24h = readNum(QStringLiteral("low"));
        item.volume24h = readNum(QStringLiteral("volume"));
        item.providerId = QStringLiteral("twelvedata");
        const qint64 ts = static_cast<qint64>(o.value(QStringLiteral("timestamp")).toDouble());
        item.timestampUtc = ts > 0 ? QDateTime::fromSecsSinceEpoch(ts, QTimeZone::utc()) : now;
        item.receivedTimestampUtc = now;
        item.freshness = usedPrevClose ? DataFreshness::MarketClosed : DataFreshness::Fresh;
        item.isDemo = false;
        item.hasPrice = true;
        item.statusLabel = usedPrevClose ? QStringLiteral("SON VERİ") : QStringLiteral("CANLI");
        item.dataKind = QStringLiteral("market_price");
        item.delayNote = QStringLiteral("Plan bazlı (ücretsiz planda gecikmeli olabilir)");
        item.licenseNote = QStringLiteral("Twelve Data BYOK (8 istek/dk, 800 kredi/gün)");
        if (!item.symbol.isEmpty()) out.push_back(item);
    };
    if (root.contains(QStringLiteral("symbol"))) {
        parseObj(root);
    } else {
        for (auto it = root.begin(); it != root.end(); ++it) {
            if (it.value().isObject()) parseObj(it.value().toObject());
        }
    }
    return out;
}

QVector<Candle> TwelveDataProvider::parseTimeSeriesJson(const QByteArray &json, QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Twelve Data OHLC JSON yanıtı.");
        return {};
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("status")).toString() == QStringLiteral("error")) {
        if (errorOut) *errorOut = root.value(QStringLiteral("message")).toString();
        return {};
    }
    const QJsonArray values = root.value(QStringLiteral("values")).toArray();
    QVector<Candle> out;
    out.reserve(values.size());
    for (int i = values.size() - 1; i >= 0; --i) {
        const QJsonObject o = values.at(i).toObject();
        const double open = o.value(QStringLiteral("open")).toString().toDouble();
        const double high = o.value(QStringLiteral("high")).toString().toDouble();
        const double low = o.value(QStringLiteral("low")).toString().toDouble();
        const double close = o.value(QStringLiteral("close")).toString().toDouble();
        const double vol = o.value(QStringLiteral("volume")).toString().toDouble();
        if (!std::isfinite(open) || !std::isfinite(high) || !std::isfinite(low) || !std::isfinite(close) || high < low || close <= 0.0)
            continue;
        const QDateTime dt = QDateTime::fromString(o.value(QStringLiteral("datetime")).toString(), Qt::ISODate);
        out.push_back({dt.isValid() ? dt.toMSecsSinceEpoch() : static_cast<qint64>(out.size()) * 3600000LL, open, high, low, close, std::isfinite(vol) ? vol : 0.0});
    }
    return out;
}

bool TwelveDataProvider::isConfigured() const
{
    return m_nam != nullptr && m_secrets != nullptr
        && !m_secrets->readSecret(QStringLiteral("twelvedata_api_key")).trimmed().isEmpty();
}

void TwelveDataProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    if (!isConfigured()) {
        callback({}, QStringLiteral("Twelve Data API anahtarı KWallet içinde tanımlı değil (BYOK)."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Twelve Data quote request already in progress."));
        return;
    }
    m_quotesInFlight = true;
    const QString key = m_secrets->readSecret(QStringLiteral("twelvedata_api_key")).trimmed();
    const QStringList target = symbols.isEmpty()
        ? QStringList{QStringLiteral("EUR/USD"), QStringLiteral("XAU/USD"), QStringLiteral("AAPL")}
        : symbols;
    QUrl url(QStringLiteral("https://api.twelvedata.com/quote"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("symbol"), target.join(QLatin1Char(',')));
    q.addQueryItem(QStringLiteral("apikey"), key);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_quotesInFlight = false;
        reply->deleteLater();
        const QByteArray usedHdr = reply->rawHeader("api-credits-used");
        const QByteArray leftHdr = reply->rawHeader("api-credits-left");
        if (!usedHdr.isEmpty() || !leftHdr.isEmpty()) {
            bool okU = false, okL = false;
            const int u = usedHdr.trimmed().toInt(&okU);
            const int l = leftHdr.trimmed().toInt(&okL);
            if (okU || okL)
                emit creditHeadersReceived(okU ? u : -1, okL ? l : -1);
        }
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 401 || httpStatus == 403) {
            callback({}, QStringLiteral("Twelve Data yetkilendirme hatası (HTTP %1) — API anahtarınızı veya planınızı kontrol edin.").arg(httpStatus));
            return;
        }
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Twelve Data rate-limit / kota aşımı (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, QStringLiteral("Twelve Data isteği başarısız (HTTP %1).").arg(httpStatus));
            return;
        }
        QString err;
        const auto out = parseQuoteJson(reply->readAll(), &err);
        callback(out, err);
    });
}

void TwelveDataProvider::fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback)
{
    if (!isConfigured()) {
        callback({}, QStringLiteral("Twelve Data API anahtarı KWallet içinde tanımlı değil (BYOK)."));
        return;
    }
    const QString key = m_secrets->readSecret(QStringLiteral("twelvedata_api_key")).trimmed();
    QUrl url(QStringLiteral("https://api.twelvedata.com/time_series"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("symbol"), symbol.isEmpty() ? QStringLiteral("EUR/USD") : symbol);
    q.addQueryItem(QStringLiteral("interval"), interval.isEmpty() ? QStringLiteral("1h") : interval);
    q.addQueryItem(QStringLiteral("outputsize"), QString::number(qBound(10, limit, 500)));
    q.addQueryItem(QStringLiteral("apikey"), key);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_quotesInFlight = false;
        reply->deleteLater();
        const QByteArray usedHdr = reply->rawHeader("api-credits-used");
        const QByteArray leftHdr = reply->rawHeader("api-credits-left");
        if (!usedHdr.isEmpty() || !leftHdr.isEmpty()) {
            bool okU = false, okL = false;
            const int u = usedHdr.trimmed().toInt(&okU);
            const int l = leftHdr.trimmed().toInt(&okL);
            if (okU || okL)
                emit creditHeadersReceived(okU ? u : -1, okL ? l : -1);
        }
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Twelve Data OHLC rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, QStringLiteral("Twelve Data OHLC isteği başarısız (HTTP %1).").arg(httpStatus));
            return;
        }
        QString err;
        const auto out = parseTimeSeriesJson(reply->readAll(), &err);
        callback(out, err);
    });
}

bool TwelveDataProvider::parseApiUsageJson(const QByteArray &json, ProviderQuotaState *outState, const QDateTime &nowUtc, QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Twelve Data /api_usage JSON yanıtı.");
        return false;
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("status")).toString() == QStringLiteral("error")) {
        if (errorOut) *errorOut = root.value(QStringLiteral("message")).toString();
        return false;
    }
    ProviderQuotaState st = outState ? *outState : ProviderQuotaState{};
    st.providerId = QStringLiteral("twelvedata");
    if (root.contains(QStringLiteral("current_usage")))
        st.minuteUsed = qMax(0, root.value(QStringLiteral("current_usage")).toInt());
    if (root.contains(QStringLiteral("plan_limit")))
        st.minuteLimit = qMax(0, root.value(QStringLiteral("plan_limit")).toInt());
    if (root.contains(QStringLiteral("daily_usage")))
        st.dailyUsed = qMax(0, root.value(QStringLiteral("daily_usage")).toInt());
    // Paid plans without a daily cap return 0 or omit plan_daily_limit -> never force 800
    if (root.contains(QStringLiteral("plan_daily_limit")))
        st.dailyLimit = qMax(0, root.value(QStringLiteral("plan_daily_limit")).toInt());
    else
        st.dailyLimit = 0;

    st.minuteResetUtc = nowUtc.addSecs(60);
    st.dailyResetUtc = ProviderQuotaState::nextUtcMidnight(nowUtc);
    st.lastSuccessUtc = nowUtc;
    if (st.dailyLimit > 0 && st.dailyUsed >= qMax(1, st.dailyLimit - st.dailyReserve)) {
        st.quotaScope = QStringLiteral("daily");
        st.cooldownUntilUtc = st.dailyResetUtc;
    } else if (st.minuteLimit > 0 && st.minuteUsed >= st.minuteLimit) {
        st.quotaScope = QStringLiteral("minute");
        st.cooldownUntilUtc = st.minuteResetUtc;
    } else {
        st.quotaScope.clear();
        st.cooldownUntilUtc = QDateTime();
    }
    if (outState) *outState = st;
    return true;
}

void TwelveDataProvider::fetchApiUsage(ApiUsageCallback callback)
{
    if (!isConfigured()) {
        callback({}, QStringLiteral("Twelve Data API anahtarı KWallet içinde tanımlı değil (BYOK)."));
        return;
    }
    const QString key = m_secrets->readSecret(QStringLiteral("twelvedata_api_key")).trimmed();
    QUrl url(QStringLiteral("https://api.twelvedata.com/api_usage"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("apikey"), key);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_quotesInFlight = false;
        reply->deleteLater();
        const QByteArray usedHdr = reply->rawHeader("api-credits-used");
        const QByteArray leftHdr = reply->rawHeader("api-credits-left");
        if (!usedHdr.isEmpty() || !leftHdr.isEmpty()) {
            bool okU = false, okL = false;
            const int u = usedHdr.trimmed().toInt(&okU);
            const int l = leftHdr.trimmed().toInt(&okL);
            if (okU || okL)
                emit creditHeadersReceived(okU ? u : -1, okL ? l : -1);
        }
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 401 || httpStatus == 403) {
            callback({}, QStringLiteral("Twelve Data yetkilendirme hatası (HTTP %1).").arg(httpStatus));
            return;
        }
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Twelve Data rate-limit / kota aşımı (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, QStringLiteral("Twelve Data /api_usage isteği başarısız (HTTP %1).").arg(httpStatus));
            return;
        }
        ProviderQuotaState st;
        QString err;
        if (!parseApiUsageJson(reply->readAll(), &st, QDateTime::currentDateTimeUtc(), &err)) {
            callback({}, err);
            return;
        }
        callback(st, {});
    });
}

// --- FinnhubProvider (BYOK) ---
FinnhubProvider::FinnhubProvider(QNetworkAccessManager *nam, ISecretStore *secrets, QObject *parent)
    : IMarketProvider(parent), m_nam(nam), m_secrets(secrets)
{
}

ProviderCapabilities FinnhubProvider::capabilities() const
{
    return {
        QStringLiteral("finnhub"),
        QStringLiteral("Finnhub (BYOK)"),
        true,
        false,
        false,
        60,
        {QStringLiteral("us"), QStringLiteral("forex"), QStringLiteral("crypto")},
        QStringLiteral("BYOK (KWallet): Ücretsiz plan 60 çağrı/dk (ABD hisseleri ağırlıklı, ticari olmayan kullanım)."),
        QStringLiteral("Gerçek zamanlı / ABD borsaları"),
    };
}

QVector<Quote> FinnhubProvider::parseQuoteJson(const QByteArray &json, const QString &symbol, QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Finnhub JSON yanıtı.");
        return {};
    }
    const QJsonObject o = doc.object();
    const double price = o.value(QStringLiteral("c")).toDouble();
    if (!std::isfinite(price) || price <= 0.0) {
        if (errorOut) *errorOut = QStringLiteral("Finnhub geçersiz fiyat yanıtı.");
        return {};
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const qint64 ts = static_cast<qint64>(o.value(QStringLiteral("t")).toDouble());
    Quote item;
    item.symbol = symbol;
    item.name = symbol;
    item.category = QStringLiteral("us");
    item.currency = QStringLiteral("USD");
    item.price = price;
    item.dailyChange = o.value(QStringLiteral("d")).toDouble();
    item.changePercent24h = o.value(QStringLiteral("dp")).toDouble();
    item.high24h = o.value(QStringLiteral("h")).toDouble();
    item.low24h = o.value(QStringLiteral("l")).toDouble();
    item.providerId = QStringLiteral("finnhub");
    item.timestampUtc = ts > 0 ? QDateTime::fromSecsSinceEpoch(ts, QTimeZone::utc()) : now;
    item.receivedTimestampUtc = now;
    item.freshness = DataFreshness::Fresh;
    item.isDemo = false;
    item.dataKind = QStringLiteral("market_price");
    item.delayNote = QStringLiteral("Gerçek zamanlı / ABD borsaları");
    item.licenseNote = QStringLiteral("Finnhub BYOK (60 çağrı/dk, ticari olmayan kullanım)");
    return {item};
}

bool FinnhubProvider::isConfigured() const
{
    return m_nam != nullptr && m_secrets != nullptr
        && !m_secrets->readSecret(QStringLiteral("finnhub_api_key")).trimmed().isEmpty();
}

void FinnhubProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    if (!isConfigured()) {
        callback({}, QStringLiteral("Finnhub API anahtarı KWallet içinde tanımlı değil (BYOK)."));
        return;
    }
    const QString key = m_secrets->readSecret(QStringLiteral("finnhub_api_key")).trimmed();
    const QStringList target = symbols.isEmpty()
        ? QStringList{QStringLiteral("AAPL"), QStringLiteral("JPM")}
        : symbols;

    auto acc = std::make_shared<QVector<Quote>>();
    auto remaining = std::make_shared<int>(target.size());
    auto lastErr = std::make_shared<QString>();
    auto cbPtr = std::make_shared<QuoteCallback>(std::move(callback));

    for (const QString &sym : target) {
        QUrl url(QStringLiteral("https://finnhub.io/api/v1/quote"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("symbol"), sym);
        url.setQuery(q);

        QNetworkRequest req(url);
        req.setRawHeader("X-Finnhub-Token", key.toUtf8());
        req.setTransferTimeout(5000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [reply, sym, acc, remaining, lastErr, cbPtr]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (httpStatus == 401 || httpStatus == 403) {
                *lastErr = QStringLiteral("Finnhub yetkilendirme hatası (HTTP %1) — API anahtarınızı kontrol edin.").arg(httpStatus);
            } else if (httpStatus == 429) {
                *lastErr = QStringLiteral("Finnhub rate-limit / kota aşımı (HTTP 429).");
            } else if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
                *lastErr = QStringLiteral("Finnhub isteği başarısız (HTTP %1).").arg(httpStatus);
            } else {
                QString err;
                const auto parsed = parseQuoteJson(reply->readAll(), sym, &err);
                if (!parsed.isEmpty()) acc->append(parsed);
                else if (!err.isEmpty()) *lastErr = err;
            }
            if (--(*remaining) == 0) {
                if (!acc->isEmpty()) (*cbPtr)(*acc, {});
                else (*cbPtr)({}, lastErr->isEmpty() ? QStringLiteral("Finnhub boş yanıt döndü.") : *lastErr);
            }
        });
    }
}

void FinnhubProvider::fetchCandles(const QString &, const QString &, int, CandleCallback callback)
{
    if (!isConfigured()) {
        callback({}, QStringLiteral("Finnhub API anahtarı KWallet içinde tanımlı değil (BYOK)."));
        return;
    }
    callback({}, QStringLiteral("Finnhub OHLC yürütmesi Aşama 0.4'te etkinleştirilecektir."));
}

// --- BitstampProvider (Keyless Public REST v2) ---
BitstampProvider::BitstampProvider(QNetworkAccessManager *nam, QObject *parent)
    : IMarketProvider(parent), m_nam(nam)
{
}

ProviderCapabilities BitstampProvider::capabilities() const
{
    return {
        QStringLiteral("bitstamp"),
        QStringLiteral("Bitstamp Public"),
        false,
        true,
        true,
        15,
        {QStringLiteral("crypto")},
        QStringLiteral("Ücretsiz kamuya açık REST v2 API (anahtarsız; resmî hız limiti ve HTTP 429 geri çekilmesine tabidir)."),
        QStringLiteral("Gerçek zamanlı (anlık spot)"),
    };
}

QVector<Quote> BitstampProvider::parseTickerJson(const QByteArray &json, const QString &pair, QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Bitstamp Ticker JSON yanıtı.");
        return {};
    }
    const QJsonObject o = doc.object();
    const double price = o.value(QStringLiteral("last")).toString().toDouble();
    if (!std::isfinite(price) || price <= 0.0) {
        if (errorOut) *errorOut = QStringLiteral("Bitstamp geçersiz fiyat yanıtı.");
        return {};
    }
    const QString normPair = pair.trimmed().toLower();
    QString sym;
    QString name;
    QString currency = QStringLiteral("USD");
    if (normPair == QStringLiteral("btcusdt")) { sym = QStringLiteral("BTCUSDT"); name = QStringLiteral("Bitcoin / USDT (Bitstamp)"); currency = QStringLiteral("USDT"); }
    else if (normPair == QStringLiteral("ethusdt")) { sym = QStringLiteral("ETHUSDT"); name = QStringLiteral("Ethereum / USDT (Bitstamp)"); currency = QStringLiteral("USDT"); }
    else if (normPair == QStringLiteral("btcusd")) { sym = QStringLiteral("BTC/USD"); name = QStringLiteral("Bitcoin (Bitstamp)"); currency = QStringLiteral("USD"); }
    else if (normPair == QStringLiteral("ethusd")) { sym = QStringLiteral("ETH/USD"); name = QStringLiteral("Ethereum (Bitstamp)"); currency = QStringLiteral("USD"); }
    else if (normPair == QStringLiteral("btceur")) { sym = QStringLiteral("BTC/EUR"); name = QStringLiteral("Bitcoin / EUR (Bitstamp)"); currency = QStringLiteral("EUR"); }
    else if (normPair == QStringLiteral("etheur")) { sym = QStringLiteral("ETH/EUR"); name = QStringLiteral("Ethereum / EUR (Bitstamp)"); currency = QStringLiteral("EUR"); }
    else if (normPair == QStringLiteral("solusd")) { sym = QStringLiteral("SOL/USD"); name = QStringLiteral("Solana (Bitstamp)"); currency = QStringLiteral("USD"); }
    else {
        if (errorOut) *errorOut = QStringLiteral("Bitstamp tarafından desteklenmeyen parite: ") + pair;
        return {};
    }

    const QDateTime now = QDateTime::currentDateTimeUtc();
    const qint64 ts = o.value(QStringLiteral("timestamp")).toString().toLongLong();
    const double open24 = o.value(QStringLiteral("open_24")).toString().toDouble();

    Quote q;
    q.instrumentId = QStringLiteral("BITSTAMP:") + sym;
    q.symbol = sym;
    q.name = name;
    q.category = QStringLiteral("crypto");
    q.exchange = QStringLiteral("BITSTAMP");
    q.currency = currency;
    q.price = price;
    q.dailyChange = (std::isfinite(open24) && open24 > 0.0) ? (price - open24) : 0.0;
    q.changePercent24h = o.value(QStringLiteral("percent_change_24")).toString().toDouble();
    q.high24h = o.value(QStringLiteral("high")).toString().toDouble();
    q.low24h = o.value(QStringLiteral("low")).toString().toDouble();
    q.volume24h = o.value(QStringLiteral("volume")).toString().toDouble();
    q.providerId = QStringLiteral("bitstamp");
    q.timestampUtc = ts > 0 ? QDateTime::fromSecsSinceEpoch(ts, QTimeZone::utc()) : now;
    q.receivedTimestampUtc = now;
    q.freshness = DataFreshness::Fresh;
    q.isDemo = false;
    q.dataKind = QStringLiteral("market_price");
    q.delayNote = QStringLiteral("Gerçek zamanlı (anlık spot)");
    q.licenseNote = QStringLiteral("Bitstamp Public REST v2 API (anahtarsız; resmî hız limiti / HTTP 429)");
    return {q};
}

QVector<Candle> BitstampProvider::parseOhlcJson(const QByteArray &json, QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Bitstamp OHLC JSON yanıtı.");
        return {};
    }
    const QJsonArray rows = doc.object().value(QStringLiteral("data")).toObject().value(QStringLiteral("ohlc")).toArray();
    QVector<Candle> out;
    out.reserve(rows.size());
    for (const auto &v : rows) {
        const QJsonObject o = v.toObject();
        const qint64 tsMs = o.value(QStringLiteral("timestamp")).toString().toLongLong() * 1000LL;
        const double op = o.value(QStringLiteral("open")).toString().toDouble();
        const double hi = o.value(QStringLiteral("high")).toString().toDouble();
        const double lo = o.value(QStringLiteral("low")).toString().toDouble();
        const double cl = o.value(QStringLiteral("close")).toString().toDouble();
        const double vol = o.value(QStringLiteral("volume")).toString().toDouble();
        if (!std::isfinite(op) || !std::isfinite(hi) || !std::isfinite(lo) || !std::isfinite(cl) || hi < lo || cl <= 0.0)
            continue;
        out.push_back({tsMs, op, hi, lo, cl, std::isfinite(vol) ? vol : 0.0});
    }
    return out;
}

void BitstampProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Bitstamp quote request already in progress."));
        return;
    }
    const QStringList targetPairs = symbols.isEmpty()
        ? QStringList{QStringLiteral("btcusdt"), QStringLiteral("ethusdt"), QStringLiteral("btcusd"), QStringLiteral("ethusd"), QStringLiteral("btceur"), QStringLiteral("etheur")}
        : symbols;

    m_quotesInFlight = true;
    auto acc = std::make_shared<QVector<Quote>>();
    auto remaining = std::make_shared<int>(targetPairs.size());
    auto lastErr = std::make_shared<QString>();
    auto cbPtr = std::make_shared<QuoteCallback>(std::move(callback));

    for (const QString &rawPair : targetPairs) {
        const QString pair = rawPair.trimmed().toLower();
        QUrl url(QStringLiteral("https://www.bitstamp.net/api/v2/ticker/%1/").arg(pair));
        QNetworkRequest req(url);
        req.setTransferTimeout(5000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, pair, acc, remaining, lastErr, cbPtr]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (httpStatus == 429) {
                *lastErr = QStringLiteral("Bitstamp rate-limit (HTTP 429); backing off.");
            } else if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
                *lastErr = reply->errorString();
            } else {
                QString err;
                const auto parsed = parseTickerJson(reply->readAll(), pair, &err);
                if (!parsed.isEmpty())
                    acc->append(parsed);
                else if (!err.isEmpty())
                    *lastErr = err;
            }
            if (--(*remaining) == 0) {
                m_quotesInFlight = false;
                if (!acc->isEmpty())
                    (*cbPtr)(*acc, {});
                else
                    (*cbPtr)({}, lastErr->isEmpty() ? QStringLiteral("Bitstamp boş yanıt döndü.") : *lastErr);
            }
        });
    }
}

void BitstampProvider::fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_candlesInFlight) {
        callback({}, QStringLiteral("Bitstamp OHLC request already in progress."));
        return;
    }
    m_candlesInFlight = true;
    QString pair = QStringLiteral("btcusd");
    const QString symUp = symbol.trimmed().toUpper();
    if (symUp == QStringLiteral("BTCUSDT") || symUp == QStringLiteral("BTC/USDT")) pair = QStringLiteral("btcusdt");
    else if (symUp == QStringLiteral("ETHUSDT") || symUp == QStringLiteral("ETH/USDT")) pair = QStringLiteral("ethusdt");
    else if (symUp == QStringLiteral("BTC/EUR") || symUp == QStringLiteral("BTCEUR")) pair = QStringLiteral("btceur");
    else if (symUp == QStringLiteral("ETH/EUR") || symUp == QStringLiteral("ETHEUR")) pair = QStringLiteral("etheur");
    else if (symUp.contains(QStringLiteral("ETH"))) pair = QStringLiteral("ethusd");
    else if (symUp.contains(QStringLiteral("SOL"))) pair = QStringLiteral("solusd");
    int stepSec = 3600;
    if (interval == QStringLiteral("15m")) stepSec = 900;
    else if (interval == QStringLiteral("1d")) stepSec = 86400;

    QUrl url(QStringLiteral("https://www.bitstamp.net/api/v2/ohlc/%1/?step=%2&limit=%3")
                 .arg(pair).arg(stepSec).arg(qBound(10, limit, 500)));
    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_candlesInFlight = false;
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Bitstamp OHLC rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QString err;
        const auto candles = parseOhlcJson(reply->readAll(), &err);
        callback(candles, err);
    });
}

// --- CryptoComProvider (Keyless Public REST v1: BTC_USDT, ETH_USDT, SOL_USDT) ---
CryptoComProvider::CryptoComProvider(QNetworkAccessManager *nam, QObject *parent)
    : IMarketProvider(parent), m_nam(nam)
{
}

ProviderCapabilities CryptoComProvider::capabilities() const
{
    return {
        QStringLiteral("cryptocom"),
        QStringLiteral("Crypto.com Public"),
        false,
        true,
        true,
        15,
        {QStringLiteral("crypto")},
        QStringLiteral("Ücretsiz kamuya açık Exchange REST v1 API (anahtarsız; resmî hız limitine tabidir)."),
        QStringLiteral("Gerçek zamanlı (anlık spot)"),
    };
}

QVector<Quote> CryptoComProvider::parseTickersJson(const QByteArray &json, QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Crypto.com Ticker JSON yanıtı.");
        return {};
    }
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("code")).toInt(-1) != 0) {
        if (errorOut) *errorOut = QStringLiteral("Crypto.com API hata kodu döndü.");
        return {};
    }
    const QJsonArray data = root.value(QStringLiteral("result")).toObject().value(QStringLiteral("data")).toArray();
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QVector<Quote> out;
    for (const auto &v : data) {
        const QJsonObject o = v.toObject();
        const QString inst = o.value(QStringLiteral("i")).toString().trimmed().toUpper();
        const double price = o.value(QStringLiteral("a")).toString().toDouble();
        if (inst.isEmpty() || !std::isfinite(price) || price <= 0.0)
            continue;
        QString sym = inst;
        sym.remove(QLatin1Char('_'));
        QString name = sym;
        if (sym == QStringLiteral("BTCUSDT")) name = QStringLiteral("Bitcoin / USDT (Crypto.com)");
        else if (sym == QStringLiteral("ETHUSDT")) name = QStringLiteral("Ethereum / USDT (Crypto.com)");
        else if (sym == QStringLiteral("SOLUSDT")) name = QStringLiteral("Solana / USDT (Crypto.com)");

        const qint64 tsMs = static_cast<qint64>(o.value(QStringLiteral("t")).toDouble());
        const double changeRatio = o.value(QStringLiteral("c")).toString().toDouble(); // e.g. -0.0017 -> -0.17%

        Quote q;
        q.instrumentId = QStringLiteral("CRYPTOCOM:") + sym;
        q.symbol = sym;
        q.name = name;
        q.category = QStringLiteral("crypto");
        q.exchange = QStringLiteral("CRYPTOCOM");
        q.currency = sym.endsWith(QStringLiteral("USDT")) ? QStringLiteral("USDT") : QStringLiteral("USD");
        q.price = price;
        q.changePercent24h = std::isfinite(changeRatio) ? (changeRatio * 100.0) : 0.0;
        q.high24h = o.value(QStringLiteral("h")).toString().toDouble();
        q.low24h = o.value(QStringLiteral("l")).toString().toDouble();
        q.volume24h = o.value(QStringLiteral("vv")).toString().toDouble();
        q.providerId = QStringLiteral("cryptocom");
        q.timestampUtc = tsMs > 0 ? QDateTime::fromMSecsSinceEpoch(tsMs, QTimeZone::utc()) : now;
        q.receivedTimestampUtc = now;
        q.freshness = DataFreshness::Fresh;
        q.isDemo = false;
        q.dataKind = QStringLiteral("market_price");
        q.delayNote = QStringLiteral("Gerçek zamanlı (anlık spot)");
        q.licenseNote = QStringLiteral("Crypto.com Exchange Public REST v1 (anahtarsız)");
        out.push_back(q);
    }
    return out;
}

QVector<Candle> CryptoComProvider::parseCandlestickJson(const QByteArray &json, QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Crypto.com OHLC JSON yanıtı.");
        return {};
    }
    const QJsonArray rows = doc.object().value(QStringLiteral("result")).toObject().value(QStringLiteral("data")).toArray();
    QVector<Candle> out;
    out.reserve(rows.size());
    for (const auto &v : rows) {
        const QJsonObject o = v.toObject();
        const qint64 tsMs = static_cast<qint64>(o.value(QStringLiteral("t")).toDouble());
        const double op = o.value(QStringLiteral("o")).toString().toDouble();
        const double hi = o.value(QStringLiteral("h")).toString().toDouble();
        const double lo = o.value(QStringLiteral("l")).toString().toDouble();
        const double cl = o.value(QStringLiteral("c")).toString().toDouble();
        const double vol = o.value(QStringLiteral("v")).toString().toDouble();
        if (!std::isfinite(op) || !std::isfinite(hi) || !std::isfinite(lo) || !std::isfinite(cl) || hi < lo || cl <= 0.0)
            continue;
        out.push_back({tsMs, op, hi, lo, cl, std::isfinite(vol) ? vol : 0.0});
    }
    return out;
}

void CryptoComProvider::fetchQuotes(const QStringList &symbols, QuoteCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Crypto.com quote request already in progress."));
        return;
    }
    const QStringList target = symbols.isEmpty()
        ? QStringList{QStringLiteral("BTC_USDT"), QStringLiteral("ETH_USDT"), QStringLiteral("SOL_USDT")}
        : symbols;

    m_quotesInFlight = true;
    auto acc = std::make_shared<QVector<Quote>>();
    auto remaining = std::make_shared<int>(target.size());
    auto lastErr = std::make_shared<QString>();
    auto cbPtr = std::make_shared<QuoteCallback>(std::move(callback));

    for (const QString &inst : target) {
        QUrl url(QStringLiteral("https://api.crypto.com/exchange/v1/public/get-tickers?instrument_name=%1").arg(inst));
        QNetworkRequest req(url);
        req.setTransferTimeout(5000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, acc, remaining, lastErr, cbPtr]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (httpStatus == 429) {
                *lastErr = QStringLiteral("Crypto.com rate-limit (HTTP 429); backing off.");
            } else if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
                *lastErr = reply->errorString();
            } else {
                QString err;
                const auto parsed = parseTickersJson(reply->readAll(), &err);
                if (!parsed.isEmpty()) acc->append(parsed);
                else if (!err.isEmpty()) *lastErr = err;
            }
            if (--(*remaining) == 0) {
                m_quotesInFlight = false;
                if (!acc->isEmpty()) (*cbPtr)(*acc, {});
                else (*cbPtr)({}, lastErr->isEmpty() ? QStringLiteral("Crypto.com boş yanıt döndü.") : *lastErr);
            }
        });
    }
}

void CryptoComProvider::fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_candlesInFlight) {
        callback({}, QStringLiteral("Crypto.com OHLC request already in progress."));
        return;
    }
    m_candlesInFlight = true;
    QString inst = QStringLiteral("SOL_USDT");
    const QString up = symbol.trimmed().toUpper();
    if (up.contains(QStringLiteral("BTC"))) inst = QStringLiteral("BTC_USDT");
    else if (up.contains(QStringLiteral("ETH"))) inst = QStringLiteral("ETH_USDT");
    const QString tf = (interval == QStringLiteral("15m") || interval == QStringLiteral("1d")) ? interval : QStringLiteral("1h");

    QUrl url(QStringLiteral("https://api.crypto.com/exchange/v1/public/get-candlestick?instrument_name=%1&timeframe=%2&count=%3")
                 .arg(inst, tf).arg(qBound(10, limit, 300)));
    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback)]() {
        m_candlesInFlight = false;
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (httpStatus == 429) {
            callback({}, QStringLiteral("Crypto.com OHLC rate-limit (HTTP 429)."));
            return;
        }
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QString err;
        const auto candles = parseCandlestickJson(reply->readAll(), &err);
        callback(candles, err);
    });
}

// --- YahooFinanceProvider (Keyless Public Chart v8: all 20 global instruments) ---
YahooFinanceProvider::YahooFinanceProvider(QNetworkAccessManager *nam, QObject *parent)
    : IMarketProvider(parent), m_nam(nam)
{
}

ProviderCapabilities YahooFinanceProvider::capabilities() const
{
    return {
        QStringLiteral("yahoo"),
        QStringLiteral("Yahoo Finance Public"),
        false,
        true,
        true,
        60,
        {QStringLiteral("forex"), QStringLiteral("metals"), QStringLiteral("bist"),
         QStringLiteral("eu"), QStringLiteral("asia"), QStringLiteral("indices"),
         QStringLiteral("energy"), QStringLiteral("agriculture")},
        QStringLiteral("Ücretsiz kamuya açık Yahoo Finance v8 Chart API (anahtarsız)."),
        QStringLiteral("Piyasa bazlı (gerçek zamanlı / 15 dk gecikmeli)"),
    };
}

QVector<Quote> YahooFinanceProvider::parseChartJson(
    const QByteArray &json,
    const QString &catalogSymbol,
    const QString &name,
    const QString &category,
    QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Yahoo Finance JSON yanıtı.");
        return {};
    }
    const QJsonArray results = doc.object().value(QStringLiteral("chart")).toObject().value(QStringLiteral("result")).toArray();
    if (results.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Yahoo Finance yanıtında sonuç yok.");
        return {};
    }
    const QJsonObject meta = results.first().toObject().value(QStringLiteral("meta")).toObject();
    const double price = meta.value(QStringLiteral("regularMarketPrice")).toDouble();
    if (!std::isfinite(price) || price <= 0.0) {
        if (errorOut) *errorOut = QStringLiteral("Yahoo Finance geçersiz fiyat.");
        return {};
    }
    const double prevClose = meta.value(QStringLiteral("chartPreviousClose")).toDouble();
    const double chg = (std::isfinite(prevClose) && prevClose > 0.0) ? (price - prevClose) : 0.0;
    const double chgPct = (std::isfinite(prevClose) && prevClose > 0.0) ? ((chg / prevClose) * 100.0) : 0.0;
    const qint64 ts = static_cast<qint64>(meta.value(QStringLiteral("regularMarketTime")).toDouble());
    const QDateTime now = QDateTime::currentDateTimeUtc();

    Quote q;
    q.instrumentId = QStringLiteral("YAHOO:") + catalogSymbol;
    q.symbol = catalogSymbol;
    q.name = name;
    q.category = category;
    q.exchange = meta.value(QStringLiteral("exchangeName")).toString(QStringLiteral("YAHOO"));
    q.currency = meta.value(QStringLiteral("currency")).toString(QStringLiteral("USD"));
    q.price = price;
    q.dailyChange = chg;
    q.changePercent24h = chgPct;
    q.high24h = meta.value(QStringLiteral("regularMarketDayHigh")).toDouble(price);
    q.low24h = meta.value(QStringLiteral("regularMarketDayLow")).toDouble(price);
    q.volume24h = meta.value(QStringLiteral("regularMarketVolume")).toDouble(0.0);
    q.providerId = QStringLiteral("yahoo");
    q.timestampUtc = ts > 0 ? QDateTime::fromSecsSinceEpoch(ts, QTimeZone::utc()) : now;
    q.receivedTimestampUtc = now;
    q.freshness = DataFreshness::Fresh;
    q.isDemo = false;
    q.hasPrice = true;
    q.statusLabel = QStringLiteral("CANLI");
    q.dataKind = QStringLiteral("market_price");
    q.delayNote = QStringLiteral("Piyasa bazlı (gerçek zamanlı / 15 dk gecikmeli)");
    q.licenseNote = QStringLiteral("Yahoo Finance Public v8 (anahtarsız)");
    return {q};
}

void YahooFinanceProvider::fetchQuotes(const QStringList &, QuoteCallback callback)
{
    if (!m_nam) {
        callback({}, QStringLiteral("Network manager unavailable."));
        return;
    }
    if (m_quotesInFlight) {
        callback({}, QStringLiteral("Yahoo Finance request already in progress."));
        return;
    }
    struct YahooSpec { QString yahooSym; QString catSym; QString name; QString category; };
    const QVector<YahooSpec> specs = {
        {QStringLiteral("EURUSD=X"), QStringLiteral("EUR/USD"), QStringLiteral("Euro / ABD Doları"), QStringLiteral("forex")},
        {QStringLiteral("GC=F"), QStringLiteral("XAU/USD"), QStringLiteral("Ons Altın"), QStringLiteral("metals")},
        {QStringLiteral("SI=F"), QStringLiteral("XAG/USD"), QStringLiteral("Ons Gümüş"), QStringLiteral("metals")},
        {QStringLiteral("THYAO.IS"), QStringLiteral("THYAO"), QStringLiteral("Türk Hava Yolları"), QStringLiteral("bist")},
        {QStringLiteral("GARAN.IS"), QStringLiteral("GARAN"), QStringLiteral("Garanti BBVA"), QStringLiteral("bist")},
        {QStringLiteral("SAP.DE"), QStringLiteral("SAP"), QStringLiteral("SAP SE (XETRA)"), QStringLiteral("eu")},
        {QStringLiteral("7203.T"), QStringLiteral("7203"), QStringLiteral("Toyota Motor Corp."), QStringLiteral("asia")},
        {QStringLiteral("AAPL"), QStringLiteral("AAPL"), QStringLiteral("Apple Inc."), QStringLiteral("us")},
        {QStringLiteral("JPM"), QStringLiteral("JPM"), QStringLiteral("JPMorgan Chase & Co."), QStringLiteral("us")},
        {QStringLiteral("^GSPC"), QStringLiteral("SPX"), QStringLiteral("S&P 500 Endeksi"), QStringLiteral("indices")},
        {QStringLiteral("^IXIC"), QStringLiteral("IXIC"), QStringLiteral("NASDAQ Composite Endeksi"), QStringLiteral("indices")},
        {QStringLiteral("^DJI"), QStringLiteral("DJI"), QStringLiteral("Dow Jones Industrial Average"), QStringLiteral("indices")},
        {QStringLiteral("^GDAXI"), QStringLiteral("GDAXI"), QStringLiteral("DAX Endeksi"), QStringLiteral("indices")},
        {QStringLiteral("^FTSE"), QStringLiteral("FTSE"), QStringLiteral("FTSE 100 Endeksi"), QStringLiteral("indices")},
        {QStringLiteral("^N225"), QStringLiteral("N225"), QStringLiteral("Nikkei 225 Endeksi"), QStringLiteral("indices")},
        {QStringLiteral("XU100.IS"), QStringLiteral("XU100"), QStringLiteral("BIST 100 Endeksi"), QStringLiteral("indices")},
        {QStringLiteral("CL=F"), QStringLiteral("WTI"), QStringLiteral("Ham Petrol (WTI)"), QStringLiteral("energy")},
        {QStringLiteral("BZ=F"), QStringLiteral("BRENT"), QStringLiteral("Brent Ham Petrol"), QStringLiteral("energy")},
        {QStringLiteral("NG=F"), QStringLiteral("NG"), QStringLiteral("Doğal Gaz (Henry Hub)"), QStringLiteral("energy")},
        {QStringLiteral("ZW=F"), QStringLiteral("ZW"), QStringLiteral("Buğday (Wheat)"), QStringLiteral("agriculture")},
        {QStringLiteral("ZC=F"), QStringLiteral("ZC"), QStringLiteral("Mısır (Corn)"), QStringLiteral("agriculture")},
        {QStringLiteral("ZS=F"), QStringLiteral("ZS"), QStringLiteral("Soya Fasulyesi (Soybeans)"), QStringLiteral("agriculture")},
        {QStringLiteral("KC=F"), QStringLiteral("KC"), QStringLiteral("Kahve (Coffee)"), QStringLiteral("agriculture")},
        {QStringLiteral("SB=F"), QStringLiteral("SB"), QStringLiteral("Şeker (Sugar)"), QStringLiteral("agriculture")},
    };

    m_quotesInFlight = true;
    auto acc = std::make_shared<QVector<Quote>>();
    auto remaining = std::make_shared<int>(specs.size());
    auto lastErr = std::make_shared<QString>();
    auto cbPtr = std::make_shared<QuoteCallback>(std::move(callback));

    for (const auto &s : specs) {
        QUrl url(QStringLiteral("https://query1.finance.yahoo.com/v8/finance/chart/%1?interval=1d&range=1d")
                     .arg(QString::fromUtf8(QUrl::toPercentEncoding(s.yahooSym))));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Mozilla/5.0"));
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, s, acc, remaining, lastErr, cbPtr]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() == QNetworkReply::NoError && httpStatus < 400) {
                QString err;
                const auto parsed = parseChartJson(reply->readAll(), s.catSym, s.name, s.category, &err);
                if (!parsed.isEmpty()) acc->append(parsed);
                else if (!err.isEmpty()) *lastErr = err;
            } else {
                *lastErr = reply->errorString();
            }
            if (--(*remaining) == 0) {
                m_quotesInFlight = false;
                if (!acc->isEmpty()) (*cbPtr)(*acc, {});
                else (*cbPtr)({}, lastErr->isEmpty() ? QStringLiteral("Yahoo Finance boş yanıt döndü.") : *lastErr);
            }
        });
    }
}

QVector<Candle> YahooFinanceProvider::parseOhlcJson(const QByteArray &json, QString *errorOut)
{
    if (errorOut) errorOut->clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz Yahoo Finance OHLC JSON yanıtı.");
        return {};
    }
    const QJsonArray results = doc.object().value(QStringLiteral("chart")).toObject().value(QStringLiteral("result")).toArray();
    if (results.isEmpty())
        return {};
    const QJsonObject r0 = results.first().toObject();
    const QJsonArray tsArr = r0.value(QStringLiteral("timestamp")).toArray();
    const QJsonArray qArr = r0.value(QStringLiteral("indicators")).toObject().value(QStringLiteral("quote")).toArray();
    if (tsArr.isEmpty() || qArr.isEmpty())
        return {};
    const QJsonObject q0 = qArr.first().toObject();
    const QJsonArray opens = q0.value(QStringLiteral("open")).toArray();
    const QJsonArray highs = q0.value(QStringLiteral("high")).toArray();
    const QJsonArray lows = q0.value(QStringLiteral("low")).toArray();
    const QJsonArray closes = q0.value(QStringLiteral("close")).toArray();
    const QJsonArray vols = q0.value(QStringLiteral("volume")).toArray();

    const int n = qMin(tsArr.size(), qMin(opens.size(), qMin(highs.size(), qMin(lows.size(), closes.size()))));
    QVector<Candle> out;
    out.reserve(n);
    for (int i = 0; i < n; ++i) {
        if (opens[i].isNull() || highs[i].isNull() || lows[i].isNull() || closes[i].isNull())
            continue;
        const double o = opens[i].toDouble();
        const double h = highs[i].toDouble();
        const double l = lows[i].toDouble();
        const double c = closes[i].toDouble();
        const double v = (i < vols.size() && !vols[i].isNull()) ? vols[i].toDouble() : 0.0;
        if (!std::isfinite(o) || !std::isfinite(h) || !std::isfinite(l) || !std::isfinite(c) || h < l || c <= 0.0)
            continue;
        out.push_back({static_cast<qint64>(tsArr[i].toDouble()) * 1000LL, o, h, l, c, std::isfinite(v) ? v : 0.0});
    }
    return out;
}

void YahooFinanceProvider::fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback)
{
    if (!m_nam || symbol.trimmed().isEmpty()) {
        callback({}, QStringLiteral("Yahoo Finance OHLC için sembol gerekli."));
        return;
    }
    static const QHash<QString, QString> kSymMap = {
        {QStringLiteral("EUR/USD"), QStringLiteral("EURUSD=X")},
        {QStringLiteral("USD/TRY"), QStringLiteral("USDTRY=X")},
        {QStringLiteral("USD/EUR"), QStringLiteral("USDEUR=X")},
        {QStringLiteral("USD/GBP"), QStringLiteral("USDGBP=X")},
        {QStringLiteral("XAU/USD"), QStringLiteral("GC=F")},
        {QStringLiteral("XAG/USD"), QStringLiteral("SI=F")},
        {QStringLiteral("THYAO"), QStringLiteral("THYAO.IS")},
        {QStringLiteral("GARAN"), QStringLiteral("GARAN.IS")},
        {QStringLiteral("SAP"), QStringLiteral("SAP.DE")},
        {QStringLiteral("7203"), QStringLiteral("7203.T")},
        {QStringLiteral("AAPL"), QStringLiteral("AAPL")},
        {QStringLiteral("JPM"), QStringLiteral("JPM")},
        {QStringLiteral("SPX"), QStringLiteral("^GSPC")},
        {QStringLiteral("IXIC"), QStringLiteral("^IXIC")},
        {QStringLiteral("DJI"), QStringLiteral("^DJI")},
        {QStringLiteral("GDAXI"), QStringLiteral("^GDAXI")},
        {QStringLiteral("FTSE"), QStringLiteral("^FTSE")},
        {QStringLiteral("N225"), QStringLiteral("^N225")},
        {QStringLiteral("XU100"), QStringLiteral("XU100.IS")},
        {QStringLiteral("WTI"), QStringLiteral("CL=F")},
        {QStringLiteral("BRENT"), QStringLiteral("BZ=F")},
        {QStringLiteral("NG"), QStringLiteral("NG=F")},
        {QStringLiteral("ZW"), QStringLiteral("ZW=F")},
        {QStringLiteral("ZC"), QStringLiteral("ZC=F")},
        {QStringLiteral("ZS"), QStringLiteral("ZS=F")},
        {QStringLiteral("KC"), QStringLiteral("KC=F")},
        {QStringLiteral("SB"), QStringLiteral("SB=F")},
    };
    const QString up = symbol.trimmed().toUpper();
    const QString ySym = kSymMap.value(up, up);
    QString yInterval = QStringLiteral("1h");
    QString yRange = QStringLiteral("1mo");
    if (interval == QStringLiteral("15m")) { yInterval = QStringLiteral("15m"); yRange = QStringLiteral("5d"); }
    else if (interval == QStringLiteral("1d")) { yInterval = QStringLiteral("1d"); yRange = QStringLiteral("6mo"); }

    QUrl url(QStringLiteral("https://query1.finance.yahoo.com/v8/finance/chart/%1?interval=%2&range=%3")
                 .arg(QString::fromUtf8(QUrl::toPercentEncoding(ySym)), yInterval, yRange));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Mozilla/5.0"));
    req.setTransferTimeout(6000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [reply, limit, callback = std::move(callback)]() {
        reply->deleteLater();
        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            callback({}, reply->errorString());
            return;
        }
        QString err;
        auto candles = parseOhlcJson(reply->readAll(), &err);
        if (limit > 0 && candles.size() > limit)
            candles = candles.mid(candles.size() - limit);
        callback(candles, err);
    });
}

} // namespace Zethropol::LiveMarket
