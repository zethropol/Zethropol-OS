#pragma once

#include "ISecretStore.h"
#include "MarketTypes.h"
#include <QVector>

namespace Zethropol::LiveMarket {

struct NewsFilter {
    QString country = QStringLiteral("all");
    QString language = QStringLiteral("all");
    QString category = QStringLiteral("all");
    QString importance = QStringLiteral("all");
    QString source = QStringLiteral("all");
};

struct CalendarFilter {
    QString country = QStringLiteral("all");
    QString language = QStringLiteral("all");
    QString category = QStringLiteral("all");
    QString importance = QStringLiteral("all");
};

struct EconomicSourceInfo {
    QString sourceId;
    QString displayName;
    bool requiresApiKey = false;
    int minRefreshIntervalSec = 3600;
    QString licenseAndQuotaNote;
};

class NewsAndCalendarEngine {
public:
    static QString computeDedupKey(const QString &title, const QString &url);
    static QVector<NewsItem> parseRssOrAtom(
        const QByteArray &xmlData,
        const QString &sourceName,
        const QString &language,
        const QString &country,
        const QString &category);
    static QVector<NewsItem> deduplicateAndSort(const QVector<NewsItem> &items);
    static QVector<NewsItem> filterNews(const QVector<NewsItem> &items, const NewsFilter &filter);

    static QVector<EconomicCalendarEvent> filterCalendar(
        const QVector<EconomicCalendarEvent> &events,
        const CalendarFilter &filter);

    static QVector<NewsItem> demoNews();
    static QVector<EconomicCalendarEvent> demoCalendarEvents();

    // Official economic data sources metadata & BYOK check (never 15s polling; min >= 3600s)
    static QVector<EconomicSourceInfo> officialEconomicSources();
    static bool isEconomicSourceConfigured(const QString &sourceId, const ISecretStore *secrets);

    // Parses ECB Data Portal SDMX CSV (e.g. FM.B.U2.EUR.4F.KR.MRR_FR.LEV).
    // Strictly rejects future-dated observations (TIME_PERIOD > todayUtc) and non-finite values;
    // returns the latest valid observation <= todayUtc without fabricating or shifting dates.
    static bool parseEcbSdmxCsv(
        const QByteArray &csvData,
        const QDate &todayUtc,
        EconomicIndicator *outIndicator,
        QString *errorOut = nullptr);

    // Stage 8.0: Live official Economic Calendar RSS/Atom parser (ECB Statistical Press, Federal Reserve, US BEA).
    // Produces isDemo=false events, deduplicated by title+url; never fabricates previous/forecast/actual values.
    static QVector<EconomicCalendarEvent> parseOfficialCalendarRss(
        const QByteArray &xmlData,
        const QString &sourceName,
        const QString &country,
        const QString &language,
        const QString &category,
        const QString &importance,
        const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

    // Stage 8.1: Official RFC 5545 iCalendar (.ics) economic calendar parser (e.g. BLS / central bank schedules).
    // Handles TZID & DST via QTimeZone, strictly separates scheduled_event from press releases, never fabricates values.
    static QVector<EconomicCalendarEvent> parseOfficialCalendarIcs(
        const QByteArray &icsData,
        const QString &sourceName,
        const QString &country,
        const QString &language,
        const QString &importance,
        const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

    // Cross-source deduplication & chronological sorting for economic calendar events.
    static QVector<EconomicCalendarEvent> deduplicateCalendarEvents(
        const QVector<EconomicCalendarEvent> &events);

    // Stage 8.2: Official FRED Release Dates JSON calendar parser (BYOK: https://api.stlouisfed.org/fred/releases/dates).
    // Strictly separates future scheduled_event from past official_release; never fabricates previous/forecast/actual.
    static QVector<EconomicCalendarEvent> parseFredReleaseDatesJson(
        const QByteArray &jsonData,
        const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(),
        QString *errorOut = nullptr);

    // Keyless weekly economic calendar JSON parser (https://nfs.faireconomy.media/ff_calendar_thisweek.json).
    static QVector<EconomicCalendarEvent> parseFairEconomyCalendarJson(
        const QByteArray &jsonData,
        const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(),
        QString *errorOut = nullptr);

    // Official periodic agricultural statistics metadata (FAOSTAT, EU Agri-food Data Portal — never live futures).
    static QVector<EconomicSourceInfo> officialAgricultureSources();

    // Stage 8.0: Official FRED JSON observations parser (BYOK). Rejects "." / non-finite / future-dated observations.
    static bool parseFredObservationsJson(
        const QByteArray &jsonData,
        const QString &seriesId,
        const QString &name,
        const QString &country,
        const QString &unit,
        const QDate &todayUtc,
        EconomicIndicator *outIndicator,
        QString *errorOut = nullptr);

    // Stage 8.0: Official TCMB EVDS JSON parser (BYOK). Rejects null/non-finite/future-dated observations.
    static bool parseTcmbEvdsJson(
        const QByteArray &jsonData,
        const QString &seriesCode,
        const QString &name,
        const QString &unit,
        const QDate &todayUtc,
        EconomicIndicator *outIndicator,
        QString *errorOut = nullptr);

    // Stage 8.0: Official EIA Energy Statistical Series JSON parser (BYOK: WTI, Brent, Natural Gas).
    // Explicitly classified as daily/periodic official statistics (refreshIntervalSec >= 86400), never live futures.
    static bool parseEiaSpotSeriesJson(
        const QByteArray &jsonData,
        const QString &seriesId,
        const QString &name,
        const QString &unit,
        const QDate &todayUtc,
        EconomicIndicator *outIndicator,
        QString *errorOut = nullptr);

    // Keyless official World Bank Open Data v2 JSON parser (TR/US Inflation, Unemployment, GDP Growth).
    static bool parseWorldBankJson(
        const QByteArray &jsonData,
        const QString &indicatorId,
        const QString &name,
        const QString &country,
        const QString &unit,
        EconomicIndicator *outIndicator,
        QString *errorOut = nullptr);
};

} // namespace Zethropol::LiveMarket
