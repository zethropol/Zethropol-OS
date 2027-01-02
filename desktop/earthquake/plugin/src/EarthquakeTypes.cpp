#include "EarthquakeTypes.h"

#include <QJsonArray>
#include <QTimeZone>

namespace zethropol::earthquake {

namespace {

QTimeZone turkeyTimeZone()
{
    static const QTimeZone tz = []() {
        QTimeZone istanbul("Europe/Istanbul");
        if (istanbul.isValid()) {
            return istanbul;
        }
        return QTimeZone::fromSecondsAheadOfUtc(3 * 3600);
    }();
    return tz;
}

} // namespace

QDateTime parseAfadUtcDateTime(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    // AFAD returns ISO-8601 UTC strings such as "2026-12-06T14:25:10" or
    // "2026-12-06T14:25:10.123Z" or "2026-12-06 14:25:10".
    QString normalized = trimmed;
    if (normalized.contains(QLatin1Char(' ')) && !normalized.contains(QLatin1Char('T'))) {
        normalized.replace(QLatin1Char(' '), QLatin1Char('T'));
    }

    QDateTime dt = QDateTime::fromString(normalized, Qt::ISODateWithMs);
    if (!dt.isValid()) {
        dt = QDateTime::fromString(normalized, Qt::ISODate);
    }
    if (!dt.isValid()) {
        return {};
    }

    // If no timezone designator was present, Qt parses it as LocalTime.
    // Construct a fresh UTC QDateTime from the calendar date & clock time so we
    // never shift or misinterpret it using the host's local timezone.
    if (dt.timeSpec() == Qt::LocalTime) {
        return QDateTime(dt.date(), dt.time(), QTimeZone::utc()).toUTC();
    }
    return dt.toUTC();
}

QDateTime toTurkeyLocalTime(const QDateTime &utcDateTime)
{
    if (!utcDateTime.isValid()) {
        return {};
    }
    return utcDateTime.toUTC().toTimeZone(turkeyTimeZone());
}

QString formatTurkeyDateTime(const QDateTime &utcDateTime)
{
    const QDateTime tr = toTurkeyLocalTime(utcDateTime);
    if (!tr.isValid()) {
        return {};
    }
    return tr.toString(QStringLiteral("dd.MM.yyyy HH:mm:ss"));
}

QString formatRelativeTimeTr(const QDateTime &utcDateTime, const QDateTime &nowUtc)
{
    if (!utcDateTime.isValid()) {
        return {};
    }
    const QDateTime ref = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    const qint64 secs = utcDateTime.toUTC().secsTo(ref);
    if (secs < 60) {
        return QStringLiteral("Az önce");
    }
    const qint64 mins = secs / 60;
    if (mins < 60) {
        return QStringLiteral("%1 dk önce").arg(mins);
    }
    const qint64 hours = mins / 60;
    if (hours < 24) {
        return QStringLiteral("%1 sa önce").arg(hours);
    }
    const qint64 days = hours / 24;
    return QStringLiteral("%1 gün önce").arg(days);
}

QJsonObject quakeEventToJson(const QuakeEvent &ev)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("eventId"), ev.eventId);
    obj.insert(QStringLiteral("timestampUtc"), ev.timestampUtc.toUTC().toString(Qt::ISODateWithMs));
    obj.insert(QStringLiteral("latitude"), ev.latitude);
    obj.insert(QStringLiteral("longitude"), ev.longitude);
    obj.insert(QStringLiteral("depthKm"), ev.depthKm);
    obj.insert(QStringLiteral("magnitude"), ev.magnitude);
    obj.insert(QStringLiteral("magnitudeType"), ev.magnitudeType);
    obj.insert(QStringLiteral("country"), ev.country);
    obj.insert(QStringLiteral("province"), ev.province);
    obj.insert(QStringLiteral("district"), ev.district);
    obj.insert(QStringLiteral("neighborhood"), ev.neighborhood);
    obj.insert(QStringLiteral("location"), ev.location);
    obj.insert(QStringLiteral("isEventUpdate"), ev.isEventUpdate);
    if (ev.lastUpdateUtc.isValid()) {
        obj.insert(QStringLiteral("lastUpdateUtc"), ev.lastUpdateUtc.toUTC().toString(Qt::ISODateWithMs));
    }
    obj.insert(QStringLiteral("source"), ev.source);

    QJsonArray readings;
    for (const auto &r : ev.sourceReadings) {
        QJsonObject ro;
        ro.insert(QStringLiteral("source"), r.source);
        ro.insert(QStringLiteral("eventId"), r.eventId);
        ro.insert(QStringLiteral("magnitude"), r.magnitude);
        ro.insert(QStringLiteral("magnitudeType"), r.magnitudeType);
        readings.append(ro);
    }
    obj.insert(QStringLiteral("sourceReadings"), readings);
    return obj;
}

QuakeEvent quakeEventFromJson(const QJsonObject &obj, bool *ok)
{
    QuakeEvent ev;
    ev.eventId = obj.value(QStringLiteral("eventId")).toString().trimmed();
    ev.timestampUtc = parseAfadUtcDateTime(obj.value(QStringLiteral("timestampUtc")).toString());
    ev.timestampTurkey = toTurkeyLocalTime(ev.timestampUtc);
    ev.latitude = obj.value(QStringLiteral("latitude")).toDouble();
    ev.longitude = obj.value(QStringLiteral("longitude")).toDouble();
    ev.depthKm = obj.value(QStringLiteral("depthKm")).toDouble();
    ev.magnitude = obj.value(QStringLiteral("magnitude")).toDouble();
    ev.magnitudeType = obj.value(QStringLiteral("magnitudeType")).toString().trimmed();
    ev.country = obj.value(QStringLiteral("country")).toString().trimmed();
    ev.province = obj.value(QStringLiteral("province")).toString().trimmed();
    ev.district = obj.value(QStringLiteral("district")).toString().trimmed();
    ev.neighborhood = obj.value(QStringLiteral("neighborhood")).toString().trimmed();
    ev.location = obj.value(QStringLiteral("location")).toString().trimmed();
    ev.isEventUpdate = obj.value(QStringLiteral("isEventUpdate")).toBool(false);
    ev.lastUpdateUtc = parseAfadUtcDateTime(obj.value(QStringLiteral("lastUpdateUtc")).toString());
    ev.source = obj.value(QStringLiteral("source")).toString(QStringLiteral("AFAD")).trimmed();

    const QJsonArray readings = obj.value(QStringLiteral("sourceReadings")).toArray();
    for (const QJsonValue &rv : readings) {
        if (!rv.isObject()) {
            continue;
        }
        const QJsonObject ro = rv.toObject();
        QuakeSourceReading r;
        r.source = ro.value(QStringLiteral("source")).toString();
        r.eventId = ro.value(QStringLiteral("eventId")).toString();
        r.magnitude = ro.value(QStringLiteral("magnitude")).toDouble();
        r.magnitudeType = ro.value(QStringLiteral("magnitudeType")).toString();
        if (!r.source.isEmpty()) {
            ev.sourceReadings.append(r);
        }
    }

    const bool valid = ev.isValid();
    if (ok) {
        *ok = valid;
    }
    return ev;
}

} // namespace zethropol::earthquake
