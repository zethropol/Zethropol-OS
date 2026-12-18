#pragma once

#include "MarketTypes.h"
#include <QObject>
#include <functional>

namespace Zethropol::LiveMarket {

class IMarketProvider : public QObject {
    Q_OBJECT
public:
    explicit IMarketProvider(QObject *parent = nullptr) : QObject(parent) {}
    ~IMarketProvider() override = default;

    virtual ProviderCapabilities capabilities() const = 0;
    virtual bool isConfigured() const = 0;

    using QuoteCallback = std::function<void(const QVector<Quote> &quotes, const QString &error)>;
    using CandleCallback = std::function<void(const QVector<Candle> &candles, const QString &error)>;

    virtual void fetchQuotes(const QStringList &symbols, QuoteCallback callback) = 0;
    virtual void fetchCandles(const QString &symbol, const QString &interval, int limit, CandleCallback callback) = 0;
};

} // namespace Zethropol::LiveMarket
