#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>
#include <cmath>

namespace zethropol::airradar {

struct TrackPoint {
    double latitude = 0.0;
    double longitude = 0.0;
    qint64 timestampMs = 0;
    int altitudeFeet = -1;
    double groundSpeedKnots = -1.0;
};

struct FlightRecord {
    QString icao24;          // Canonical lowercase hex identifier (unique key)
    QString callsign;        // Empty if unknown
    QString squawk;          // 4-digit transponder code (e.g. "7700", "7600", "7500")
    QString aircraftModel;   // ADSB.lol `t` / `desc`
    QString operatorName;    // ADSB.lol `ownOp`
    bool hasAltitude = false;
    int altitudeFeet = 0;    // `alt_baro` or `alt_geom`
    bool hasGroundSpeed = false;
    double groundSpeedKnots = 0.0; // `gs`
    bool hasHeading = false;
    double headingDeg = 0.0; // `track`
    bool hasVerticalRate = false;
    int verticalRateFpm = 0; // `baro_rate` or `geom_rate`
    double latitude = 0.0;
    double longitude = 0.0;
    QDateTime lastSeenUtc;
    QVector<TrackPoint> trail;
};

struct AirportMarker {
    QString icao;
    QString iata;
    QString name;
    double latitude = 0.0;
    double longitude = 0.0;
};

struct AirRadarConfig {
    QString centerName = QStringLiteral("İstanbul");
    double centerLat = 41.0082;
    double centerLon = 28.9784;
    double radiusKm = 200.0;
    int refreshIntervalSec = 30;
    QString mapProviderId = QStringLiteral("osm-standard"); // "osm-standard" | "offline-vector" | "custom-tile"
    QString customTileHostUrl;
    int tileCacheMaxMb = 0; // 0 = disk cache disabled (default)
    QString flightProviderMode = QStringLiteral("auto"); // "auto" | "adsb-lol" | "opensky" | "dump1090-local"
    QString localReceiverUrl = QStringLiteral("http://127.0.0.1:8080/data/aircraft.json");
    bool alertsEnabled = true;
    double geofenceRadiusKm = 0.0; // 0 = disabled
    QStringList watchlist;

    int radiusNauticalMiles() const {
        return std::max(1, static_cast<int>(std::lround(radiusKm / 1.852)));
    }
};

struct ProviderFetchResult {
    bool ok = false;
    bool rateLimited = false;
    bool failoverUsed = false;
    int retryAfterSec = 0;
    int httpStatus = 0;
    QString providerId;
    QString providerDisplayName;
    QString errorMessage;
    QVector<FlightRecord> flights;
    QDateTime fetchedAtUtc;
};

} // namespace zethropol::airradar
