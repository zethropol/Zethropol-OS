#pragma once

#include <QString>
#include <array>

namespace zethropol::airradar {

struct CodeLabelEntry {
    const char *code;
    const char *label;
};

inline constexpr std::array<CodeLabelEntry, 34> kIcaoAirlinePrefixes = {{
    {"THY", "Turkish Airlines"},
    {"PGT", "Pegasus Airlines"},
    {"SXS", "SunExpress"},
    {"TKJ", "AJet"},
    {"FHY", "Freebird Airlines"},
    {"CAI", "Corendon Airlines"},
    {"MNB", "MNG Airlines"},
    {"RUN", "ACT Airlines"},
    {"DLH", "Lufthansa"},
    {"BAW", "British Airways"},
    {"AFR", "Air France"},
    {"KLM", "KLM Royal Dutch"},
    {"UAE", "Emirates"},
    {"QTR", "Qatar Airways"},
    {"ETD", "Etihad Airways"},
    {"RYR", "Ryanair"},
    {"EZY", "easyJet"},
    {"WZZ", "Wizz Air"},
    {"SAS", "Scandinavian Airlines"},
    {"SWR", "SWISS"},
    {"AUA", "Austrian Airlines"},
    {"AZA", "ITA Airways"},
    {"IBE", "Iberia"},
    {"LOT", "LOT Polish Airlines"},
    {"AEE", "Aegean Airlines"},
    {"TAR", "Tunisair"},
    {"MSR", "EgyptAir"},
    {"SVA", "Saudia"},
    {"UAL", "United Airlines"},
    {"DAL", "Delta Air Lines"},
    {"AAL", "American Airlines"},
    {"FDX", "FedEx Express"},
    {"UPS", "UPS Airlines"},
    {"BCS", "DHL Air"},
}};

inline constexpr std::array<CodeLabelEntry, 19> kIcaoAircraftTypes = {{
    {"A20N", "Airbus A320neo"},
    {"A21N", "Airbus A321neo"},
    {"A319", "Airbus A319"},
    {"A320", "Airbus A320"},
    {"A321", "Airbus A321"},
    {"A332", "Airbus A330-200"},
    {"A333", "Airbus A330-300"},
    {"A359", "Airbus A350-900"},
    {"A388", "Airbus A380-800"},
    {"B738", "Boeing 737-800"},
    {"B38M", "Boeing 737 MAX 8"},
    {"B39M", "Boeing 737 MAX 9"},
    {"B77W", "Boeing 777-300ER"},
    {"B788", "Boeing 787-8 Dreamliner"},
    {"B789", "Boeing 787-9 Dreamliner"},
    {"E190", "Embraer E190"},
    {"E195", "Embraer E195"},
    {"AT76", "ATR 72-600"},
    {"GLF6", "Gulfstream G650"},
}};

inline QString lookupAirlineByCallsign(const QString &callsign)
{
    const QString cs = callsign.trimmed().toUpper();
    if (cs.size() < 3) {
        return {};
    }
    const QString prefix = cs.left(3);
    for (const CodeLabelEntry &e : kIcaoAirlinePrefixes) {
        if (prefix == QLatin1String(e.code)) {
            return QString::fromUtf8(e.label);
        }
    }
    return {};
}

inline QString lookupAircraftTypeName(const QString &typeCode)
{
    const QString code = typeCode.trimmed().toUpper();
    if (code.isEmpty()) {
        return {};
    }
    for (const CodeLabelEntry &e : kIcaoAircraftTypes) {
        if (code == QLatin1String(e.code)) {
            return QString::fromUtf8(e.label);
        }
    }
    return {};
}

} // namespace zethropol::airradar
