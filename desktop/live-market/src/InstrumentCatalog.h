#pragma once

#include "MarketTypes.h"
#include <QDateTime>
#include <QHash>
#include <QTimeZone>
#include <QVector>

namespace Zethropol::LiveMarket {

struct ExchangeSessionInfo {
    QString exchange;
    QString timeZoneId;
    QString state; // "open", "closed", "pre_market", "after_hours", "weekend", "always_open"
    QString localTimeText;
    bool isOpen = false;
};

class InstrumentCatalog {
public:
    InstrumentCatalog();

    void seedDefaultGlobalCatalog();
    void upsertInstrument(const Instrument &inst);
    bool deactivateInstrument(const QString &instrumentId);
    void addMapping(const ProviderSymbolMapping &mapping);

    QVector<Instrument> allInstruments(bool includeInactive = false) const;
    QVector<Instrument> search(const QString &query, const QString &category = QStringLiteral("all"), const QString &exchange = QStringLiteral("all")) const;
    QVector<ProviderSymbolMapping> mappingsFor(const QString &instrumentId) const;
    QString resolveProviderSymbol(const QString &instrumentId, const QString &providerId) const;

    static ExchangeSessionInfo evaluateExchangeSession(const QString &exchange, const QDateTime &utcNow = QDateTime::currentDateTimeUtc());
    static QVector<EconomicIndicator> defaultEconomicIndicators();

private:
    QHash<QString, Instrument> m_instruments;
    QVector<ProviderSymbolMapping> m_mappings;
};

} // namespace Zethropol::LiveMarket
