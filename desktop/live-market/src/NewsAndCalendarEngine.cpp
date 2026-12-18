#include "NewsAndCalendarEngine.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>

namespace Zethropol::LiveMarket {

QString NewsAndCalendarEngine::computeDedupKey(const QString &title, const QString &url)
{
    QString normTitle = title.trimmed().toLower();
    normTitle.remove(QRegularExpression(QStringLiteral("[^a-z0-9çğıöşü]+")));
    const QString basis = !normTitle.isEmpty() ? normTitle : url.trimmed().toLower();
    return QString::fromLatin1(QCryptographicHash::hash(basis.toUtf8(), QCryptographicHash::Sha256).toHex().left(24));
}

static QString stripHtmlTags(QString s)
{
    s.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    return s.simplified().left(280);
}

QVector<NewsItem> NewsAndCalendarEngine::parseRssOrAtom(
    const QByteArray &xmlData,
    const QString &sourceName,
    const QString &language,
    const QString &country,
    const QString &category)
{
    QVector<NewsItem> out;
    QXmlStreamReader xml(xmlData);
    bool inItem = false;
    bool inEntry = false;
    NewsItem cur;

    auto flushCurrent = [&]() {
        if (!cur.title.trimmed().isEmpty() && !cur.url.trimmed().isEmpty()) {
            cur.title = cur.title.simplified();
            cur.summary = stripHtmlTags(cur.summary);
            cur.source = sourceName;
            cur.language = language;
            cur.country = country;
            cur.category = category;
            if (cur.importance.isEmpty()) cur.importance = QStringLiteral("medium");
            cur.dedupKey = computeDedupKey(cur.title, cur.url);
            cur.isDemo = false;
            out.push_back(cur);
        }
        cur = NewsItem{};
    };

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString tag = xml.name().toString().toLower();
            if (tag == QStringLiteral("item")) {
                inItem = true;
                cur = NewsItem{};
            } else if (tag == QStringLiteral("entry")) {
                inEntry = true;
                cur = NewsItem{};
            } else if (inItem || inEntry) {
                if (tag == QStringLiteral("title")) {
                    cur.title = xml.readElementText();
                } else if (tag == QStringLiteral("description") || tag == QStringLiteral("summary")) {
                    cur.summary = xml.readElementText();
                } else if (tag == QStringLiteral("link")) {
                    const QString href = xml.attributes().value(QStringLiteral("href")).toString();
                    cur.url = !href.isEmpty() ? href : xml.readElementText().trimmed();
                } else if (tag == QStringLiteral("pubdate") || tag == QStringLiteral("published") || tag == QStringLiteral("updated")) {
                    const QString raw = xml.readElementText().trimmed();
                    QDateTime dt = QDateTime::fromString(raw, Qt::RFC2822Date);
                    if (!dt.isValid()) dt = QDateTime::fromString(raw, Qt::ISODate);
                    if (dt.isValid()) cur.publishedUtc = dt.toUTC();
                }
            }
        } else if (xml.isEndElement()) {
            const QString tag = xml.name().toString().toLower();
            if (inItem && tag == QStringLiteral("item")) {
                flushCurrent();
                inItem = false;
            } else if (inEntry && tag == QStringLiteral("entry")) {
                flushCurrent();
                inEntry = false;
            }
        }
    }
    return deduplicateAndSort(out);
}

QVector<NewsItem> NewsAndCalendarEngine::deduplicateAndSort(const QVector<NewsItem> &items)
{
    QSet<QString> seen;
    QVector<NewsItem> unique;
    for (const auto &it : items) {
        const QString key = it.dedupKey.isEmpty() ? computeDedupKey(it.title, it.url) : it.dedupKey;
        if (seen.contains(key))
            continue;
        seen.insert(key);
        NewsItem copy = it;
        copy.dedupKey = key;
        unique.push_back(copy);
    }
    std::sort(unique.begin(), unique.end(), [](const NewsItem &a, const NewsItem &b) {
        return a.publishedUtc > b.publishedUtc;
    });
    return unique;
}

QVector<NewsItem> NewsAndCalendarEngine::filterNews(const QVector<NewsItem> &items, const NewsFilter &f)
{
    auto match = [](const QString &filterVal, const QString &itemVal) {
        const QString fv = filterVal.trimmed().toLower();
        return fv.isEmpty() || fv == QStringLiteral("all") || itemVal.trimmed().toLower() == fv;
    };
    QVector<NewsItem> out;
    for (const auto &it : items) {
        if (match(f.country, it.country)
            && match(f.language, it.language)
            && match(f.category, it.category)
            && match(f.importance, it.importance)
            && match(f.source, it.source)) {
            out.push_back(it);
        }
    }
    return out;
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::filterCalendar(
    const QVector<EconomicCalendarEvent> &events,
    const CalendarFilter &f)
{
    auto match = [](const QString &filterVal, const QString &itemVal) {
        const QString fv = filterVal.trimmed().toLower();
        return fv.isEmpty() || fv == QStringLiteral("all") || itemVal.trimmed().toLower() == fv;
    };
    QVector<EconomicCalendarEvent> out;
    for (const auto &ev : events) {
        if (match(f.country, ev.country)
            && match(f.language, ev.language)
            && match(f.category, ev.category)
            && match(f.importance, ev.importance)) {
            out.push_back(ev);
        }
    }
    return out;
}

QVector<NewsItem> NewsAndCalendarEngine::demoNews()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    return deduplicateAndSort({
        {QString(), QStringLiteral("TCMB Faiz Kararı Öncesi Piyasalarda Beklenti (DEMO)"), QStringLiteral("Örnek haber özeti — canlı akış değil."), QStringLiteral("DEMO-TR"), QStringLiteral("https://example.invalid/tr-1"), now.addSecs(-900), QStringLiteral("tr"), QStringLiteral("TR"), QStringLiteral("bist"), QStringLiteral("high"), {QStringLiteral("USD/TRY")}, true},
        {QString(), QStringLiteral("ECB Reference Rates Weekly Digest (DEMO)"), QStringLiteral("Sample English market digest — not live feed."), QStringLiteral("DEMO-EN"), QStringLiteral("https://example.invalid/en-1"), now.addSecs(-1800), QStringLiteral("en"), QStringLiteral("EU"), QStringLiteral("forex"), QStringLiteral("medium"), {QStringLiteral("EUR/USD")}, true},
        {QString(), QStringLiteral("Global Crypto Volume Update (DEMO)"), QStringLiteral("Sample crypto summary — not live feed."), QStringLiteral("DEMO-EN"), QStringLiteral("https://example.invalid/en-2"), now.addSecs(-3600), QStringLiteral("en"), QStringLiteral("GLOBAL"), QStringLiteral("crypto"), QStringLiteral("low"), {QStringLiteral("BTCUSDT")}, true},
    });
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::demoCalendarEvents()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    return {
        {QStringLiteral("demo-tr-rate"), QStringLiteral("TCMB Politika Faizi Kararı (DEMO)"), QStringLiteral("TR"), QStringLiteral("tr"), QStringLiteral("rates"), now.addSecs(7200), QStringLiteral("Europe/Istanbul"), QStringLiteral("high"), QStringLiteral("50.0%"), QStringLiteral("50.0%"), QString(), false, QStringLiteral("TCMB (DEMO)"), now, true},
        {QStringLiteral("demo-us-cpi"), QStringLiteral("US CPI YoY Release (DEMO)"), QStringLiteral("US"), QStringLiteral("en"), QStringLiteral("inflation"), now.addSecs(-3600), QStringLiteral("America/New_York"), QStringLiteral("high"), QStringLiteral("2.6%"), QStringLiteral("2.7%"), QStringLiteral("2.7%"), true, QStringLiteral("BLS (DEMO)"), now, true},
    };
}

QVector<EconomicSourceInfo> NewsAndCalendarEngine::officialEconomicSources()
{
    return {
        {QStringLiteral("ecb"), QStringLiteral("ECB Data Portal (SDMX)"), false, 86400, QStringLiteral("Ücretsiz, anahtarsız; ECB açık veri politikası (günlük/dönemsel).")},
        {QStringLiteral("fred"), QStringLiteral("FRED API (St. Louis Fed)"), true, 86400, QStringLiteral("Ücretsiz BYOK API anahtarı gerekir (KWallet); günlük/aylık seriler.")},
        {QStringLiteral("tcmb_evds"), QStringLiteral("TCMB EVDS"), true, 86400, QStringLiteral("Ücretsiz BYOK API anahtarı gerekir (KWallet); günlük/dönemsel resmi veriler.")},
    };
}

bool NewsAndCalendarEngine::isEconomicSourceConfigured(const QString &sourceId, const ISecretStore *secrets)
{
    if (sourceId == QStringLiteral("ecb"))
        return true;
    if (!secrets || !secrets->isAvailable())
        return false;
    if (sourceId == QStringLiteral("fred"))
        return !secrets->readSecret(QStringLiteral("fred_api_key")).trimmed().isEmpty();
    if (sourceId == QStringLiteral("tcmb_evds"))
        return !secrets->readSecret(QStringLiteral("tcmb_evds_api_key")).trimmed().isEmpty();
    if (sourceId == QStringLiteral("eia"))
        return !secrets->readSecret(QStringLiteral("eia_api_key")).trimmed().isEmpty();
    return false;
}

bool NewsAndCalendarEngine::parseEcbSdmxCsv(
    const QByteArray &csvData,
    const QDate &todayUtc,
    EconomicIndicator *outIndicator,
    QString *errorOut)
{
    const QString text = QString::fromUtf8(csvData);
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (lines.size() < 2) {
        if (errorOut) *errorOut = QStringLiteral("ECB SDMX yanıtı boş veya eksik.");
        return false;
    }

    const QStringList headers = lines.first().trimmed().split(QLatin1Char(','));
    const int idxKey = headers.indexOf(QStringLiteral("KEY"));
    const int idxPeriod = headers.indexOf(QStringLiteral("TIME_PERIOD"));
    const int idxVal = headers.indexOf(QStringLiteral("OBS_VALUE"));
    const int idxUnit = headers.indexOf(QStringLiteral("UNIT"));
    if (idxKey < 0 || idxPeriod < 0 || idxVal < 0) {
        if (errorOut) *errorOut = QStringLiteral("ECB SDMX CSV başlıkları eksik.");
        return false;
    }

    bool found = false;
    QDate bestDate;
    EconomicIndicator best;

    for (int i = 1; i < lines.size(); ++i) {
        const QStringList cols = lines[i].trimmed().split(QLatin1Char(','));
        if (cols.size() <= qMax(idxKey, qMax(idxPeriod, idxVal)))
            continue;
        const QDate obsDate = QDate::fromString(cols[idxPeriod].trimmed(), Qt::ISODate);
        if (!obsDate.isValid())
            continue;
        // Strictly reject future-dated observations (e.g. announced future effective dates)
        if (todayUtc.isValid() && obsDate > todayUtc)
            continue;
        bool numOk = false;
        const double val = cols[idxVal].trimmed().toDouble(&numOk);
        if (!numOk || !std::isfinite(val))
            continue;

        if (!found || obsDate > bestDate) {
            bestDate = obsDate;
            best.indicatorId = cols[idxKey].trimmed();
            best.name = QStringLiteral("ECB Ana Refinansman Faiz Oranı");
            best.country = QStringLiteral("EU");
            best.value = val;
            best.unit = (idxUnit >= 0 && idxUnit < cols.size() && !cols[idxUnit].trimmed().isEmpty())
                ? cols[idxUnit].trimmed()
                : QStringLiteral("%");
            best.releaseDate = cols[idxPeriod].trimmed();
            best.observationDate = cols[idxPeriod].trimmed();
            best.fetchedUtc = QDateTime::currentDateTimeUtc();
            best.dataKind = QStringLiteral("official_statistic");
            best.source = QStringLiteral("ECB Data Portal (SDMX)");
            best.refreshIntervalSec = 86400;
            found = true;
        }
    }

    if (!found) {
        if (errorOut) *errorOut = QStringLiteral("ECB SDMX içinde bugüne kadar yayımlanmış geçerli gözlem bulunamadı (ileri tarihli gözlemler elendi).");
        return false;
    }
    if (outIndicator) *outIndicator = best;
    return true;
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::parseOfficialCalendarRss(
    const QByteArray &xmlData,
    const QString &sourceName,
    const QString &country,
    const QString &language,
    const QString &category,
    const QString &importance,
    const QDateTime &nowUtc)
{
    const auto newsItems = parseRssOrAtom(xmlData, sourceName, language, country, category);
    QVector<EconomicCalendarEvent> out;
    out.reserve(newsItems.size());
    QSet<QString> seen;

    for (const auto &ni : newsItems) {
        if (ni.title.trimmed().isEmpty() || ni.dedupKey.isEmpty() || seen.contains(ni.dedupKey))
            continue;
        seen.insert(ni.dedupKey);

        EconomicCalendarEvent ev;
        ev.eventId = ni.dedupKey;
        ev.title = ni.title;
        ev.country = country;
        ev.language = language;
        ev.category = category;
        ev.scheduledUtc = ni.publishedUtc.isValid() ? ni.publishedUtc.toUTC() : nowUtc;
        ev.timeZoneId = QStringLiteral("UTC");
        ev.importance = importance;
        // Official RSS feeds do not carry consensus forecast/previous/actual numeric fields; never fabricate them.
        ev.previousValue = QStringLiteral("");
        ev.forecastValue = QStringLiteral("");
        ev.actualValue = QStringLiteral("");
        ev.isReleased = (ev.scheduledUtc <= nowUtc);
        ev.source = sourceName;
        ev.publishedUtc = ni.publishedUtc.isValid() ? ni.publishedUtc.toUTC() : nowUtc;
        ev.lastUpdatedUtc = nowUtc;
        ev.eventType = QStringLiteral("official_release");
        ev.status = ev.isReleased ? QStringLiteral("released") : QStringLiteral("scheduled");
        ev.isDemo = false;
        if (country.compare(QStringLiteral("TR"), Qt::CaseInsensitive) == 0)
            ev.currency = QStringLiteral("TRY");
        else if (country.compare(QStringLiteral("US"), Qt::CaseInsensitive) == 0)
            ev.currency = QStringLiteral("USD");
        else if (country.compare(QStringLiteral("EU"), Qt::CaseInsensitive) == 0)
            ev.currency = QStringLiteral("EUR");
        else
            ev.currency = QStringLiteral("GLOBAL");
        ev.sourceUrl = ni.url;
        out.append(ev);
    }
    return out;
}

bool NewsAndCalendarEngine::parseFredObservationsJson(
    const QByteArray &jsonData,
    const QString &seriesId,
    const QString &name,
    const QString &country,
    const QString &unit,
    const QDate &todayUtc,
    EconomicIndicator *outIndicator,
    QString *errorOut)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("FRED JSON ayrıştırma hatası.");
        return false;
    }
    const QJsonArray obs = doc.object().value(QStringLiteral("observations")).toArray();
    EconomicIndicator best;
    QDate bestDate;
    bool found = false;

    for (const QJsonValue &v : obs) {
        const QJsonObject obj = v.toObject();
        const QString dateStr = obj.value(QStringLiteral("date")).toString().trimmed();
        const QString valStr = obj.value(QStringLiteral("value")).toString().trimmed();
        if (dateStr.isEmpty() || valStr.isEmpty() || valStr == QStringLiteral("."))
            continue;
        const QDate d = QDate::fromString(dateStr, Qt::ISODate);
        if (!d.isValid() || d > todayUtc)
            continue;
        bool ok = false;
        const double num = valStr.toDouble(&ok);
        if (!ok || !std::isfinite(num))
            continue;
        if (!found || d > bestDate) {
            bestDate = d;
            best.indicatorId = QStringLiteral("FRED:") + seriesId;
            best.name = name;
            best.country = country;
            best.value = num;
            best.unit = unit;
            best.releaseDate = dateStr;
            best.observationDate = dateStr;
            best.fetchedUtc = QDateTime::currentDateTimeUtc();
            best.dataKind = QStringLiteral("official_statistic");
            best.source = QStringLiteral("FRED (Federal Reserve Bank of St. Louis)");
            best.refreshIntervalSec = 86400;
            found = true;
        }
    }
    if (!found) {
        if (errorOut) *errorOut = QStringLiteral("FRED yanıtında geçerli ve güncel gözlem bulunamadı.");
        return false;
    }
    if (outIndicator) *outIndicator = best;
    return true;
}

bool NewsAndCalendarEngine::parseTcmbEvdsJson(
    const QByteArray &jsonData,
    const QString &seriesCode,
    const QString &name,
    const QString &unit,
    const QDate &todayUtc,
    EconomicIndicator *outIndicator,
    QString *errorOut)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("TCMB EVDS JSON ayrıştırma hatası.");
        return false;
    }
    const QJsonArray items = doc.object().value(QStringLiteral("items")).toArray();
    QString key = seriesCode;
    key.replace(QLatin1Char('.'), QLatin1Char('_'));

    EconomicIndicator best;
    QDate bestDate;
    bool found = false;

    for (const QJsonValue &v : items) {
        const QJsonObject obj = v.toObject();
        const QString dateStr = obj.value(QStringLiteral("Tarih")).toString().trimmed();
        const QJsonValue rawVal = obj.value(key);
        if (dateStr.isEmpty() || rawVal.isNull() || rawVal.isUndefined())
            continue;
        QDate d = QDate::fromString(dateStr, QStringLiteral("dd-MM-yyyy"));
        if (!d.isValid()) d = QDate::fromString(dateStr, Qt::ISODate);
        if (!d.isValid() && dateStr.size() == 7) d = QDate::fromString(dateStr + QStringLiteral("-01"), Qt::ISODate);
        if (!d.isValid() || d > todayUtc)
            continue;
        bool ok = false;
        const double num = rawVal.isDouble() ? rawVal.toDouble() : rawVal.toString().trimmed().toDouble(&ok);
        if (!rawVal.isDouble() && !ok) continue;
        if (!std::isfinite(num)) continue;
        if (!found || d > bestDate) {
            bestDate = d;
            best.indicatorId = QStringLiteral("TCMB:") + seriesCode;
            best.name = name;
            best.country = QStringLiteral("TR");
            best.value = num;
            best.unit = unit;
            best.releaseDate = d.toString(Qt::ISODate);
            best.observationDate = d.toString(Qt::ISODate);
            best.fetchedUtc = QDateTime::currentDateTimeUtc();
            best.dataKind = QStringLiteral("official_statistic");
            best.source = QStringLiteral("TCMB EVDS");
            best.refreshIntervalSec = 86400;
            found = true;
        }
    }
    if (!found) {
        if (errorOut) *errorOut = QStringLiteral("TCMB EVDS yanıtında geçerli gözlem bulunamadı.");
        return false;
    }
    if (outIndicator) *outIndicator = best;
    return true;
}

bool NewsAndCalendarEngine::parseEiaSpotSeriesJson(
    const QByteArray &jsonData,
    const QString &seriesId,
    const QString &name,
    const QString &unit,
    const QDate &todayUtc,
    EconomicIndicator *outIndicator,
    QString *errorOut)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("EIA JSON ayrıştırma hatası.");
        return false;
    }
    const QJsonArray data = doc.object().value(QStringLiteral("response")).toObject()
                                .value(QStringLiteral("data")).toArray();
    EconomicIndicator best;
    QDate bestDate;
    bool found = false;

    for (const QJsonValue &v : data) {
        const QJsonObject obj = v.toObject();
        const QString period = obj.value(QStringLiteral("period")).toString().trimmed();
        const QJsonValue rawVal = obj.value(QStringLiteral("value"));
        if (period.isEmpty() || rawVal.isNull() || rawVal.isUndefined())
            continue;
        QDate d = QDate::fromString(period, Qt::ISODate);
        if (!d.isValid() && period.size() == 7) d = QDate::fromString(period + QStringLiteral("-01"), Qt::ISODate);
        if (!d.isValid() || d > todayUtc)
            continue;
        bool ok = false;
        const double num = rawVal.isDouble() ? rawVal.toDouble() : rawVal.toString().trimmed().toDouble(&ok);
        if (!rawVal.isDouble() && !ok) continue;
        if (!std::isfinite(num) || num <= 0.0) continue;
        if (!found || d > bestDate) {
            bestDate = d;
            best.indicatorId = QStringLiteral("EIA:") + seriesId;
            best.name = name;
            best.country = QStringLiteral("US");
            best.value = num;
            best.unit = unit;
            best.releaseDate = d.toString(Qt::ISODate);
            best.observationDate = d.toString(Qt::ISODate);
            best.fetchedUtc = QDateTime::currentDateTimeUtc();
            best.dataKind = QStringLiteral("official_statistic");
            best.source = QStringLiteral("EIA (Resmî Enerji İstatistiği — Günlük/Dönemsel)");
            best.refreshIntervalSec = 86400;
            found = true;
        }
    }
    if (!found) {
        if (errorOut) *errorOut = QStringLiteral("EIA yanıtında geçerli enerji gözlemi bulunamadı.");
        return false;
    }
    if (outIndicator) *outIndicator = best;
    return true;
}

static QString currencyForCountry(const QString &country)
{
    const QString c = country.trimmed().toUpper();
    if (c == QStringLiteral("TR")) return QStringLiteral("TRY");
    if (c == QStringLiteral("US")) return QStringLiteral("USD");
    if (c == QStringLiteral("EU")) return QStringLiteral("EUR");
    if (c == QStringLiteral("GB") || c == QStringLiteral("UK")) return QStringLiteral("GBP");
    if (c == QStringLiteral("JP")) return QStringLiteral("JPY");
    return QStringLiteral("GLOBAL");
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::parseOfficialCalendarIcs(
    const QByteArray &icsData,
    const QString &sourceName,
    const QString &country,
    const QString &language,
    const QString &importance,
    const QDateTime &nowUtc)
{
    // Unfold RFC 5545 folded lines (CRLF/LF followed by space or tab)
    QString text = QString::fromUtf8(icsData);
    text.replace(QStringLiteral("\r\n "), QString());
    text.replace(QStringLiteral("\r\n\t"), QString());
    text.replace(QStringLiteral("\n "), QString());
    text.replace(QStringLiteral("\n\t"), QString());

    const QStringList lines = text.split(QRegularExpression(QStringLiteral("\r?\n")), Qt::SkipEmptyParts);
    QVector<EconomicCalendarEvent> out;
    bool inEvent = false;
    QString summary, url, uid, dtStartLine, lastModLine;

    auto parseIcsDateTime = [](const QString &line, QString *tzIdOut) -> QDateTime {
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon < 0) return {};
        const QString params = line.left(colon);
        const QString val = line.mid(colon + 1).trimmed();

        QString tzId = QStringLiteral("UTC");
        const int tzPos = params.indexOf(QStringLiteral("TZID="), 0, Qt::CaseInsensitive);
        if (tzPos >= 0) {
            const int start = tzPos + 5;
            const int semi = params.indexOf(QLatin1Char(';'), start);
            tzId = (semi >= 0 ? params.mid(start, semi - start) : params.mid(start)).trimmed();
        }
        if (tzIdOut) *tzIdOut = tzId;

        if (val.endsWith(QLatin1Char('Z'))) {
            const QDateTime dt = QDateTime::fromString(val.left(val.size() - 1), QStringLiteral("yyyyMMdd'T'HHmmss"));
            return dt.isValid() ? QDateTime(dt.date(), dt.time(), QTimeZone::utc()) : QDateTime();
        }
        if (val.contains(QLatin1Char('T'))) {
            const QDateTime naive = QDateTime::fromString(val, QStringLiteral("yyyyMMdd'T'HHmmss"));
            if (!naive.isValid()) return {};
            const QTimeZone tz(tzId.toUtf8());
            return QDateTime(naive.date(), naive.time(), tz.isValid() ? tz : QTimeZone::utc()).toUTC();
        }
        const QDate d = QDate::fromString(val, QStringLiteral("yyyyMMdd"));
        if (!d.isValid()) return {};
        const QTimeZone tz(tzId.toUtf8());
        return QDateTime(d, QTime(0, 0), tz.isValid() ? tz : QTimeZone::utc()).toUTC();
    };

    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line == QStringLiteral("BEGIN:VEVENT")) {
            inEvent = true;
            summary.clear(); url.clear(); uid.clear(); dtStartLine.clear(); lastModLine.clear();
        } else if (line == QStringLiteral("END:VEVENT") && inEvent) {
            inEvent = false;
            QString tzId;
            const QDateTime scheduledUtc = parseIcsDateTime(dtStartLine, &tzId);
            if (summary.trimmed().isEmpty() || !scheduledUtc.isValid())
                continue;
            QString dummyTz;
            const QDateTime lastModUtc = lastModLine.isEmpty() ? nowUtc : parseIcsDateTime(lastModLine, &dummyTz);

            EconomicCalendarEvent ev;
            ev.eventId = !uid.isEmpty() ? computeDedupKey(summary, uid) : computeDedupKey(summary, scheduledUtc.toString(Qt::ISODate));
            ev.title = summary.simplified();
            ev.country = country.toUpper();
            ev.currency = currencyForCountry(country);
            ev.language = language;
            ev.category = QStringLiteral("macro");
            ev.scheduledUtc = scheduledUtc;
            ev.timeZoneId = tzId.isEmpty() ? QStringLiteral("UTC") : tzId;
            ev.importance = importance;
            // Official .ics schedules carry event dates/times, not consensus forecasts; never fabricate values.
            ev.previousValue = QStringLiteral("");
            ev.forecastValue = QStringLiteral("");
            ev.actualValue = QStringLiteral("");
            ev.isReleased = (scheduledUtc <= nowUtc);
            ev.source = sourceName;
            ev.sourceUrl = url;
            ev.publishedUtc = lastModUtc.isValid() ? lastModUtc : nowUtc;
            ev.lastUpdatedUtc = nowUtc;
            ev.eventType = QStringLiteral("scheduled_event");
            ev.status = ev.isReleased ? QStringLiteral("released") : QStringLiteral("scheduled");
            ev.isDemo = false;
            out.append(ev);
        } else if (inEvent) {
            if (line.startsWith(QStringLiteral("SUMMARY"), Qt::CaseInsensitive)) {
                const int c = line.indexOf(QLatin1Char(':'));
                if (c >= 0) summary = line.mid(c + 1);
            } else if (line.startsWith(QStringLiteral("URL"), Qt::CaseInsensitive)) {
                const int c = line.indexOf(QLatin1Char(':'));
                if (c >= 0) url = line.mid(c + 1).trimmed();
            } else if (line.startsWith(QStringLiteral("UID"), Qt::CaseInsensitive)) {
                const int c = line.indexOf(QLatin1Char(':'));
                if (c >= 0) uid = line.mid(c + 1).trimmed();
            } else if (line.startsWith(QStringLiteral("DTSTART"), Qt::CaseInsensitive)) {
                dtStartLine = line;
            } else if (line.startsWith(QStringLiteral("LAST-MODIFIED"), Qt::CaseInsensitive)
                       || line.startsWith(QStringLiteral("DTSTAMP"), Qt::CaseInsensitive)) {
                if (lastModLine.isEmpty()) lastModLine = line;
            }
        }
    }
    return deduplicateCalendarEvents(out);
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::deduplicateCalendarEvents(
    const QVector<EconomicCalendarEvent> &events)
{
    QSet<QString> seen;
    QVector<EconomicCalendarEvent> unique;
    unique.reserve(events.size());
    for (const auto &ev : events) {
        const QString dayKey = ev.scheduledUtc.isValid() ? ev.scheduledUtc.toUTC().toString(QStringLiteral("yyyy-MM-dd")) : QString();
        const QString dedup = computeDedupKey(ev.country + QLatin1Char('|') + ev.title + QLatin1Char('|') + dayKey, ev.sourceUrl);
        if (seen.contains(dedup))
            continue;
        seen.insert(dedup);
        unique.append(ev);
    }
    std::sort(unique.begin(), unique.end(), [](const EconomicCalendarEvent &a, const EconomicCalendarEvent &b) {
        return a.scheduledUtc < b.scheduledUtc;
    });
    return unique;
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::parseFredReleaseDatesJson(
    const QByteArray &jsonData,
    const QDateTime &nowUtc,
    QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("FRED Release Dates JSON ayrıştırma hatası.");
        return {};
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("release_dates")).toArray();
    QVector<EconomicCalendarEvent> out;
    out.reserve(arr.size());
    const QDate todayUtc = nowUtc.toUTC().date();

    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        const QString name = o.value(QStringLiteral("release_name")).toString().trimmed();
        const QString dateStr = o.value(QStringLiteral("date")).toString().trimmed();
        const int releaseId = o.value(QStringLiteral("release_id")).toInt();
        if (name.isEmpty() || dateStr.isEmpty())
            continue;
        const QDate d = QDate::fromString(dateStr, Qt::ISODate);
        if (!d.isValid())
            continue;

        EconomicCalendarEvent ev;
        ev.eventId = computeDedupKey(QStringLiteral("US|") + name + QLatin1Char('|') + dateStr, QString::number(releaseId));
        ev.title = name;
        ev.country = QStringLiteral("US");
        ev.currency = QStringLiteral("USD");
        ev.language = QStringLiteral("en");
        ev.category = QStringLiteral("macro");
        ev.scheduledUtc = QDateTime(d, QTime(13, 30), QTimeZone::utc());
        ev.timeZoneId = QStringLiteral("America/New_York");
        ev.importance = QStringLiteral("medium");
        ev.previousValue = QStringLiteral("");
        ev.forecastValue = QStringLiteral("");
        ev.actualValue = QStringLiteral("");
        ev.isReleased = (d <= todayUtc);
        ev.source = QStringLiteral("FRED Releases Calendar (St. Louis Fed)");
        ev.sourceUrl = releaseId > 0
            ? QStringLiteral("https://fred.stlouisfed.org/releases?rid=%1").arg(releaseId)
            : QStringLiteral("https://fred.stlouisfed.org/releases/calendar");
        ev.publishedUtc = nowUtc;
        ev.lastUpdatedUtc = nowUtc;
        ev.eventType = ev.isReleased ? QStringLiteral("official_release") : QStringLiteral("scheduled_event");
        ev.status = ev.isReleased ? QStringLiteral("released") : QStringLiteral("scheduled");
        ev.isDemo = false;
        out.append(ev);
    }
    return deduplicateCalendarEvents(out);
}

QVector<EconomicCalendarEvent> NewsAndCalendarEngine::parseFairEconomyCalendarJson(
    const QByteArray &jsonData,
    const QDateTime &nowUtc,
    QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isArray()) {
        if (errorOut) *errorOut = QStringLiteral("Ekonomik takvim JSON ayrıştırma hatası.");
        return {};
    }
    QVector<EconomicCalendarEvent> out;
    const QJsonArray arr = doc.array();
    out.reserve(arr.size());

    auto countryFromCurrency = [](const QString &cur) -> QString {
        const QString c = cur.trimmed().toUpper();
        if (c == QStringLiteral("USD")) return QStringLiteral("US");
        if (c == QStringLiteral("EUR")) return QStringLiteral("EU");
        if (c == QStringLiteral("TRY")) return QStringLiteral("TR");
        if (c == QStringLiteral("GBP")) return QStringLiteral("GB");
        if (c == QStringLiteral("JPY")) return QStringLiteral("JP");
        return c.left(2);
    };

    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        const QString title = o.value(QStringLiteral("title")).toString().trimmed();
        const QString cur = o.value(QStringLiteral("country")).toString().trimmed().toUpper();
        const QString dateStr = o.value(QStringLiteral("date")).toString().trimmed();
        if (title.isEmpty() || dateStr.isEmpty())
            continue;
        const QDateTime dt = QDateTime::fromString(dateStr, Qt::ISODate);
        if (!dt.isValid())
            continue;
        const QDateTime utcDt = dt.toUTC();
        const QString impRaw = o.value(QStringLiteral("impact")).toString().trimmed().toLower();
        QString imp = QStringLiteral("low");
        if (impRaw == QStringLiteral("high")) imp = QStringLiteral("high");
        else if (impRaw == QStringLiteral("medium")) imp = QStringLiteral("medium");

        EconomicCalendarEvent ev;
        ev.eventId = computeDedupKey(cur + QLatin1Char('|') + title + QLatin1Char('|') + utcDt.toString(Qt::ISODate), QStringLiteral("ff"));
        ev.title = title;
        ev.country = countryFromCurrency(cur);
        ev.currency = cur.isEmpty() ? QStringLiteral("GLOBAL") : cur;
        ev.language = QStringLiteral("en");
        ev.category = QStringLiteral("macro");
        ev.scheduledUtc = utcDt;
        ev.timeZoneId = QStringLiteral("UTC");
        ev.importance = imp;
        ev.previousValue = o.value(QStringLiteral("previous")).toString().trimmed();
        ev.forecastValue = o.value(QStringLiteral("forecast")).toString().trimmed();
        ev.actualValue = QStringLiteral("");
        ev.isReleased = (utcDt <= nowUtc);
        ev.source = QStringLiteral("ForexFactory / FairEconomy");
        ev.sourceUrl = QStringLiteral("https://www.forexfactory.com/calendar");
        ev.publishedUtc = nowUtc;
        ev.lastUpdatedUtc = nowUtc;
        ev.eventType = ev.isReleased ? QStringLiteral("official_release") : QStringLiteral("scheduled_event");
        ev.status = ev.isReleased ? QStringLiteral("released") : QStringLiteral("scheduled");
        ev.isDemo = false;
        out.append(ev);
    }
    return deduplicateCalendarEvents(out);
}

QVector<EconomicSourceInfo> NewsAndCalendarEngine::officialAgricultureSources()
{
    return {
        {QStringLiteral("faostat"), QStringLiteral("FAOSTAT (Resmî Tarım İstatistikleri)"), false, 86400,
         QStringLiteral("Ücretsiz FAO açık verisi; yıllık/aylık resmî tarım istatistiğidir, canlı vadeli işlem fiyatı değildir.")},
        {QStringLiteral("eu_agrifood"), QStringLiteral("EU Agri-food Data Portal (Resmî Tarım İstatistikleri)"), false, 86400,
         QStringLiteral("Ücretsiz AB açık verisi; haftalık/aylık resmî tarım piyasası istatistiğidir, canlı vadeli işlem fiyatı değildir.")},
    };
}

bool NewsAndCalendarEngine::parseWorldBankJson(
    const QByteArray &jsonData,
    const QString &indicatorId,
    const QString &name,
    const QString &country,
    const QString &unit,
    EconomicIndicator *outIndicator,
    QString *errorOut)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonData, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isArray() || doc.array().size() < 2) {
        if (errorOut) *errorOut = QStringLiteral("World Bank JSON ayrıştırma hatası.");
        return false;
    }
    const QJsonArray rows = doc.array().at(1).toArray();
    for (const QJsonValue &v : rows) {
        const QJsonObject o = v.toObject();
        const QJsonValue val = o.value(QStringLiteral("value"));
        if (val.isNull() || val.isUndefined())
            continue;
        const double num = val.toDouble();
        if (!std::isfinite(num))
            continue;
        const QString dateStr = o.value(QStringLiteral("date")).toString().trimmed();
        EconomicIndicator ind;
        ind.indicatorId = QStringLiteral("WB:") + indicatorId;
        ind.name = name;
        ind.country = country;
        ind.value = num;
        ind.unit = unit;
        ind.releaseDate = dateStr;
        ind.observationDate = dateStr;
        ind.fetchedUtc = QDateTime::currentDateTimeUtc();
        ind.dataKind = QStringLiteral("official_statistic");
        ind.source = QStringLiteral("World Bank Open Data (Anahtarsız)");
        ind.refreshIntervalSec = 86400;
        if (outIndicator) *outIndicator = ind;
        return true;
    }
    if (errorOut) *errorOut = QStringLiteral("World Bank yanıtında geçerli gözlem bulunamadı.");
    return false;
}

} // namespace Zethropol::LiveMarket
