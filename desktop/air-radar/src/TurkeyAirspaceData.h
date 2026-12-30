#pragma once

#include <array>

namespace zethropol::airradar {

struct GeoVertex {
    double lat;
    double lon;
};

struct AirCorridorDef {
    const char *id;
    const char *label;
    double fromLat;
    double fromLon;
    double toLat;
    double toLon;
};

// Simplified Turkey coastline & national boundary polygon for offline-vector mode (zero network)
inline constexpr std::array<GeoVertex, 30> kTurkeyCoastlinePolygon = {{
    {41.98, 28.03}, // Kırklareli / İğneada
    {41.25, 29.05}, // İstanbul Boğazı (Kuzey)
    {41.18, 30.65}, // Sakarya / Karasu
    {41.65, 32.35}, // Bartın / Amasra
    {42.02, 35.15}, // Sinop Burnu
    {41.35, 36.35}, // Samsun
    {41.05, 38.40}, // Giresun
    {41.01, 39.75}, // Trabzon
    {41.45, 41.55}, // Artvin / Hopa
    {41.10, 43.45}, // Ardahan / Kars
    {39.70, 44.75}, // Iğdır / Ağrı
    {38.45, 44.35}, // Van Doğu
    {37.20, 44.78}, // Hakkari
    {37.15, 42.35}, // Şırnak / Cizre
    {37.05, 40.20}, // Mardin / Kızıltepe
    {36.70, 38.00}, // Şanlıurfa / Birecik
    {36.82, 36.50}, // Kilis / Hatay Kuzey
    {35.90, 36.00}, // Hatay / Yayladağı
    {36.60, 35.50}, // İskenderun Körfezi
    {36.75, 34.60}, // Mersin
    {36.08, 32.85}, // Anamur
    {36.85, 30.70}, // Antalya Körfezi
    {36.20, 29.60}, // Kaş
    {36.65, 27.40}, // Datça / Marmaris
    {37.85, 27.20}, // Kuşadası
    {38.42, 26.40}, // İzmir / Çeşme
    {39.45, 26.35}, // Ayvalık / Edremit
    {40.05, 26.20}, // Çanakkale Boğazı
    {40.60, 26.05}, // Enez / Saros
    {41.72, 26.35}, // Edirne
}};

// Major Turkish ATS air corridors connecting primary hub airports
inline constexpr std::array<AirCorridorDef, 9> kTurkeyAirCorridors = {{
    {"IST-ESB", "IST ↔ ESB", 41.2753, 28.7519, 40.1281, 32.9951},
    {"IST-ADB", "IST ↔ ADB", 41.2753, 28.7519, 38.2924, 27.1570},
    {"IST-AYT", "IST ↔ AYT", 41.2753, 28.7519, 36.8987, 30.8005},
    {"IST-TZX", "IST ↔ TZX", 41.2753, 28.7519, 40.9951, 39.7897},
    {"ESB-AYT", "ESB ↔ AYT", 40.1281, 32.9951, 36.8987, 30.8005},
    {"ESB-TZX", "ESB ↔ TZX", 40.1281, 32.9951, 40.9951, 39.7897},
    {"ESB-DIY", "ESB ↔ DIY", 40.1281, 32.9951, 37.8939, 40.2010},
    {"ADB-AYT", "ADB ↔ AYT", 38.2924, 27.1570, 36.8987, 30.8005},
    {"AYT-GZT", "AYT ↔ GZT", 36.8987, 30.8005, 36.9472, 37.4787},
}};

} // namespace zethropol::airradar
