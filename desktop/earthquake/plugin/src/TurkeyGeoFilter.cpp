#include "TurkeyGeoFilter.h"

#include <array>
#include <cmath>

namespace zethropol::earthquake {

namespace {

struct LatLon
{
    double lat;
    double lon;
};

// Simplified Turkey boundary polygon (Anatolia + Thrace + Marmara + near Aegean/
// Mediterranean/Black Sea coastal waters). Derived from Public Domain (CC0)
// Natural Earth 1:50m admin-0 boundary with ~0.10-0.15 deg coastal inclusion
// so offshore coastal earthquakes (e.g. Izmir Bay, Marmara Sea, Iskenderun Bay)
// are retained while neighboring capitals/regions (Athens, Nicosia, Tbilisi,
// Yerevan, Aleppo, Sofia, Thessaloniki) are excluded.
constexpr std::array<LatLon, 44> kTurkeyPolygon = {{
    // Thrace (NW -> NE Black Sea)
    {41.72, 26.35}, // Kapikule / Edirne NW
    {42.02, 27.15}, // Kirklareli N
    {42.00, 28.05}, // Igneada coast
    {41.35, 29.10}, // Istanbul Black Sea coast
    {41.25, 30.65}, // Sakarya / Karasu coast
    {41.60, 32.35}, // Bartin / Amasra coast
    {42.10, 34.95}, // Sinop cape
    {41.45, 36.60}, // Samsun coast
    {41.15, 38.40}, // Giresun coast
    {41.10, 40.55}, // Rize coast
    {41.55, 41.55}, // Hopa / Sarp border
    // Eastern border (Georgia -> Armenia -> Nakhchivan -> Iran -> Iraq)
    {41.35, 42.65}, // Ardahan N
    {41.12, 43.45}, // Cildir / Kars NE
    {40.45, 43.65}, // Kars / Ani border
    {40.05, 44.50}, // Igdir / Aras
    {39.65, 44.82}, // Dilucu / Aralik
    {39.00, 44.35}, // Dogubayazit / Iran border
    {38.10, 44.45}, // Van E / Iran border
    {37.25, 44.78}, // Hakkari SE
    {37.12, 43.60}, // Hakkari S / Iraq border
    {37.18, 42.35}, // Silopi / Habur
    // Southern border (Syria -> Hatay -> Mediterranean coast)
    {37.05, 41.20}, // Nusaybin
    {36.82, 40.05}, // Ceylanpinar
    {36.68, 38.85}, // Akcakale
    {36.82, 37.95}, // Karkamis
    {36.62, 36.65}, // Kilis / Hatay E
    {35.90, 36.15}, // Yayladagi / Samandag
    {36.15, 35.75}, // Hatay coast
    {36.65, 35.85}, // Iskenderun Bay
    {36.50, 34.65}, // Mersin coast
    {36.02, 32.85}, // Anamur cape
    {36.75, 31.40}, // Side / Antalya Bay
    {36.15, 30.40}, // Finike / Kas
    {36.50, 29.05}, // Fethiye / Dalaman
    {36.65, 27.35}, // Datca / Bodrum
    // Aegean coast (SW -> NW -> Dardanelles -> Thrace)
    {37.80, 27.05}, // Kusadasi / Dilek
    {38.35, 26.20}, // Cesme / Karaburun
    {39.25, 26.55}, // Ayvalik
    {39.50, 26.05}, // Babakale / Assos
    {40.15, 25.80}, // Gokceada
    {40.60, 26.15}, // Saros Bay / Enez
    {40.75, 26.08}, // Meriç delta
    {41.25, 26.40}, // Ipsala / Uzunkopru
    {41.72, 26.35}, // Close loop
}};

constexpr double kDegToKm = 111.195;
constexpr double kPi = 3.14159265358979323846;
constexpr double kBoundaryEpsKm = 0.001;     // 1 m numerical tolerance for edge/vertex checks
constexpr double kNearCoastalKm = 12.0;      // 12 km near-coastal waters buffer
constexpr double kCountryHintMaxKm = 15.0;   // tight max distance where country="Türkiye" can assist

double pointToSegmentDistSqKm(double lat, double lon,
                              double aLat, double aLon,
                              double bLat, double bLon) noexcept
{
    // Equirectangular local projection scaled by cos(lat) for accurate km distance at 36°-42°N.
    const double cosLat = std::cos(lat * (kPi / 180.0));
    const double ax = aLon * kDegToKm * cosLat;
    const double ay = aLat * kDegToKm;
    const double bx = bLon * kDegToKm * cosLat;
    const double by = bLat * kDegToKm;
    const double px = lon * kDegToKm * cosLat;
    const double py = lat * kDegToKm;

    const double dx = bx - ax;
    const double dy = by - ay;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq <= 0.0) {
        const double ex = px - ax;
        const double ey = py - ay;
        return ex * ex + ey * ey;
    }
    double t = ((px - ax) * dx + (py - ay) * dy) / lenSq;
    if (t < 0.0) {
        t = 0.0;
    } else if (t > 1.0) {
        t = 1.0;
    }
    const double projX = ax + t * dx;
    const double projY = ay + t * dy;
    const double ex = px - projX;
    const double ey = py - projY;
    return ex * ex + ey * ey;
}

double minDistanceKmToPolygon(double lat, double lon) noexcept
{
    double minSq = 1e12;
    const std::size_t n = kTurkeyPolygon.size();
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const double dSq = pointToSegmentDistSqKm(lat, lon,
                                                  kTurkeyPolygon[i].lat, kTurkeyPolygon[i].lon,
                                                  kTurkeyPolygon[i + 1].lat, kTurkeyPolygon[i + 1].lon);
        if (dSq < minSq) {
            minSq = dSq;
        }
    }
    return std::sqrt(minSq);
}

bool pointInPolygonOrOnBoundary(double lat, double lon) noexcept
{
    if (minDistanceKmToPolygon(lat, lon) <= kBoundaryEpsKm) {
        return true;
    }
    bool inside = false;
    const std::size_t n = kTurkeyPolygon.size();
    for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
        const double yi = kTurkeyPolygon[i].lat;
        const double xi = kTurkeyPolygon[i].lon;
        const double yj = kTurkeyPolygon[j].lat;
        const double xj = kTurkeyPolygon[j].lon;

        const bool intersect = ((yi > lat) != (yj > lat))
                               && (lon < (xj - xi) * (lat - yi) / (yj - yi) + xi);
        if (intersect) {
            inside = !inside;
        }
    }
    return inside;
}

} // namespace

bool TurkeyGeoFilter::isInsideBoundingBox(double lat, double lon) noexcept
{
    if (!std::isfinite(lat) || !std::isfinite(lon)) {
        return false;
    }
    return lat >= kMinLat && lat <= kMaxLat && lon >= kMinLon && lon <= kMaxLon;
}

bool TurkeyGeoFilter::isInsideTurkey(double lat, double lon) noexcept
{
    if (!isInsideBoundingBox(lat, lon)) {
        return false;
    }
    if (pointInPolygonOrOnBoundary(lat, lon)) {
        return true;
    }
    return minDistanceKmToPolygon(lat, lon) <= kNearCoastalKm;
}

bool TurkeyGeoFilter::isTurkeyEvent(double lat, double lon, const QString &countryHint) noexcept
{
    if (!isInsideBoundingBox(lat, lon)) {
        return false;
    }
    if (isInsideTurkey(lat, lon)) {
        return true;
    }
    const QString c = countryHint.trimmed().toLower();
    const bool isTurkeyLabel = (c == QStringLiteral("türkiye")
                                || c == QStringLiteral("turkiye")
                                || c == QStringLiteral("turkey"));
    return isTurkeyLabel && (minDistanceKmToPolygon(lat, lon) <= kCountryHintMaxKm);
}

} // namespace zethropol::earthquake
