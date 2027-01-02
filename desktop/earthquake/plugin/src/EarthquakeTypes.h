#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QVector>

namespace zethropol::earthquake {

struct QuakeSourceReading
{
    QString source;
    QString eventId;
    double magnitude = 0.0;
    QString magnitudeType;
};

struct QuakeEvent
{
    QString eventId;
    QDateTime timestampUtc;
    QDateTime timestampTurkey;
    double latitude = 0.0;
    double longitude = 0.0;
    double depthKm = 0.0;
    double magnitude = 0.0;
    QString magnitudeType;
    QString country;
    QString province;
    QString district;
    QString neighborhood;
    QString location;
    bool isEventUpdate = false;
    QDateTime lastUpdateUtc;
    QString source = QStringLiteral("AFAD");
    QVector<QuakeSourceReading> sourceReadings;

    bool isValid() const noexcept
    {
        return !eventId.isEmpty() && timestampUtc.isValid();
    }
};

struct QuakeStats
{
    int total24h = 0;
    double maxMagnitude24h = 0.0;
    QString maxMagnitudeEventId;
    int m4PlusCount24h = 0;
    bool truncated24h = false;
    QDateTime lastUpdatedUtc;
};

/// Parses an AFAD/ISO-8601 UTC timestamp string safely.
/// Strings without an explicit timezone offset are interpreted strictly as UTC
/// (never re-labeled from local time).
QDateTime parseAfadUtcDateTime(const QString &raw);

/// Converts a UTC QDateTime into Turkey local time (Europe/Istanbul, UTC+03:00),
/// independent of the host system timezone.
QDateTime toTurkeyLocalTime(const QDateTime &utcDateTime);

/// Formats a Turkey local timestamp for display (dd.MM.yyyy HH:mm:ss).
QString formatTurkeyDateTime(const QDateTime &utcDateTime);

/// Formats a Turkish relative time string (e.g. "Az önce", "5 dk önce", "2 sa önce").
QString formatRelativeTimeTr(const QDateTime &utcDateTime,
                             const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

/// Serialization helpers for local JSON cache.
QJsonObject quakeEventToJson(const QuakeEvent &ev);
QuakeEvent quakeEventFromJson(const QJsonObject &obj, bool *ok = nullptr);

} // namespace zethropol::earthquake
