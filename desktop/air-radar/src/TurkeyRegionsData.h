#pragma once

#include <array>

namespace zethropol::airradar {

struct TurkeyCityPreset {
    const char *region;
    const char *name;
    double lat;
    double lon;
    double radiusKm;
};

inline constexpr std::array<const char *, 8> kTurkeyRegions = {
    "Tüm Türkiye",
    "Marmara",
    "Ege",
    "Akdeniz",
    "İç Anadolu",
    "Karadeniz",
    "Doğu Anadolu",
    "Güneydoğu Anadolu",
};

inline constexpr TurkeyCityPreset kTurkeyCityPresets[] = {
    // Genel & Bölge Özetleri (8)
    {"Tüm Türkiye", "Tüm Türkiye", 39.0000, 35.2433, 450.0},
    {"Marmara", "Marmara (Tümü)", 40.6500, 28.3500, 280.0},
    {"Ege", "Ege (Tümü)", 38.4500, 28.1000, 280.0},
    {"Akdeniz", "Akdeniz (Tümü)", 37.1000, 33.0000, 320.0},
    {"İç Anadolu", "İç Anadolu (Tümü)", 39.2000, 33.8000, 320.0},
    {"Karadeniz", "Karadeniz (Tümü)", 41.0000, 36.5000, 350.0},
    {"Doğu Anadolu", "Doğu Anadolu (Tümü)", 39.4000, 41.5000, 340.0},
    {"Güneydoğu Anadolu", "Güneydoğu Anadolu (Tümü)", 37.6000, 40.2000, 280.0},

    // Marmara (11 il)
    {"Marmara", "İstanbul", 41.0082, 28.9784, 200.0},
    {"Marmara", "Balıkesir", 39.6484, 27.8826, 180.0},
    {"Marmara", "Bilecik", 40.1451, 29.9799, 160.0},
    {"Marmara", "Bursa", 40.1885, 29.0610, 180.0},
    {"Marmara", "Çanakkale", 40.1553, 26.4142, 180.0},
    {"Marmara", "Edirne", 41.6771, 26.5557, 180.0},
    {"Marmara", "Kırklareli", 41.7333, 27.2167, 180.0},
    {"Marmara", "Kocaeli", 40.8533, 29.8815, 180.0},
    {"Marmara", "Sakarya", 40.7569, 30.3783, 180.0},
    {"Marmara", "Tekirdağ", 40.9833, 27.5167, 180.0},
    {"Marmara", "Yalova", 40.6500, 29.2667, 160.0},

    // Ege (8 il)
    {"Ege", "İzmir", 38.4237, 27.1428, 200.0},
    {"Ege", "Afyonkarahisar", 38.7507, 30.5567, 180.0},
    {"Ege", "Aydın", 37.8560, 27.8416, 180.0},
    {"Ege", "Denizli", 37.7765, 29.0864, 180.0},
    {"Ege", "Kütahya", 39.4167, 29.9833, 180.0},
    {"Ege", "Manisa", 38.6191, 27.4289, 180.0},
    {"Ege", "Muğla", 37.2153, 28.3636, 200.0},
    {"Ege", "Uşak", 38.6823, 29.4082, 170.0},

    // Akdeniz (8 il)
    {"Akdeniz", "Antalya", 36.8969, 30.7133, 200.0},
    {"Akdeniz", "Adana", 37.0000, 35.3213, 200.0},
    {"Akdeniz", "Burdur", 37.7203, 30.2908, 170.0},
    {"Akdeniz", "Hatay", 36.2023, 36.1613, 180.0},
    {"Akdeniz", "Isparta", 37.7648, 30.5566, 170.0},
    {"Akdeniz", "Kahramanmaraş", 37.5858, 36.9371, 180.0},
    {"Akdeniz", "Mersin", 36.8121, 34.6415, 190.0},
    {"Akdeniz", "Osmaniye", 37.0742, 36.2478, 170.0},

    // İç Anadolu (13 il)
    {"İç Anadolu", "Ankara", 39.9334, 32.8597, 200.0},
    {"İç Anadolu", "Aksaray", 38.3687, 34.0370, 170.0},
    {"İç Anadolu", "Çankırı", 40.6013, 33.6134, 170.0},
    {"İç Anadolu", "Eskişehir", 39.7767, 30.5206, 180.0},
    {"İç Anadolu", "Karaman", 37.1759, 33.2287, 170.0},
    {"İç Anadolu", "Kayseri", 38.7312, 35.4787, 190.0},
    {"İç Anadolu", "Kırıkkale", 39.8468, 33.5153, 170.0},
    {"İç Anadolu", "Kırşehir", 39.1425, 34.1709, 170.0},
    {"İç Anadolu", "Konya", 37.8746, 32.4932, 200.0},
    {"İç Anadolu", "Nevşehir", 38.6244, 34.7239, 170.0},
    {"İç Anadolu", "Niğde", 37.9667, 34.6833, 170.0},
    {"İç Anadolu", "Sivas", 39.7477, 37.0179, 190.0},
    {"İç Anadolu", "Yozgat", 39.8181, 34.8147, 170.0},

    // Karadeniz (18 il)
    {"Karadeniz", "Samsun", 41.2867, 36.3300, 190.0},
    {"Karadeniz", "Trabzon", 41.0015, 39.7178, 190.0},
    {"Karadeniz", "Amasya", 40.6499, 35.8353, 170.0},
    {"Karadeniz", "Artvin", 41.1828, 41.8183, 170.0},
    {"Karadeniz", "Bartın", 41.6344, 32.3375, 170.0},
    {"Karadeniz", "Bayburt", 40.2552, 40.2249, 170.0},
    {"Karadeniz", "Bolu", 40.7392, 31.6089, 170.0},
    {"Karadeniz", "Çorum", 40.5506, 34.9556, 170.0},
    {"Karadeniz", "Düzce", 40.8438, 31.1565, 170.0},
    {"Karadeniz", "Giresun", 40.9128, 38.3895, 170.0},
    {"Karadeniz", "Gümüşhane", 40.4603, 39.4814, 170.0},
    {"Karadeniz", "Karabük", 41.2061, 32.6204, 170.0},
    {"Karadeniz", "Kastamonu", 41.3887, 33.7827, 180.0},
    {"Karadeniz", "Ordu", 40.9839, 37.8764, 180.0},
    {"Karadeniz", "Rize", 41.0201, 40.5234, 180.0},
    {"Karadeniz", "Sinop", 42.0231, 35.1531, 180.0},
    {"Karadeniz", "Tokat", 40.3167, 36.5500, 170.0},
    {"Karadeniz", "Zonguldak", 41.4564, 31.7987, 170.0},

    // Doğu Anadolu (14 il)
    {"Doğu Anadolu", "Erzurum", 39.9043, 41.2679, 190.0},
    {"Doğu Anadolu", "Ağrı", 39.7191, 43.0503, 180.0},
    {"Doğu Anadolu", "Ardahan", 41.1105, 42.7022, 170.0},
    {"Doğu Anadolu", "Bingöl", 38.8855, 40.4966, 170.0},
    {"Doğu Anadolu", "Bitlis", 38.4006, 42.1095, 170.0},
    {"Doğu Anadolu", "Elazığ", 38.6810, 39.2264, 180.0},
    {"Doğu Anadolu", "Erzincan", 39.7500, 39.5000, 180.0},
    {"Doğu Anadolu", "Hakkâri", 37.5833, 43.7333, 180.0},
    {"Doğu Anadolu", "Iğdır", 39.9167, 44.0333, 170.0},
    {"Doğu Anadolu", "Kars", 40.6167, 43.1000, 180.0},
    {"Doğu Anadolu", "Malatya", 38.3552, 38.3095, 180.0},
    {"Doğu Anadolu", "Muş", 38.7432, 41.5064, 170.0},
    {"Doğu Anadolu", "Tunceli", 39.1079, 39.5401, 170.0},
    {"Doğu Anadolu", "Van", 38.4891, 43.4089, 190.0},

    // Güneydoğu Anadolu (9 il)
    {"Güneydoğu Anadolu", "Gaziantep", 37.0662, 37.3833, 190.0},
    {"Güneydoğu Anadolu", "Adıyaman", 37.7648, 38.2786, 170.0},
    {"Güneydoğu Anadolu", "Batman", 37.8812, 41.1351, 170.0},
    {"Güneydoğu Anadolu", "Diyarbakır", 37.9144, 40.2306, 190.0},
    {"Güneydoğu Anadolu", "Kilis", 36.7184, 37.1212, 160.0},
    {"Güneydoğu Anadolu", "Mardin", 37.3212, 40.7245, 180.0},
    {"Güneydoğu Anadolu", "Siirt", 37.9333, 41.9500, 170.0},
    {"Güneydoğu Anadolu", "Şanlıurfa", 37.1591, 38.7969, 190.0},
    {"Güneydoğu Anadolu", "Şırnak", 37.5164, 42.4611, 170.0},
};

} // namespace zethropol::airradar
