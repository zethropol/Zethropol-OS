#pragma once

#include <QString>

namespace zethropol::earthquake {

/// Two-stage Turkey geographic filter:
///   Stage 1: Fast bounding box pre-rejection (35.75..42.20 N, 25.55..44.90 E).
///   Stage 2: Ray-casting point-in-polygon against simplified Turkey land + coastal
///            waters polygons (derived from Public Domain Natural Earth 1:50m borders).
class TurkeyGeoFilter
{
public:
    static constexpr double kMinLat = 35.75;
    static constexpr double kMaxLat = 42.20;
    static constexpr double kMinLon = 25.55;
    static constexpr double kMaxLon = 44.90;

    /// Fast Stage-1 bounding box check.
    static bool isInsideBoundingBox(double lat, double lon) noexcept;

    /// Stage-1 + Stage-2 point-in-polygon check for Turkey land & near coastal waters.
    static bool isInsideTurkey(double lat, double lon) noexcept;

    /// Combined check using point-in-polygon as primary authority and AFAD's `country`
    /// field as a secondary signal when inside the bounding box.
    static bool isTurkeyEvent(double lat, double lon, const QString &countryHint = QString()) noexcept;
};

} // namespace zethropol::earthquake
