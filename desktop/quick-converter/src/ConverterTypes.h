#pragma once

#include <QList>
#include <QString>

namespace zethropol::converter {

enum class ConversionCategory {
    Empty,
    Currency,
    DataSize,
    TimeZone,
    Length,
    Mass,
    Temperature,
    Volume,
    Speed,
    NumberBase,
    Screen,
    Math,
    Error
};

struct ConversionItem {
    QString copyValue;   // Clean value copied to clipboard (e.g. "529.50 TRY")
    QString displayText; // Primary display text (e.g. "529.50 ₺")
    QString tag;         // Short tag/unit label (e.g. "TRY", "SI", "IEC", "HEX")
};

struct ConversionResult {
    bool ok = false;
    ConversionCategory category = ConversionCategory::Empty;
    QString badge;       // Short uppercase category badge (e.g. "DÖVİZ", "VERİ", "SAAT")
    QString sourceLabel; // Provenance hint (e.g. "Yerel", "Kur: 14:30", "Önbellek")
    ConversionItem primary;
    QList<ConversionItem> alternatives;
    QString errorMessage;

    QList<ConversionItem> allItems() const {
        QList<ConversionItem> items;
        if (!primary.displayText.isEmpty()) {
            items.append(primary);
        }
        items.append(alternatives);
        return items;
    }
};

} // namespace zethropol::converter
