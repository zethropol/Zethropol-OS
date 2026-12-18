#include "InstrumentCatalog.h"

#include <QTime>
#include <algorithm>

namespace Zethropol::LiveMarket {

InstrumentCatalog::InstrumentCatalog()
{
    seedDefaultGlobalCatalog();
}

void InstrumentCatalog::seedDefaultGlobalCatalog()
{
    const QVector<Instrument> seed = {
        // Crypto
        {QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("BTCUSDT"), QStringLiteral("Bitcoin"), QStringLiteral("crypto"), QStringLiteral("BINANCE"), QStringLiteral("USDT"), QStringLiteral("bitstamp"), true, true},
        {QStringLiteral("BINANCE:ETHUSDT"), QStringLiteral("ETHUSDT"), QStringLiteral("Ethereum"), QStringLiteral("crypto"), QStringLiteral("BINANCE"), QStringLiteral("USDT"), QStringLiteral("bitstamp"), true, true},
        {QStringLiteral("BINANCE:SOLUSDT"), QStringLiteral("SOLUSDT"), QStringLiteral("Solana"), QStringLiteral("crypto"), QStringLiteral("BINANCE"), QStringLiteral("USDT"), QStringLiteral("cryptocom"), true, false},
        {QStringLiteral("BITSTAMP:BTC/EUR"), QStringLiteral("BTC/EUR"), QStringLiteral("Bitcoin / EUR"), QStringLiteral("crypto"), QStringLiteral("BITSTAMP"), QStringLiteral("EUR"), QStringLiteral("bitstamp"), true, false},
        {QStringLiteral("BITSTAMP:ETH/EUR"), QStringLiteral("ETH/EUR"), QStringLiteral("Ethereum / EUR"), QStringLiteral("crypto"), QStringLiteral("BITSTAMP"), QStringLiteral("EUR"), QStringLiteral("bitstamp"), true, false},
        // Forex
        {QStringLiteral("FX:USD/TRY"), QStringLiteral("USD/TRY"), QStringLiteral("ABD Doları / TL"), QStringLiteral("forex"), QStringLiteral("FX"), QStringLiteral("TRY"), QStringLiteral("frankfurter"), true, true},
        {QStringLiteral("FX:EUR/USD"), QStringLiteral("EUR/USD"), QStringLiteral("Euro / ABD Doları"), QStringLiteral("forex"), QStringLiteral("FX"), QStringLiteral("USD"), QStringLiteral("frankfurter"), true, false},
        // Metals
        {QStringLiteral("COMEX:XAU/USD"), QStringLiteral("XAU/USD"), QStringLiteral("Ons Altın"), QStringLiteral("metals"), QStringLiteral("COMEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, true},
        {QStringLiteral("COMEX:XAG/USD"), QStringLiteral("XAG/USD"), QStringLiteral("Ons Gümüş"), QStringLiteral("metals"), QStringLiteral("COMEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        // Equities: BIST, NASDAQ, NYSE, XETRA, TSE
        {QStringLiteral("BIST:THYAO"), QStringLiteral("THYAO"), QStringLiteral("Türk Hava Yolları"), QStringLiteral("bist"), QStringLiteral("BIST"), QStringLiteral("TRY"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("BIST:GARAN"), QStringLiteral("GARAN"), QStringLiteral("Garanti BBVA"), QStringLiteral("bist"), QStringLiteral("BIST"), QStringLiteral("TRY"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("NASDAQ:AAPL"), QStringLiteral("AAPL"), QStringLiteral("Apple Inc."), QStringLiteral("us"), QStringLiteral("NASDAQ"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("XETRA:AAPL"), QStringLiteral("AAPL"), QStringLiteral("Apple Inc. (XETRA)"), QStringLiteral("eu"), QStringLiteral("XETRA"), QStringLiteral("EUR"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("NYSE:JPM"), QStringLiteral("JPM"), QStringLiteral("JPMorgan Chase & Co."), QStringLiteral("us"), QStringLiteral("NYSE"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("XETRA:SAP"), QStringLiteral("SAP"), QStringLiteral("SAP SE (XETRA)"), QStringLiteral("eu"), QStringLiteral("XETRA"), QStringLiteral("EUR"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("TSE:7203"), QStringLiteral("7203"), QStringLiteral("Toyota Motor Corp."), QStringLiteral("asia"), QStringLiteral("TSE"), QStringLiteral("JPY"), QStringLiteral("twelvedata"), true, false},
        // Indices (strictly index symbols, never confused with ETFs)
        {QStringLiteral("INDEX:SPX"), QStringLiteral("SPX"), QStringLiteral("S&P 500 Endeksi"), QStringLiteral("indices"), QStringLiteral("INDEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("INDEX:IXIC"), QStringLiteral("IXIC"), QStringLiteral("NASDAQ Composite Endeksi"), QStringLiteral("indices"), QStringLiteral("INDEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("INDEX:DJI"), QStringLiteral("DJI"), QStringLiteral("Dow Jones Industrial Average"), QStringLiteral("indices"), QStringLiteral("INDEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("INDEX:GDAXI"), QStringLiteral("GDAXI"), QStringLiteral("DAX Endeksi"), QStringLiteral("indices"), QStringLiteral("INDEX"), QStringLiteral("EUR"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("INDEX:FTSE"), QStringLiteral("FTSE"), QStringLiteral("FTSE 100 Endeksi"), QStringLiteral("indices"), QStringLiteral("INDEX"), QStringLiteral("GBP"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("INDEX:N225"), QStringLiteral("N225"), QStringLiteral("Nikkei 225 Endeksi"), QStringLiteral("indices"), QStringLiteral("INDEX"), QStringLiteral("JPY"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("INDEX:XU100"), QStringLiteral("XU100"), QStringLiteral("BIST 100 Endeksi"), QStringLiteral("indices"), QStringLiteral("BIST"), QStringLiteral("TRY"), QStringLiteral("twelvedata"), true, false},
        // Energy Commodities (market price via BYOK; official EIA spot series tracked separately as statistics)
        {QStringLiteral("NYMEX:WTI"), QStringLiteral("WTI"), QStringLiteral("Ham Petrol (WTI)"), QStringLiteral("energy"), QStringLiteral("NYMEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("ICE:BRENT"), QStringLiteral("BRENT"), QStringLiteral("Brent Ham Petrol"), QStringLiteral("energy"), QStringLiteral("ICE"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("NYMEX:NG"), QStringLiteral("NG"), QStringLiteral("Doğal Gaz (Henry Hub)"), QStringLiteral("energy"), QStringLiteral("NYMEX"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        // Agriculture Commodities
        {QStringLiteral("CBOT:ZW"), QStringLiteral("ZW"), QStringLiteral("Buğday (Wheat)"), QStringLiteral("agriculture"), QStringLiteral("CBOT"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("CBOT:ZC"), QStringLiteral("ZC"), QStringLiteral("Mısır (Corn)"), QStringLiteral("agriculture"), QStringLiteral("CBOT"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("CBOT:ZS"), QStringLiteral("ZS"), QStringLiteral("Soya Fasulyesi (Soybeans)"), QStringLiteral("agriculture"), QStringLiteral("CBOT"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("ICE:KC"), QStringLiteral("KC"), QStringLiteral("Kahve (Coffee)"), QStringLiteral("agriculture"), QStringLiteral("ICE"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
        {QStringLiteral("ICE:SB"), QStringLiteral("SB"), QStringLiteral("Şeker (Sugar)"), QStringLiteral("agriculture"), QStringLiteral("ICE"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false},
    };
    for (const auto &i : seed)
        upsertInstrument(i);

    addMapping({QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("binance"), QStringLiteral("BTCUSDT"), 1, true, true});
    addMapping({QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("bitstamp"), QStringLiteral("btcusdt"), 2, true, true});
    addMapping({QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("cryptocom"), QStringLiteral("BTC_USDT"), 3, true, true});
    addMapping({QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("kraken"), QStringLiteral("XBTUSD"), 4, true, true});
    addMapping({QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("twelvedata"), QStringLiteral("BTC/USD"), 5, true, true});
    addMapping({QStringLiteral("BINANCE:ETHUSDT"), QStringLiteral("binance"), QStringLiteral("ETHUSDT"), 1, true, true});
    addMapping({QStringLiteral("BINANCE:ETHUSDT"), QStringLiteral("bitstamp"), QStringLiteral("ethusdt"), 2, true, true});
    addMapping({QStringLiteral("BINANCE:ETHUSDT"), QStringLiteral("cryptocom"), QStringLiteral("ETH_USDT"), 3, true, true});
    addMapping({QStringLiteral("BINANCE:ETHUSDT"), QStringLiteral("kraken"), QStringLiteral("ETHUSD"), 4, true, true});
    addMapping({QStringLiteral("BINANCE:SOLUSDT"), QStringLiteral("binance"), QStringLiteral("SOLUSDT"), 1, true, true});
    addMapping({QStringLiteral("BINANCE:SOLUSDT"), QStringLiteral("cryptocom"), QStringLiteral("SOL_USDT"), 2, true, true});
    addMapping({QStringLiteral("FX:USD/TRY"), QStringLiteral("frankfurter"), QStringLiteral("USD/TRY"), 1, true, false});
    addMapping({QStringLiteral("FX:USD/TRY"), QStringLiteral("twelvedata"), QStringLiteral("USD/TRY"), 2, true, true});
    addMapping({QStringLiteral("NASDAQ:AAPL"), QStringLiteral("finnhub"), QStringLiteral("AAPL"), 1, true, false});
    addMapping({QStringLiteral("NASDAQ:AAPL"), QStringLiteral("twelvedata"), QStringLiteral("AAPL"), 2, true, true});
    addMapping({QStringLiteral("NYSE:JPM"), QStringLiteral("finnhub"), QStringLiteral("JPM"), 1, true, false});
    addMapping({QStringLiteral("NYSE:JPM"), QStringLiteral("twelvedata"), QStringLiteral("JPM"), 2, true, true});
    addMapping({QStringLiteral("BIST:THYAO"), QStringLiteral("twelvedata"), QStringLiteral("THYAO:BIST"), 1, true, true});
    addMapping({QStringLiteral("XETRA:SAP"), QStringLiteral("twelvedata"), QStringLiteral("SAP:XETR"), 1, true, true});
    addMapping({QStringLiteral("TSE:7203"), QStringLiteral("twelvedata"), QStringLiteral("7203:TSE"), 1, true, true});
    addMapping({QStringLiteral("INDEX:SPX"), QStringLiteral("twelvedata"), QStringLiteral("SPX"), 1, true, true});
    addMapping({QStringLiteral("INDEX:IXIC"), QStringLiteral("twelvedata"), QStringLiteral("IXIC"), 1, true, true});
    addMapping({QStringLiteral("INDEX:DJI"), QStringLiteral("twelvedata"), QStringLiteral("DJI"), 1, true, true});
    addMapping({QStringLiteral("INDEX:GDAXI"), QStringLiteral("twelvedata"), QStringLiteral("GDAXI"), 1, true, true});
    addMapping({QStringLiteral("INDEX:FTSE"), QStringLiteral("twelvedata"), QStringLiteral("FTSE"), 1, true, true});
    addMapping({QStringLiteral("INDEX:N225"), QStringLiteral("twelvedata"), QStringLiteral("N225"), 1, true, true});
    addMapping({QStringLiteral("INDEX:XU100"), QStringLiteral("twelvedata"), QStringLiteral("XU100:BIST"), 1, true, true});
}

void InstrumentCatalog::upsertInstrument(const Instrument &inst)
{
    if (!inst.instrumentId.isEmpty())
        m_instruments.insert(inst.instrumentId, inst);
}

bool InstrumentCatalog::deactivateInstrument(const QString &instrumentId)
{
    auto it = m_instruments.find(instrumentId);
    if (it == m_instruments.end()) return false;
    it->active = false;
    return true;
}

void InstrumentCatalog::addMapping(const ProviderSymbolMapping &mapping)
{
    m_mappings.push_back(mapping);
}

QVector<Instrument> InstrumentCatalog::allInstruments(bool includeInactive) const
{
    QVector<Instrument> out;
    for (const auto &i : m_instruments) {
        if (includeInactive || i.active)
            out.push_back(i);
    }
    return out;
}

QVector<Instrument> InstrumentCatalog::search(const QString &query, const QString &category, const QString &exchange) const
{
    const QString q = query.trimmed().toLower();
    const QString cat = category.trimmed().toLower();
    const QString ex = exchange.trimmed().toLower();
    QVector<Instrument> out;
    for (const auto &i : m_instruments) {
        if (!i.active) continue;
        if (cat != QStringLiteral("all") && !cat.isEmpty() && i.category.toLower() != cat) continue;
        if (ex != QStringLiteral("all") && !ex.isEmpty() && i.exchange.toLower() != ex) continue;
        if (!q.isEmpty()
            && !i.symbol.toLower().contains(q)
            && !i.name.toLower().contains(q)
            && !i.category.toLower().contains(q)
            && !i.exchange.toLower().contains(q)) {
            continue;
        }
        out.push_back(i);
    }
    return out;
}

QVector<ProviderSymbolMapping> InstrumentCatalog::mappingsFor(const QString &instrumentId) const
{
    QVector<ProviderSymbolMapping> out;
    for (const auto &m : m_mappings) {
        if (m.instrumentId == instrumentId)
            out.push_back(m);
    }
    std::sort(out.begin(), out.end(), [](const ProviderSymbolMapping &a, const ProviderSymbolMapping &b) {
        return a.priority < b.priority;
    });
    return out;
}

QString InstrumentCatalog::resolveProviderSymbol(const QString &instrumentId, const QString &providerId) const
{
    for (const auto &m : m_mappings) {
        if (m.instrumentId == instrumentId && m.providerId == providerId)
            return m.providerSymbol;
    }
    return {};
}

ExchangeSessionInfo InstrumentCatalog::evaluateExchangeSession(const QString &exchange, const QDateTime &utcNow)
{
    const QString ex = exchange.trimmed().toUpper();
    if (ex == QStringLiteral("BINANCE") || ex == QStringLiteral("CRYPTO")) {
        return {ex, QStringLiteral("UTC"), QStringLiteral("always_open"), utcNow.toString(QStringLiteral("HH:mm UTC")), true};
    }

    QByteArray tzId;
    QTime openT, closeT, preT, afterT;
    if (ex == QStringLiteral("BIST")) {
        tzId = "Europe/Istanbul";
        preT = QTime(9, 40); openT = QTime(10, 0); closeT = QTime(18, 0); afterT = QTime(18, 10);
    } else if (ex == QStringLiteral("NASDAQ") || ex == QStringLiteral("NYSE")) {
        tzId = "America/New_York";
        preT = QTime(4, 0); openT = QTime(9, 30); closeT = QTime(16, 0); afterT = QTime(20, 0);
    } else if (ex == QStringLiteral("XETRA")) {
        tzId = "Europe/Berlin";
        preT = QTime(8, 0); openT = QTime(9, 0); closeT = QTime(17, 30); afterT = QTime(20, 0);
    } else if (ex == QStringLiteral("TSE")) {
        tzId = "Asia/Tokyo";
        preT = QTime(8, 0); openT = QTime(9, 0); closeT = QTime(15, 0); afterT = QTime(15, 30);
    } else {
        return {ex, QStringLiteral("UTC"), QStringLiteral("unknown"), QStringLiteral("Doğrulanmamış saat"), false};
    }

    const QTimeZone tz(tzId);
    const QDateTime local = utcNow.toTimeZone(tz.isValid() ? tz : QTimeZone::utc());
    const int dow = local.date().dayOfWeek();
    const QString timeStr = local.toString(QStringLiteral("HH:mm")) + QLatin1Char(' ') + QString::fromUtf8(tzId);
    if (dow == 6 || dow == 7) {
        return {ex, QString::fromUtf8(tzId), QStringLiteral("weekend"), timeStr, false};
    }
    const QTime t = local.time();
    if (t >= openT && t < closeT)
        return {ex, QString::fromUtf8(tzId), QStringLiteral("open"), timeStr, true};
    if (t >= preT && t < openT)
        return {ex, QString::fromUtf8(tzId), QStringLiteral("pre_market"), timeStr, false};
    if (t >= closeT && t < afterT)
        return {ex, QString::fromUtf8(tzId), QStringLiteral("after_hours"), timeStr, false};
    return {ex, QString::fromUtf8(tzId), QStringLiteral("closed"), timeStr, false};
}

QVector<EconomicIndicator> InstrumentCatalog::defaultEconomicIndicators()
{
    return {
        {QStringLiteral("TR_POLICY_RATE"), QStringLiteral("TCMB Politika Faizi (Katalog)"), QStringLiteral("TR"), 0.0, QStringLiteral("%"), QStringLiteral("Dönemsel"), QStringLiteral("TCMB"), 86400},
        {QStringLiteral("US_CPI_YOY"), QStringLiteral("ABD TÜFE Yıllık (Katalog)"), QStringLiteral("US"), 0.0, QStringLiteral("%"), QStringLiteral("Aylık"), QStringLiteral("BLS"), 86400},
        {QStringLiteral("EU_ECB_RATE"), QStringLiteral("ECB Politika Faizi (Katalog)"), QStringLiteral("EU"), 0.0, QStringLiteral("%"), QStringLiteral("Dönemsel"), QStringLiteral("ECB"), 86400},
    };
}

} // namespace Zethropol::LiveMarket
