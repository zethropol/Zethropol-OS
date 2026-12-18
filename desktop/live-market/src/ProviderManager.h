#pragma once

#include "IMarketProvider.h"
#include <QHash>
#include <QObject>
#include <QVector>

namespace Zethropol::LiveMarket {

class QuoteValidator {
public:
    // Validates and sanitizes incoming quotes: rejects non-finite/<=0 prices,
    // rejects future timestamps (> nowUtc + maxFutureSkewSec), marks stale quotes,
    // and deduplicates by symbol.
    static QVector<Quote> sanitizeQuotes(
        const QVector<Quote> &incoming,
        const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(),
        int staleAfterSec = 300,
        int maxFutureSkewSec = 300);

    // Merges sanitized incoming quotes over existing last-known valid quotes.
    // Never overwrites valid live data with empty/corrupt/DEMO data.
    static QVector<Quote> mergePreservingLastKnown(
        const QVector<Quote> &lastKnown,
        const QVector<Quote> &incoming);

    // Stage 8.8: Classifies provider status into standardized UI labels:
    // CANLI, ANAHTAR GEREKLİ, YETKİLENDİRME HATASI, KOTA AŞIMI,
    // TLS / BAĞLANTI HATASI, SEMBOL DESTEKLENMİYOR, SAĞLAYICI HATASI, SON VERİ.
    static QString classifyProviderStatus(
        int httpStatus,
        const QString &errorText,
        bool isConfigured,
        bool hasLastKnown);
};

class ProviderManager : public QObject {
    Q_OBJECT
public:
    explicit ProviderManager(QObject *parent = nullptr);

    void registerProvider(IMarketProvider *provider);
    IMarketProvider *providerById(const QString &providerId) const;
    QVector<ProviderCapabilities> allCapabilities() const;
    QStringList registeredProviderIds() const;
    QStringList fallbackChainFor(const QString &providerId) const;

private:
    QHash<QString, IMarketProvider *> m_providers;
    QStringList m_order;
};

} // namespace Zethropol::LiveMarket
