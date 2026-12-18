#include "ProviderManager.h"

#include <QSet>
#include <cmath>

namespace Zethropol::LiveMarket {

QVector<Quote> QuoteValidator::sanitizeQuotes(
    const QVector<Quote> &incoming,
    const QDateTime &nowUtc,
    int staleAfterSec,
    int maxFutureSkewSec)
{
    QVector<Quote> out;
    out.reserve(incoming.size());
    QSet<QString> seenSymbols;

    for (const auto &raw : incoming) {
        if (raw.symbol.trimmed().isEmpty())
            continue;
        if (!std::isfinite(raw.price) || raw.price <= 0.0)
            continue;
        if (seenSymbols.contains(raw.symbol))
            continue;

        Quote q = raw;
        if (q.timestampUtc.isValid() && nowUtc.isValid()) {
            const qint64 futureSkew = nowUtc.secsTo(q.timestampUtc);
            if (futureSkew > maxFutureSkewSec)
                continue; // Reject future-dated timestamp
            const qint64 ageSec = q.timestampUtc.secsTo(nowUtc);
            if (ageSec > staleAfterSec)
                q.freshness = DataFreshness::Stale;
        }
        if (!q.receivedTimestampUtc.isValid())
            q.receivedTimestampUtc = nowUtc;
        if (q.high24h > 0.0 && q.low24h > 0.0 && q.high24h < q.low24h)
            qSwap(q.high24h, q.low24h);

        seenSymbols.insert(q.symbol);
        out.push_back(q);
    }
    return out;
}

QVector<Quote> QuoteValidator::mergePreservingLastKnown(
    const QVector<Quote> &lastKnown,
    const QVector<Quote> &incoming)
{
    if (incoming.isEmpty())
        return lastKnown;

    QHash<QString, Quote> bySymbol;
    QStringList order;
    for (const auto &q : lastKnown) {
        if (!bySymbol.contains(q.symbol))
            order.append(q.symbol);
        bySymbol.insert(q.symbol, q);
    }
    for (const auto &q : incoming) {
        if (bySymbol.contains(q.symbol)) {
            const auto &prev = bySymbol[q.symbol];
            // Never overwrite valid live data with DEMO data
            if (!prev.isDemo && q.isDemo)
                continue;
            // Never overwrite newer valid data with older stale data
            if (prev.timestampUtc.isValid() && q.timestampUtc.isValid() && q.timestampUtc < prev.timestampUtc && !prev.isDemo)
                continue;
            Quote merged = q;
            merged.isFavorite = prev.isFavorite || q.isFavorite;
            bySymbol.insert(q.symbol, merged);
        } else {
            order.append(q.symbol);
            bySymbol.insert(q.symbol, q);
        }
    }
    QVector<Quote> out;
    out.reserve(order.size());
    for (const auto &sym : order)
        out.push_back(bySymbol.value(sym));
    return out;
}

QString QuoteValidator::classifyProviderStatus(
    int httpStatus,
    const QString &errorText,
    bool isConfigured,
    bool hasLastKnown)
{
    if (!isConfigured)
        return QStringLiteral("ANAHTAR GEREKLİ");
    if (errorText.trimmed().isEmpty() && httpStatus < 400)
        return QStringLiteral("CANLI");
    if (errorText.contains(QStringLiteral("plan"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("available starting with"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("Grow"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("Pro plan"), Qt::CaseInsensitive))
        return QStringLiteral("PLAN KISITLI");
    if (httpStatus == 401 || httpStatus == 403
        || errorText.contains(QStringLiteral("401"))
        || errorText.contains(QStringLiteral("403"))
        || errorText.contains(QStringLiteral("unauthorized"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("invalid api key"), Qt::CaseInsensitive))
        return QStringLiteral("YETKİLENDİRME HATASI");
    if (httpStatus == 429
        || errorText.contains(QStringLiteral("429"))
        || errorText.contains(QStringLiteral("rate-limit"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("quota"), Qt::CaseInsensitive))
        return QStringLiteral("KOTA AŞIMI");
    if (errorText.contains(QStringLiteral("desteklenmeyen"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("unsupported"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("symbol not found"), Qt::CaseInsensitive))
        return QStringLiteral("SEMBOL DESTEKLENMİYOR");
    if (errorText.contains(QStringLiteral("SSL"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("TLS"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("wrong version"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("timeout"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("Host"), Qt::CaseInsensitive)
        || errorText.contains(QStringLiteral("Connection"), Qt::CaseInsensitive))
        return hasLastKnown ? QStringLiteral("SON VERİ") : QStringLiteral("TLS / BAĞLANTI HATASI");
    return hasLastKnown ? QStringLiteral("SON VERİ") : QStringLiteral("SAĞLAYICI HATASI");
}

ProviderManager::ProviderManager(QObject *parent) : QObject(parent) {}

void ProviderManager::registerProvider(IMarketProvider *provider)
{
    if (!provider)
        return;
    const QString id = provider->capabilities().providerId;
    if (id.isEmpty())
        return;
    if (!m_providers.contains(id))
        m_order.append(id);
    m_providers.insert(id, provider);
}

IMarketProvider *ProviderManager::providerById(const QString &providerId) const
{
    return m_providers.value(providerId, nullptr);
}

QVector<ProviderCapabilities> ProviderManager::allCapabilities() const
{
    QVector<ProviderCapabilities> out;
    out.reserve(m_order.size());
    for (const auto &id : m_order) {
        if (auto *p = m_providers.value(id, nullptr))
            out.push_back(p->capabilities());
    }
    return out;
}

QStringList ProviderManager::registeredProviderIds() const
{
    return m_order;
}

QStringList ProviderManager::fallbackChainFor(const QString &providerId) const
{
    QStringList candidates;
    if (providerId == QStringLiteral("binance")) {
        candidates = {QStringLiteral("bitstamp"), QStringLiteral("cryptocom"), QStringLiteral("kraken"), QStringLiteral("twelvedata")};
    } else if (providerId == QStringLiteral("bitstamp")) {
        candidates = {QStringLiteral("cryptocom"), QStringLiteral("kraken"), QStringLiteral("binance"), QStringLiteral("twelvedata")};
    } else if (providerId == QStringLiteral("cryptocom")) {
        candidates = {QStringLiteral("bitstamp"), QStringLiteral("kraken"), QStringLiteral("binance"), QStringLiteral("twelvedata")};
    } else if (providerId == QStringLiteral("kraken")) {
        candidates = {QStringLiteral("bitstamp"), QStringLiteral("cryptocom"), QStringLiteral("binance"), QStringLiteral("twelvedata")};
    } else if (providerId == QStringLiteral("frankfurter")) {
        candidates = {QStringLiteral("twelvedata")};
    } else if (providerId == QStringLiteral("twelvedata")) {
        candidates = {QStringLiteral("finnhub")};
    } else if (providerId == QStringLiteral("finnhub")) {
        candidates = {QStringLiteral("twelvedata")};
    }
    QStringList available;
    for (const auto &id : candidates) {
        if (auto *p = providerById(id); p && p->isConfigured())
            available.append(id);
    }
    return available;
}

} // namespace Zethropol::LiveMarket
