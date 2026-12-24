#pragma once

#include "ConverterTypes.h"
#include "CurrencyProvider.h"

#include <QDate>
#include <QTimeZone>

namespace zethropol::converter {

class ConversionEngine {
public:
    explicit ConversionEngine(CurrencyProvider *currencyProvider = nullptr);

    void setCurrencyProvider(CurrencyProvider *provider);
    void setDefaultCurrency(const QString &code);
    void setLocalTimeZone(const QTimeZone &tz);
    void setReferenceDate(const QDate &date); // For deterministic timezone tests

    ConversionResult evaluate(const QString &rawInput) const;

    static QString formatNumber(double value, int maxDecimals = 4);

private:
    bool tryNumberBase(const QString &input, ConversionResult &out) const;
    bool tryScreenResolution(const QString &input, ConversionResult &out) const;
    bool tryTimeZone(const QString &input, ConversionResult &out) const;
    bool tryCurrency(const QString &input, ConversionResult &out) const;
    bool tryDataSize(const QString &input, ConversionResult &out) const;
    bool tryTemperature(const QString &input, ConversionResult &out) const;
    bool tryUnitConversion(const QString &input, ConversionResult &out) const;
    bool tryMath(const QString &input, ConversionResult &out) const;

    CurrencyProvider *m_currency = nullptr;
    QString m_defaultCurrency = QStringLiteral("TRY");
    QTimeZone m_localTz;
    QDate m_referenceDate;
};

} // namespace zethropol::converter
