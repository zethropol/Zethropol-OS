#include "BabyCareEngine.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

struct MilestoneTemplate {
    const char *id;
    int minMonth;
    int maxMonth;
    const char *category;
    const char *title;
};

constexpr MilestoneTemplate kMilestones[] = {
    {"ms_01", 0, 3, "Motor", "Yüzüstü yatarken başını kısa süre kaldırır"},
    {"ms_02", 0, 3, "Sosyal", "Sosyal gülümseme (yüzlere bakıp gülümser)"},
    {"ms_03", 0, 3, "İletişim", "Seslere başını çevirir, agulamaya başlar"},
    {"ms_04", 3, 6, "Motor", "Başını dik ve dengeli tutar"},
    {"ms_05", 3, 6, "Motor", "Sırtüstünden yüzüstüne veya yana döner"},
    {"ms_06", 3, 6, "Bilişsel", "Oyuncaklara uzanır ve kavrar"},
    {"ms_07", 6, 9, "Motor", "Desteksiz oturmaya başlar"},
    {"ms_08", 6, 9, "Beslenme", "Ek gıdaya geçiş (püre/parmak gıda ilgisi)"},
    {"ms_09", 6, 9, "İletişim", "İsmine tepki verir, hece tekrarları (ba-ba, ma-ma)"},
    {"ms_10", 9, 12, "Motor", "Emekler veya tutunarak ayağa kalkar"},
    {"ms_11", 9, 12, "İnce Motor", "Başparmak ve işaret parmağıyla küçük nesneleri tutar"},
    {"ms_12", 9, 12, "Sosyal", "El sallar, alkış yapar, ce-e oyununa katılır"},
    {"ms_13", 12, 18, "Motor", "İlk bağımsız adımlarını atar"},
    {"ms_14", 12, 18, "İletişim", "Anlamlı ilk kelimeleri söyler (anne, baba, su)"},
    {"ms_15", 12, 18, "Bilişsel", "Kaşık/bardak kullanmaya çalışır, basit yönergeleri anlar"},
    {"ms_16", 18, 24, "Motor", "Koşmaya başlar, destekle merdiven çıkar"},
    {"ms_17", 18, 24, "İletişim", "2 kelimelik cümleler kurar"},
    {"ms_18", 18, 24, "Sosyal", "Taklit oyunları oynar, duygularını ifade eder"}
};

struct VaccineTemplate {
    const char *id;
    int dueMonth;
    const char *name;
    const char *scheduleLabel;
};

struct IllnessGuideEntry {
    const char *id;
    const char *category;
    const char *title;
    const char *symptoms;
    const char *homeSupport;
    const char *redFlags;
};

constexpr IllnessGuideEntry kIllnessGuide[] = {
    {
        "ill_fever",
        "Ateş & Enfeksiyon",
        "Ateş Yüksekliği",
        "Vücut sıcaklığının 38.0 °C ve üzerine çıkması, huzursuzluk, yanaklarda kızarıklık, hızlı kalp atımı veya halsizlik.",
        "Odayı serin (20–22 °C) tutun, bebeği ince giydirin, sık emzirin/sıvı verin, ılık (soğuk değil) suyla pansuman yapın. Soğuk su, buz, sirke veya alkol kesinlikle kullanmayın.",
        "0–3 ay bebekte ≥38.0 °C ateş ACİLDİR! 3 ay üstünde ateş 3 günden uzun sürüyorsa, bebek uyandırılamıyorsa, nöbet/morarma veya solmayan döküntü varsa derhal doktora başvurun."
    },
    {
        "ill_colic",
        "Sindirim",
        "Gaz Sancısı (İnfantil Kolik)",
        "Özellikle akşam saatlerinde yoğunlaşan ağlama nöbetleri, bacakları karına çekme, yumrukları sıkma ve karında gerginlik.",
        "Saat yönünde nazik karın masajı, bisiklet hareketi, ılık banyo, ten tene temas, beyaz gürültü ve beslenme sonrası düzenli gaz çıkarma.",
        "Fışkırır tarzda kusma, kanlı dışkı, ateş, kilo alamama veya ağlamanın gün boyu hiç sakinleşmemesi durumunda çocuk doktoruna başvurun."
    },
    {
        "ill_rash",
        "Cilt",
        "Pişik (Bez Dermatiti)",
        "Bez bölgesinde kızarıklık, hassasiyet, bazen küçük kırmızı noktalar veya parlak tahriş alanı.",
        "Bezi sık değiştirin, ılık suyla nazikçe temizleyip kurulayın, günde birkaç kez bezsiz havalandırın, doktorun önerdiği çinko oksit bazlı bariyer krem kullanın.",
        "Kızarıklık 3–4 günde geçmiyorsa, açık yara, su toplama, sarı akıntı veya ateş eşlik ediyorsa (mantar/bakteriyel enfeksiyon açısından) doktora gösterin."
    },
    {
        "ill_thrush",
        "Ağız & Diş",
        "Pamukçuk (Ağız İçi Mantar)",
        "Dil, yanak içi veya damakta süt kalıntısına benzeyen ama silinince kolayca çıkmayan beyaz plaklar; emerken huzursuzluk.",
        "Emzik, biberon uçları ve göğüs ucu hijyenine özen gösterin. Beyaz plakları zorlayarak kazımayın.",
        "Bebek emmeyi/beslenmeyi reddediyorsa, plaklar yayılıyorsa veya pişikle birlikte seyrediyorsa doktor değerlendirmesi ve uygun tedavi gerekir."
    },
    {
        "ill_uri",
        "Solunum",
        "Üst Solunum Yolu Enfeksiyonu & Burun Tıkanıklığı",
        "Burun akıntısı veya tıkanıklığı, hapşırma, hafif öksürük, emerken burundan nefes almakta zorlanma.",
        "Beslenme ve uyku öncesi izotonik serum fizyolojik damla/sprey ile nazik burun temizliği, oda nemini %40–55 aralığında tutma, bol anne sütü/sıvı.",
        "Nefes almada zorluk, burun kanatlarının açılıp kapanması, kaburga aralarında çekilme, beslenememe veya 38.0 °C üzeri ateş varsa acil değerlendirme gerekir."
    },
    {
        "ill_bronchiolitis",
        "Solunum",
        "Bronşiolit / RSV",
        "Burun akıntısıyla başlayıp artan öksürük, nefes verirken hışıltı/ıslık sesi, hızlı soluk alıp verme ve emmede yorulma.",
        "Bebeği hafif dik pozisyonda tutma (uyanıkken), serum fizyolojikle burun açma, küçük ve sık beslenme aralıkları, sigara dumanından kesin uzak tutma.",
        "Dakikada 60'tan hızlı nefes alma, kaburga/boyun çekilmesi, dudaklarda morarma, solunum duraklaması (apne) veya sıvı alımında ciddi azalma ACİL durumdur."
    },
    {
        "ill_diarrhea",
        "Sindirim",
        "İshal, Kusma ve Sıvı Kaybı (Dehidrasyon)",
        "Normalden çok daha sulu ve sık dışkılama, tekrarlayan kusma, halsizlik veya iştahsızlık.",
        "Emzirmeye/sıvı desteğine sık aralıklarla devam edin. Doktorun önerdiği ağızdan sıvı tedavisi (ORS) dışında rastgele ishal kesici ilaç vermeyin.",
        "6–8 saattir hiç ıslak bez olmaması, kuru ağız/dil, gözyaşsız ağlama, bıngıldakta çökme, kanlı/yeşil kusma veya dışkı ACİL doktor başvurusu gerektirir."
    },
    {
        "ill_teething",
        "Ağız & Diş",
        "Diş Çıkarma",
        "Salya artışı, diş etlerinde şişlik/kaşıntı, ellerini/nesneleri ısırma isteği, hafif huzursuzluk ve uyku düzensizliği.",
        "Temiz ve buzdolabında soğutulmuş (dondurulmamış) diş kaşıyıcı, temiz parmakla nazik diş eti masajı, salya nedeniyle çene cildini kuru tutma.",
        "38.5 °C üzeri ateş, şiddetli ishal veya kulak çekiştirme eşlik ediyorsa bunu sadece diş çıkarmaya bağlamayın; enfeksiyon açısından doktora başvurun."
    },
    {
        "ill_cradle_cap",
        "Cilt",
        "Konak (Seboreik Dermatit)",
        "Saçlı deride sarımsı-beyaz, yağlı görünümlü kabuklanma ve pullanma; genellikle kaşıntısız ve zararsızdır.",
        "Banyo öncesi bebek yağı ile kabukları yumuşatıp yumuşak bebek fırçasıyla nazikçe tarayın ve bebek şampuanıyla yıkayın. Kabukları tırnakla soymayın.",
        "Kızarıklık, sızıntı, kötü koku, yaygınlaşma veya bebeği rahatsız eden yoğun kaşıntı gelişirse doktora danışın."
    },
    {
        "ill_roseola",
        "Ateş & Enfeksiyon",
        "Altıncı Hastalık (Roseola)",
        "Genellikle 3 gün süren yüksek ateşin ardından ateşin aniden düşmesi ve gövdeden başlayıp yayılan pembe döküntülerin belirmesi.",
        "Ateşli dönemde sıvı desteği, ince giydirme ve doktorun belirlediği ateş takibi. Döküntü çıktığında bebek genelde rahatlar ve birkaç günde kendiliğinden solar.",
        "Ateşli havale, aşırı halsizlik, döküntülerin üzerine cam bardak bastırıldığında solmaması (peteşi) durumunda acilen sağlık kuruluşuna başvurun."
    },
    {
        "ill_ear",
        "Ateş & Enfeksiyon",
        "Orta Kulak İltihabı (Otitis Media)",
        "Özellikle yatınca artan ağlama/kulak ağrısı, kulağı çekiştirme, ateş, emerken huzursuzluk ve bazen kulaktan akıntı.",
        "Bebeği rahatlatmak için dik kucakta sakinleştirme ve sıvı alımını destekleme. Kulağa doktor önerisi olmadan damla/yağ damlatmayın.",
        "Kulaktan sıvı/kanlı akıntı, şiddetli ağrı, yüksek ateş veya 48 saat içinde düzelmeme halinde çocuk doktoru muayenesi şarttır."
    },
    {
        "ill_allergy",
        "Sindirim",
        "Besin Alerjisi / İnek Sütü Proteini Alerjisi (İSPA)",
        "Mukuslu veya kan çizgili dışkı, inatçı egzama/kurdeşen, şiddetli reflü/kusma veya ek gıda sonrası ani döküntü/şişlik.",
        "Yeni ek gıdaları tek tek ve 3 gün kuralıyla deneyip BabyCare beslenme notlarına kaydedin. Kendi başınıza kapsamlı eliminasyon diyetine başlamayın.",
        "Dudak/göz kapağı/dil şişmesi, yaygın kurdeşen, hırıltı veya nefes darlığı (anafilaksi belirtileri) durumunda DERHAL 112 acil yardım çağırın!"
    }
};

struct SupplementGuideEntry {
    const char *id;
    const char *name;
    const char *ageWindow;
    const char *badge;
    const char *purpose;
    const char *doctorNote;
    const char *careLogDetail;
};

constexpr SupplementGuideEntry kSupplementGuide[] = {
    {
        "sup_vitd",
        "D Vitamini (Kolekalsiferol)",
        "Doğumdan itibaren (ilk 1+ yıl)",
        "Rutin Profilaksi · Doktor Kontrolünde",
        "Kemik ve diş gelişimi ile bağışıklık sistemi için temel destek. T.C. Sağlık Bakanlığı programı kapsamında bebeklerde rutin olarak önerilir.",
        "Günlük damla sayısı ve ürün seçimi çocuk doktoru tarafından belirlenir. Çift dozu önlemek için her gün aynı saatte verip BabyCare'e kaydedin.",
        "D Vitamini"
    },
    {
        "sup_iron",
        "Demir Desteği (Damla)",
        "Genellikle 4. aydan itibaren",
        "Doktor Kontrolünde",
        "Büyüme döneminde demir depolarını ve beyin/kan gelişimini desteklemek amacıyla profilaktik veya kan tahliline göre planlanır.",
        "Doz mutlaka bebek kilosuna göre doktor tarafından belirlenmelidir. Kalsiyum/süt ürünleriyle aynı anda değil, doktorun önerdiği saatte verilmesi emilimi artırır.",
        "Demir Damlası"
    },
    {
        "sup_probiotic",
        "Probiyotik Damla",
        "Doktor endikasyonuna göre",
        "İsteğe Bağlı · Doktor Önerisiyle",
        "İnfantil kolik (gaz sancısı), antibiyotik kullanımı sonrası veya ishal dönemlerinde bağırsak florasını desteklemek için önerilebilir.",
        "Her bebeğin rutin ihtiyacı değildir; özellikle prematüre veya bağışıklık hassasiyeti olan bebeklerde mutlaka çocuk doktoru onayıyla başlanmalıdır.",
        "Probiyotik Damla"
    },
    {
        "sup_omega3",
        "Omega-3 / DHA Desteği",
        "Ek gıda sonrası (6–12+ ay)",
        "Doktor Önerisiyle",
        "Beyin ve retina gelişimini destekler; düzenli balık tüketiminin olmadığı durumlarda doktor tarafından değerlendirilebilir.",
        "Bebeklere uygun saflıkta ve A/D vitamini çakışması yapmayan formülasyon için çocuk doktoruna danışın.",
        "Omega-3 / DHA"
    },
    {
        "sup_saline",
        "İzotonik Serum Fizyolojik",
        "0+ ay (İlaçsız Destek)",
        "Güvenli Günlük Destek",
        "Burun tıkanıklığında mukusu yumuşatır, bebeğin daha rahat nefes almasına ve emmesine yardımcı olur.",
        "İlaç içermez; tek kullanımlık flakon veya bebeklere uygun izotonik sprey tercih edin. Aspiratörü nazik ve aşırıya kaçmadan kullanın.",
        "Serum Fizyolojik"
    },
    {
        "sup_ors",
        "Oral Rehidratasyon Sıvısı (ORS)",
        "İshal / kusma durumunda",
        "Doktor Yönlendirmesiyle",
        "İshal ve kusma sırasında kaybedilen su ve elektrolitleri güvenli biçimde yerine koyarak dehidrasyonu önlemeye yardımcı olur.",
        "Hazırlama oranı ve verilecek miktar yaşa/kiloya göre doktor veya eczacı tarifine tam uyarak hazırlanmalıdır.",
        "ORS Sıvı Desteği"
    }
};

// T.C. Sağlık Bakanlığı Çocukluk Çağı Aşı Takvimi Özeti (0-24 ay)
constexpr VaccineTemplate kVaccines[] = {
    {"vac_hepB_1", 0, "Hepatit B (1. Doz)", "Doğumda"},
    {"vac_hepB_2", 1, "Hepatit B (2. Doz)", "1. Ay"},
    {"vac_bcg", 2, "BCG (Verem)", "2. Ay"},
    {"vac_dabtipa_1", 2, "DaBT-İPA-Hib (Karma 1. Doz)", "2. Ay"},
    {"vac_kpa_1", 2, "KPA (Pnömokok 1. Doz)", "2. Ay"},
    {"vac_dabtipa_2", 4, "DaBT-İPA-Hib (Karma 2. Doz)", "4. Ay"},
    {"vac_kpa_2", 4, "KPA (Pnömokok 2. Doz)", "4. Ay"},
    {"vac_hepB_3", 6, "Hepatit B (3. Doz)", "6. Ay"},
    {"vac_dabtipa_3", 6, "DaBT-İPA-Hib (Karma 3. Doz)", "6. Ay"},
    {"vac_opa_1", 6, "OPA (Çocuk Felci 1. Doz)", "6. Ay"},
    {"vac_kkk_ek", 9, "KKK (Ek Doz — Kızamık/Kızamıkçık/Kabakulak)", "9. Ay"},
    {"vac_kpa_r", 12, "KPA (Pekiştirme Dozu)", "12. Ay"},
    {"vac_kkk_1", 12, "KKK (1. Doz)", "12. Ay"},
    {"vac_sucicegi", 12, "Suçiçeği (1. Doz)", "12. Ay"},
    {"vac_dabtipa_r", 18, "DaBT-İPA-Hib (Pekiştirme)", "18. Ay"},
    {"vac_opa_2", 18, "OPA (2. Doz)", "18. Ay"},
    {"vac_hepA_1", 18, "Hepatit A (1. Doz)", "18. Ay"},
    {"vac_hepA_2", 24, "Hepatit A (2. Doz)", "24. Ay"}
};

struct WhoBand {
    int month;
    double p3;
    double p15;
    double p50;
    double p85;
    double p97;
};

// WHO Child Growth Standards (0-24 months, representative anchor points)
constexpr WhoBand kWhoWeightBoys[] = {
    {0, 2.5, 2.9, 3.3, 3.9, 4.3},
    {3, 5.1, 5.7, 6.4, 7.2, 7.9},
    {6, 6.4, 7.1, 7.9, 8.8, 9.7},
    {9, 7.2, 8.0, 8.9, 9.9, 10.9},
    {12, 7.8, 8.6, 9.6, 10.8, 11.8},
    {18, 8.9, 9.8, 10.9, 12.2, 13.5},
    {24, 9.8, 10.8, 12.2, 13.6, 15.1}
};

constexpr WhoBand kWhoWeightGirls[] = {
    {0, 2.4, 2.8, 3.2, 3.7, 4.2},
    {3, 4.6, 5.2, 5.8, 6.6, 7.4},
    {6, 5.8, 6.5, 7.3, 8.2, 9.2},
    {9, 6.6, 7.3, 8.2, 9.3, 10.4},
    {12, 7.1, 7.9, 8.9, 10.1, 11.3},
    {18, 8.2, 9.1, 10.2, 11.6, 13.0},
    {24, 9.2, 10.2, 11.5, 13.0, 14.6}
};

constexpr WhoBand kWhoHeightBoys[] = {
    {0, 46.3, 48.0, 49.9, 51.8, 53.4},
    {3, 57.6, 59.4, 61.4, 63.5, 65.3},
    {6, 63.6, 65.5, 67.6, 69.8, 71.6},
    {9, 67.7, 69.7, 72.0, 74.2, 76.2},
    {12, 71.3, 73.4, 75.7, 78.1, 80.2},
    {18, 77.2, 79.6, 82.3, 85.0, 87.3},
    {24, 82.1, 84.8, 87.8, 90.9, 93.6}
};

constexpr WhoBand kWhoHeightGirls[] = {
    {0, 45.6, 47.3, 49.1, 51.0, 52.7},
    {3, 55.8, 57.7, 59.8, 61.9, 63.8},
    {6, 61.5, 63.5, 65.7, 68.0, 70.0},
    {9, 65.6, 67.7, 70.1, 72.6, 74.7},
    {12, 69.2, 71.4, 74.0, 76.6, 78.9},
    {18, 75.2, 77.7, 80.7, 83.6, 86.2},
    {24, 80.3, 83.2, 86.4, 89.6, 92.5}
};

template <size_t N>
WhoBand interpolateBand(const WhoBand (&table)[N], double ageMonths)
{
    const double clamped = std::clamp(ageMonths, 0.0, 24.0);
    for (size_t i = 0; i + 1 < N; ++i) {
        if (clamped >= table[i].month && clamped <= table[i + 1].month) {
            const double span = static_cast<double>(table[i + 1].month - table[i].month);
            const double t = (span > 0.0) ? ((clamped - table[i].month) / span) : 0.0;
            auto lerp = [t](double a, double b) { return a + (b - a) * t; };
            return WhoBand{
                static_cast<int>(std::round(clamped)),
                lerp(table[i].p3, table[i + 1].p3),
                lerp(table[i].p15, table[i + 1].p15),
                lerp(table[i].p50, table[i + 1].p50),
                lerp(table[i].p85, table[i + 1].p85),
                lerp(table[i].p97, table[i + 1].p97)
            };
        }
    }
    return table[N - 1];
}

QString classifyWhoBand(const WhoBand &b, double value)
{
    if (value <= 0.0) return QStringLiteral("—");
    if (value < b.p3) return QStringLiteral("< P3 (Düşük)");
    if (value < b.p15) return QStringLiteral("P3 – P15 (Alt Normal)");
    if (value < b.p50) return QStringLiteral("P15 – P50 (Normal)");
    if (value < b.p85) return QStringLiteral("P50 – P85 (Normal)");
    if (value <= b.p97) return QStringLiteral("P85 – P97 (Üst Normal)");
    return QStringLiteral("> P97 (Yüksek)");
}

QString normalizeLocalPath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

QString formatDurationHuman(int minutes)
{
    if (minutes <= 0) return QStringLiteral("0 dk");
    const int h = minutes / 60;
    const int m = minutes % 60;
    if (h == 0) return QStringLiteral("%1 dk").arg(m);
    if (m == 0) return QStringLiteral("%1 sa").arg(h);
    return QStringLiteral("%1 sa %2 dk").arg(h).arg(m);
}

QString formatElapsedAgo(const QDateTime &utcTime)
{
    if (!utcTime.isValid()) return QStringLiteral("Kayıt yok");
    const qint64 mins = utcTime.secsTo(QDateTime::currentDateTimeUtc()) / 60;
    if (mins < 1) return QStringLiteral("Az önce");
    if (mins < 60) return QStringLiteral("%1 dk önce").arg(mins);
    const qint64 hours = mins / 60;
    const qint64 rem = mins % 60;
    if (hours < 24) {
        return rem > 0
            ? QStringLiteral("%1 sa %2 dk önce").arg(hours).arg(rem)
            : QStringLiteral("%1 sa önce").arg(hours);
    }
    return QStringLiteral("%1 gün önce").arg(hours / 24);
}

QString subtypeDisplayName(const QString &category, const QString &subtype, const QString &side)
{
    if (category == QStringLiteral("feeding")) {
        if (subtype == QStringLiteral("breast")) {
            const QString s = (side == QStringLiteral("left"))
                ? QStringLiteral("Sol")
                : (side == QStringLiteral("right") ? QStringLiteral("Sağ") : QStringLiteral("Her İki"));
            return QStringLiteral("Emzirme (%1)").arg(s);
        }
        if (subtype == QStringLiteral("bottle_breastmilk")) return QStringLiteral("Biberon (Anne Sütü)");
        if (subtype == QStringLiteral("bottle_formula")) return QStringLiteral("Biberon (Mama)");
        if (subtype == QStringLiteral("solid")) return QStringLiteral("Ek Gıda");
        return QStringLiteral("Beslenme");
    }
    if (category == QStringLiteral("sleep")) {
        return subtype == QStringLiteral("night") ? QStringLiteral("Gece Uykusu") : QStringLiteral("Gündüz Uykusu");
    }
    if (category == QStringLiteral("diaper")) {
        if (subtype == QStringLiteral("wet")) return QStringLiteral("Islak Bez");
        if (subtype == QStringLiteral("dirty")) return QStringLiteral("Kirli Bez");
        return QStringLiteral("Karışık Bez");
    }
    if (subtype == QStringLiteral("bath")) return QStringLiteral("Banyo");
    if (subtype == QStringLiteral("nails")) return QStringLiteral("Tırnak Bakımı");
    if (subtype == QStringLiteral("tummy_time")) return QStringLiteral("Karın Üstü (Tummy Time)");
    if (subtype == QStringLiteral("vitamin_d")) return QStringLiteral("D Vitamini");
    if (subtype == QStringLiteral("medication")) return QStringLiteral("İlaç / Takviye");
    if (subtype == QStringLiteral("fever")) return QStringLiteral("Ateş Ölçümü");
    return QStringLiteral("Bakım");
}

} // namespace

BabyCareEngine::BabyCareEngine(const QString &customStorageDir, QObject *parent)
    : QObject(parent)
{
    if (!customStorageDir.trimmed().isEmpty()) {
        m_storageDir = customStorageDir.trimmed();
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_storageDir = QDir(base).filePath(QStringLiteral("zethropol/baby-care"));
    }
    QDir().mkpath(m_storageDir);
    m_storageFilePath = QDir(m_storageDir).filePath(QStringLiteral("babycare.json"));

    m_caregivers = {
        QStringLiteral("Anne"),
        QStringLiteral("Baba"),
        QStringLiteral("Anneanne"),
        QStringLiteral("Babaanne"),
        QStringLiteral("Bakıcı")
    };
    m_activeCaregiver = QStringLiteral("Anne");
    m_deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces).left(12);

    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &BabyCareEngine::timerChanged);

    loadFromDisk();
    ensureDefaultProfile();
    setStatus(QStringLiteral("BabyCare hazır — tüm veriler yerelde saklanır."));
}

void BabyCareEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusChanged();
}

void BabyCareEngine::setNightMode(bool enabled)
{
    if (m_nightMode == enabled) return;
    m_nightMode = enabled;
    saveToDisk();
    emit uiStateChanged();
}

void BabyCareEngine::setActiveCaregiver(const QString &name)
{
    const QString cleaned = name.trimmed();
    if (cleaned.isEmpty() || m_activeCaregiver == cleaned) return;
    if (!m_caregivers.contains(cleaned)) {
        m_caregivers.append(cleaned);
    }
    m_activeCaregiver = cleaned;
    saveToDisk();
    setStatus(QStringLiteral("Aktif bakım veren: %1").arg(cleaned));
    emit dataChanged();
}

bool BabyCareEngine::addCaregiver(const QString &name)
{
    const QString cleaned = name.trimmed();
    if (cleaned.isEmpty()) return false;
    if (!m_caregivers.contains(cleaned)) {
        m_caregivers.append(cleaned);
    }
    m_activeCaregiver = cleaned;
    saveToDisk();
    setStatus(QStringLiteral("Bakım veren eklendi: %1").arg(cleaned));
    emit dataChanged();
    return true;
}

void BabyCareEngine::ensureDefaultProfile()
{
    bool hasAlive = false;
    for (const auto &b : m_babies) {
        if (!b.deleted) {
            hasAlive = true;
            if (m_activeBabyId.isEmpty()) {
                m_activeBabyId = b.id;
            }
            break;
        }
    }
    if (!hasAlive) {
        BabyProfile def;
        def.id = QStringLiteral("baby-default");
        def.name = QStringLiteral("Bebeğim");
        def.birthDateIso = QDate::currentDate().addMonths(-3).toString(Qt::ISODate);
        def.sex = QStringLiteral("boy");
        def.bloodType = QStringLiteral("Belirtilmedi");
        def.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
        m_babies.append(def);
        m_activeBabyId = def.id;
        saveToDisk();
    }
}

const BabyCareEngine::BabyProfile *BabyCareEngine::findActiveBaby() const
{
    for (const auto &b : m_babies) {
        if (!b.deleted && b.id == m_activeBabyId) return &b;
    }
    for (const auto &b : m_babies) {
        if (!b.deleted) return &b;
    }
    return nullptr;
}

BabyCareEngine::BabyProfile *BabyCareEngine::findBabyMutable(const QString &babyId)
{
    for (auto &b : m_babies) {
        if (!b.deleted && b.id == babyId) return &b;
    }
    return nullptr;
}

double BabyCareEngine::activeBabyAgeMonths() const
{
    const BabyProfile *b = findActiveBaby();
    if (!b) return 0.0;
    const QDate birth = QDate::fromString(b->birthDateIso, Qt::ISODate);
    if (!birth.isValid()) return 0.0;
    const qint64 days = birth.daysTo(QDate::currentDate());
    return std::max(0.0, static_cast<double>(days) / 30.4375);
}

QString BabyCareEngine::recommendedWakeWindowForMonths(double months) const
{
    if (months < 1.5) return QStringLiteral("45 – 60 dk");
    if (months < 3.0) return QStringLiteral("60 – 90 dk");
    if (months < 5.0) return QStringLiteral("1.5 – 2 sa");
    if (months < 8.0) return QStringLiteral("2 – 3 sa");
    if (months < 12.0) return QStringLiteral("3 – 4 sa");
    if (months < 18.0) return QStringLiteral("4 – 5 sa");
    return QStringLiteral("5 – 6 sa");
}

QString BabyCareEngine::formatAgeLabel(const QString &birthDateIso,
                                       const QString &dueDateIso,
                                       const QDate &referenceDate)
{
    const QDate birth = QDate::fromString(birthDateIso, Qt::ISODate);
    if (!birth.isValid()) return QStringLiteral("Doğum tarihi belirtilmedi");

    const qint64 days = std::max<qint64>(0, birth.daysTo(referenceDate));
    auto fmtDays = [](qint64 d) -> QString {
        if (d < 28) {
            return QStringLiteral("%1 günlük").arg(d);
        }
        const int months = static_cast<int>(d / 30);
        const int remWeeks = static_cast<int>((d % 30) / 7);
        if (months < 12) {
            return remWeeks > 0
                ? QStringLiteral("%1 ay %2 hafta").arg(months).arg(remWeeks)
                : QStringLiteral("%1 aylık").arg(months);
        }
        const int years = months / 12;
        const int remMonths = months % 12;
        return remMonths > 0
            ? QStringLiteral("%1 yaş %2 ay").arg(years).arg(remMonths)
            : QStringLiteral("%1 yaş").arg(years);
    };

    QString label = fmtDays(days);

    // Preterm corrected age if dueDate is at least 21 days after birthDate and baby < 24 months
    const QDate due = QDate::fromString(dueDateIso.trimmed(), Qt::ISODate);
    if (due.isValid() && birth.daysTo(due) >= 21 && days < 730) {
        const qint64 corrDays = std::max<qint64>(0, due.daysTo(referenceDate));
        label += QStringLiteral(" (Düzeltilmiş: %1)").arg(fmtDays(corrDays));
    }
    return label;
}

QVariantList BabyCareEngine::babies() const
{
    QVariantList out;
    for (const auto &b : m_babies) {
        if (b.deleted) continue;
        QVariantMap m;
        m.insert(QStringLiteral("id"), b.id);
        m.insert(QStringLiteral("name"), b.name);
        m.insert(QStringLiteral("birthDate"), b.birthDateIso);
        m.insert(QStringLiteral("dueDate"), b.dueDateIso);
        m.insert(QStringLiteral("sex"), b.sex);
        m.insert(QStringLiteral("bloodType"), b.bloodType);
        m.insert(QStringLiteral("allergies"), b.allergies);
        m.insert(QStringLiteral("doctorNotes"), b.doctorNotes);
        m.insert(QStringLiteral("ageLabel"), formatAgeLabel(b.birthDateIso, b.dueDateIso));
        out.append(m);
    }
    return out;
}

QVariantMap BabyCareEngine::activeBaby() const
{
    const BabyProfile *b = findActiveBaby();
    if (!b) return {};
    QVariantMap m;
    m.insert(QStringLiteral("id"), b->id);
    m.insert(QStringLiteral("name"), b->name);
    m.insert(QStringLiteral("birthDate"), b->birthDateIso);
    m.insert(QStringLiteral("dueDate"), b->dueDateIso);
    m.insert(QStringLiteral("sex"), b->sex);
    m.insert(QStringLiteral("bloodType"), b->bloodType);
    m.insert(QStringLiteral("allergies"), b->allergies);
    m.insert(QStringLiteral("doctorNotes"), b->doctorNotes);
    m.insert(QStringLiteral("ageLabel"), formatAgeLabel(b->birthDateIso, b->dueDateIso));
    return m;
}

QString BabyCareEngine::activeBabyAgeLabel() const
{
    const BabyProfile *b = findActiveBaby();
    if (!b) return QStringLiteral("—");
    return formatAgeLabel(b->birthDateIso, b->dueDateIso);
}

QString BabyCareEngine::addBabyProfile(const QString &name,
                                       const QString &birthDateIso,
                                       const QString &dueDateIso,
                                       const QString &sex,
                                       const QString &bloodType,
                                       const QString &allergies,
                                       const QString &doctorNotes)
{
    const QString cleanedName = name.trimmed();
    if (cleanedName.isEmpty()) {
        setStatus(QStringLiteral("Bebek adı boş olamaz."));
        return {};
    }
    BabyProfile b;
    b.id = QStringLiteral("baby-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    b.name = cleanedName;
    b.birthDateIso = QDate::fromString(birthDateIso.trimmed(), Qt::ISODate).isValid()
        ? birthDateIso.trimmed()
        : QDate::currentDate().toString(Qt::ISODate);
    b.dueDateIso = QDate::fromString(dueDateIso.trimmed(), Qt::ISODate).isValid()
        ? dueDateIso.trimmed()
        : QString();
    b.sex = (sex.trimmed().toLower() == QStringLiteral("girl")) ? QStringLiteral("girl") : QStringLiteral("boy");
    b.bloodType = bloodType.trimmed().isEmpty() ? QStringLiteral("Belirtilmedi") : bloodType.trimmed();
    b.allergies = allergies.trimmed();
    b.doctorNotes = doctorNotes.trimmed();
    b.updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    m_babies.append(b);
    m_activeBabyId = b.id;
    saveToDisk();
    setStatus(QStringLiteral("Bebek profili eklendi: %1").arg(b.name));
    emit dataChanged();
    return b.id;
}

bool BabyCareEngine::updateBabyProfile(const QString &babyId,
                                       const QString &name,
                                       const QString &birthDateIso,
                                       const QString &dueDateIso,
                                       const QString &sex,
                                       const QString &bloodType,
                                       const QString &allergies,
                                       const QString &doctorNotes)
{
    BabyProfile *b = findBabyMutable(babyId);
    if (!b) return false;
    if (!name.trimmed().isEmpty()) b->name = name.trimmed();
    if (QDate::fromString(birthDateIso.trimmed(), Qt::ISODate).isValid()) {
        b->birthDateIso = birthDateIso.trimmed();
    }
    b->dueDateIso = QDate::fromString(dueDateIso.trimmed(), Qt::ISODate).isValid()
        ? dueDateIso.trimmed()
        : QString();
    b->sex = (sex.trimmed().toLower() == QStringLiteral("girl")) ? QStringLiteral("girl") : QStringLiteral("boy");
    b->bloodType = bloodType.trimmed().isEmpty() ? QStringLiteral("Belirtilmedi") : bloodType.trimmed();
    b->allergies = allergies.trimmed();
    b->doctorNotes = doctorNotes.trimmed();
    b->updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    saveToDisk();
    setStatus(QStringLiteral("Profil güncellendi: %1").arg(b->name));
    emit dataChanged();
    return true;
}

bool BabyCareEngine::selectBaby(const QString &babyId)
{
    if (!findBabyMutable(babyId)) return false;
    m_activeBabyId = babyId;
    saveToDisk();
    emit dataChanged();
    return true;
}

bool BabyCareEngine::deleteBabyProfile(const QString &babyId)
{
    int aliveCount = 0;
    for (const auto &b : m_babies) {
        if (!b.deleted) ++aliveCount;
    }
    if (aliveCount <= 1) {
        setStatus(QStringLiteral("En az bir bebek profili bulunmalıdır."));
        return false;
    }
    BabyProfile *b = findBabyMutable(babyId);
    if (!b) return false;
    b->deleted = true;
    b->updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    if (m_activeBabyId == babyId) {
        m_activeBabyId.clear();
        ensureDefaultProfile();
    }
    saveToDisk();
    setStatus(QStringLiteral("Profil kaldırıldı."));
    emit dataChanged();
    return true;
}

// --- Live Timers ---

void BabyCareEngine::startFeedingTimer(const QString &side)
{
    m_feedingTimerRunning = true;
    m_feedingTimerSide = (side == QStringLiteral("right")) ? QStringLiteral("right") : QStringLiteral("left");
    m_feedingStartedAt = QDateTime::currentDateTimeUtc();
    if (!m_tickTimer.isActive()) m_tickTimer.start();
    setStatus(QStringLiteral("Emzirme sayacı başlatıldı (%1).").arg(m_feedingTimerSide == QStringLiteral("left") ? QStringLiteral("Sol") : QStringLiteral("Sağ")));
    emit timerChanged();
}

bool BabyCareEngine::stopAndSaveFeedingTimer(const QString &notes)
{
    if (!m_feedingTimerRunning) return false;
    const qint64 secs = std::max<qint64>(60, m_feedingStartedAt.secsTo(QDateTime::currentDateTimeUtc()));
    const int mins = static_cast<int>((secs + 30) / 60);
    m_feedingTimerRunning = false;
    if (!m_sleepTimerRunning) m_tickTimer.stop();
    emit timerChanged();
    return !logFeeding(QStringLiteral("breast"), m_feedingTimerSide, 0, mins, QString(), notes).isEmpty();
}

void BabyCareEngine::cancelFeedingTimer()
{
    m_feedingTimerRunning = false;
    if (!m_sleepTimerRunning) m_tickTimer.stop();
    emit timerChanged();
}

QString BabyCareEngine::feedingTimerElapsedText() const
{
    if (!m_feedingTimerRunning || !m_feedingStartedAt.isValid()) return QStringLiteral("00:00");
    const qint64 secs = std::max<qint64>(0, m_feedingStartedAt.secsTo(QDateTime::currentDateTimeUtc()));
    return QStringLiteral("%1:%2")
        .arg(secs / 60, 2, 10, QLatin1Char('0'))
        .arg(secs % 60, 2, 10, QLatin1Char('0'));
}

void BabyCareEngine::startSleepTimer()
{
    m_sleepTimerRunning = true;
    m_sleepStartedAt = QDateTime::currentDateTimeUtc();
    if (!m_tickTimer.isActive()) m_tickTimer.start();
    setStatus(QStringLiteral("Uyku sayacı başlatıldı."));
    emit timerChanged();
}

bool BabyCareEngine::stopAndSaveSleepTimer(const QString &sleepType, const QString &notes)
{
    if (!m_sleepTimerRunning) return false;
    const qint64 secs = std::max<qint64>(60, m_sleepStartedAt.secsTo(QDateTime::currentDateTimeUtc()));
    const int mins = static_cast<int>((secs + 30) / 60);
    m_sleepTimerRunning = false;
    if (!m_feedingTimerRunning) m_tickTimer.stop();
    emit timerChanged();
    return !logSleep(sleepType, mins, notes).isEmpty();
}

void BabyCareEngine::cancelSleepTimer()
{
    m_sleepTimerRunning = false;
    if (!m_feedingTimerRunning) m_tickTimer.stop();
    emit timerChanged();
}

QString BabyCareEngine::sleepTimerElapsedText() const
{
    if (!m_sleepTimerRunning || !m_sleepStartedAt.isValid()) return QStringLiteral("00:00");
    const qint64 secs = std::max<qint64>(0, m_sleepStartedAt.secsTo(QDateTime::currentDateTimeUtc()));
    const qint64 h = secs / 3600;
    const qint64 m = (secs % 3600) / 60;
    const qint64 s = secs % 60;
    if (h > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(h, 2, 10, QLatin1Char('0'))
            .arg(m, 2, 10, QLatin1Char('0'))
            .arg(s, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(s, 2, 10, QLatin1Char('0'));
}

// --- Event Logging ---

QString BabyCareEngine::logFeeding(const QString &mode,
                                   const QString &side,
                                   int amountMl,
                                   int durationMinutes,
                                   const QString &foodNote,
                                   const QString &notes)
{
    CareEvent ev;
    ev.id = QStringLiteral("ev-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.babyId = m_activeBabyId;
    ev.category = QStringLiteral("feeding");
    ev.subtype = mode.trimmed().isEmpty() ? QStringLiteral("bottle_formula") : mode.trimmed();
    ev.side = side.trimmed();
    ev.amountMl = std::max(0, amountMl);
    ev.durationMinutes = std::max(0, durationMinutes);
    ev.detail = foodNote.trimmed();
    ev.notes = notes.trimmed();
    ev.caregiver = m_activeCaregiver;
    ev.deviceId = m_deviceId;
    ev.timestampIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    ev.updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    m_events.append(ev);
    saveToDisk();
    setStatus(QStringLiteral("%1 kaydedildi (%2).").arg(subtypeDisplayName(ev.category, ev.subtype, ev.side), ev.caregiver));
    emit dataChanged();
    return ev.id;
}

QString BabyCareEngine::logSleep(const QString &sleepType, int durationMinutes, const QString &notes)
{
    CareEvent ev;
    ev.id = QStringLiteral("ev-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.babyId = m_activeBabyId;
    ev.category = QStringLiteral("sleep");
    ev.subtype = (sleepType == QStringLiteral("night")) ? QStringLiteral("night") : QStringLiteral("nap");
    ev.durationMinutes = std::max(1, durationMinutes);
    ev.notes = notes.trimmed();
    ev.caregiver = m_activeCaregiver;
    ev.deviceId = m_deviceId;
    ev.timestampIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    ev.updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    m_events.append(ev);
    saveToDisk();
    setStatus(QStringLiteral("%1 (%2) kaydedildi.")
                  .arg(subtypeDisplayName(ev.category, ev.subtype, QString()), formatDurationHuman(ev.durationMinutes)));
    emit dataChanged();
    return ev.id;
}

QString BabyCareEngine::logDiaper(const QString &kind, const QString &colorNote, const QString &notes)
{
    CareEvent ev;
    ev.id = QStringLiteral("ev-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.babyId = m_activeBabyId;
    ev.category = QStringLiteral("diaper");
    ev.subtype = (kind == QStringLiteral("dirty") || kind == QStringLiteral("mixed")) ? kind : QStringLiteral("wet");
    ev.detail = colorNote.trimmed();
    ev.notes = notes.trimmed();
    ev.caregiver = m_activeCaregiver;
    ev.deviceId = m_deviceId;
    ev.timestampIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    ev.updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    m_events.append(ev);
    saveToDisk();
    setStatus(QStringLiteral("%1 kaydedildi (%2).").arg(subtypeDisplayName(ev.category, ev.subtype, QString()), ev.caregiver));
    emit dataChanged();
    return ev.id;
}

QString BabyCareEngine::logCareRoutine(const QString &kind, const QString &detail, double valueNum, const QString &notes)
{
    const QString cleanedKind = kind.trimmed().isEmpty() ? QStringLiteral("bath") : kind.trimmed();
    const QString warn = checkDoubleDoseWarning(cleanedKind, detail);

    CareEvent ev;
    ev.id = QStringLiteral("ev-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    ev.babyId = m_activeBabyId;
    ev.category = QStringLiteral("care");
    ev.subtype = cleanedKind;
    ev.detail = detail.trimmed();
    ev.valueNum = valueNum;
    ev.notes = notes.trimmed();
    ev.caregiver = m_activeCaregiver;
    ev.deviceId = m_deviceId;
    ev.timestampIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    ev.updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    m_events.append(ev);
    saveToDisk();
    if (!warn.isEmpty()) {
        setStatus(QStringLiteral("Kayıt eklendi — DİKKAT: %1").arg(warn));
    } else {
        setStatus(QStringLiteral("%1 kaydedildi (%2).").arg(subtypeDisplayName(ev.category, ev.subtype, QString()), ev.caregiver));
    }
    emit dataChanged();
    return ev.id;
}

bool BabyCareEngine::deleteEvent(const QString &eventId)
{
    for (auto &ev : m_events) {
        if (ev.id == eventId && !ev.deleted) {
            ev.deleted = true;
            ev.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
            saveToDisk();
            setStatus(QStringLiteral("Kayıt silindi."));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QString BabyCareEngine::checkDoubleDoseWarning(const QString &kind, const QString &detail) const
{
    if (kind != QStringLiteral("vitamin_d") && kind != QStringLiteral("medication")) {
        return {};
    }
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const QDate todayLocal = QDate::currentDate();
    const QString targetDetail = detail.trimmed().toLower();

    for (auto it = m_events.crbegin(); it != m_events.crend(); ++it) {
        if (it->deleted || it->babyId != m_activeBabyId || it->category != QStringLiteral("care")) continue;
        if (it->subtype != kind) continue;
        const QDateTime ts = QDateTime::fromString(it->timestampIso, Qt::ISODate);
        if (!ts.isValid()) continue;

        if (kind == QStringLiteral("vitamin_d")) {
            if (ts.toLocalTime().date() == todayLocal) {
                return QStringLiteral("Bugün %1 saatinde (%2 tarafından) zaten D Vitamini verildi!")
                    .arg(ts.toLocalTime().toString(QStringLiteral("HH:mm")), it->caregiver);
            }
        } else if (kind == QStringLiteral("medication")) {
            const bool sameMed = targetDetail.isEmpty() || it->detail.trimmed().toLower() == targetDetail;
            if (sameMed && ts.secsTo(nowUtc) < 6 * 3600 && ts.secsTo(nowUtc) >= 0) {
                return QStringLiteral("Son 6 saat içinde (%1 — %2) '%3' dozu zaten kaydedilmiş!")
                    .arg(ts.toLocalTime().toString(QStringLiteral("HH:mm")),
                         it->caregiver,
                         it->detail.isEmpty() ? QStringLiteral("İlaç") : it->detail);
            }
        }
    }
    return {};
}

QString BabyCareEngine::doubleDoseWarning() const
{
    const QString vitWarn = checkDoubleDoseWarning(QStringLiteral("vitamin_d"), QString());
    if (!vitWarn.isEmpty()) return vitWarn;
    return checkDoubleDoseWarning(QStringLiteral("medication"), QString());
}

// --- Growth, Milestones, Vaccines ---

QString BabyCareEngine::addGrowthRecord(const QString &dateIso,
                                        double weightKg,
                                        double heightCm,
                                        double headCm,
                                        const QString &notes)
{
    if (weightKg <= 0.0 && heightCm <= 0.0 && headCm <= 0.0) {
        setStatus(QStringLiteral("En az bir ölçüm değeri (kilo, boy veya baş çevresi) girilmelidir."));
        return {};
    }
    GrowthRecord r;
    r.id = QStringLiteral("gr-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    r.babyId = m_activeBabyId;
    r.dateIso = QDate::fromString(dateIso.trimmed(), Qt::ISODate).isValid()
        ? dateIso.trimmed()
        : QDate::currentDate().toString(Qt::ISODate);
    r.weightKg = std::max(0.0, weightKg);
    r.heightCm = std::max(0.0, heightCm);
    r.headCm = std::max(0.0, headCm);
    r.notes = notes.trimmed();
    r.caregiver = m_activeCaregiver;
    r.updatedAtMs = QDateTime::currentMSecsSinceEpoch();

    m_growthRecords.append(r);
    saveToDisk();
    setStatus(QStringLiteral("Büyüme ölçümü kaydedildi."));
    emit dataChanged();
    return r.id;
}

bool BabyCareEngine::toggleMilestone(const QString &milestoneId, const QString &note)
{
    const QString key = m_activeBabyId + QStringLiteral(":") + milestoneId;
    for (auto &st : m_milestoneStates) {
        if (st.key == key) {
            st.done = !st.done;
            st.dateIso = st.done ? QDate::currentDate().toString(Qt::ISODate) : QString();
            if (!note.trimmed().isEmpty()) st.note = note.trimmed();
            st.caregiver = m_activeCaregiver;
            st.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    StateEntry st;
    st.key = key;
    st.babyId = m_activeBabyId;
    st.itemId = milestoneId;
    st.done = true;
    st.dateIso = QDate::currentDate().toString(Qt::ISODate);
    st.note = note.trimmed();
    st.caregiver = m_activeCaregiver;
    st.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    m_milestoneStates.append(st);
    saveToDisk();
    emit dataChanged();
    return true;
}

bool BabyCareEngine::toggleVaccine(const QString &vaccineId, const QString &note)
{
    const QString key = m_activeBabyId + QStringLiteral(":") + vaccineId;
    for (auto &st : m_vaccineStates) {
        if (st.key == key) {
            st.done = !st.done;
            st.dateIso = st.done ? QDate::currentDate().toString(Qt::ISODate) : QString();
            if (!note.trimmed().isEmpty()) st.note = note.trimmed();
            st.caregiver = m_activeCaregiver;
            st.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    StateEntry st;
    st.key = key;
    st.babyId = m_activeBabyId;
    st.itemId = vaccineId;
    st.done = true;
    st.dateIso = QDate::currentDate().toString(Qt::ISODate);
    st.note = note.trimmed();
    st.caregiver = m_activeCaregiver;
    st.updatedAtMs = QDateTime::currentMSecsSinceEpoch();
    m_vaccineStates.append(st);
    saveToDisk();
    emit dataChanged();
    return true;
}

QString BabyCareEngine::evaluateWhoWeightPercentile(double ageMonths, const QString &sex, double weightKg)
{
    const bool isGirl = (sex.trimmed().toLower() == QStringLiteral("girl"));
    const WhoBand band = isGirl
        ? interpolateBand(kWhoWeightGirls, ageMonths)
        : interpolateBand(kWhoWeightBoys, ageMonths);
    return classifyWhoBand(band, weightKg);
}

QString BabyCareEngine::evaluateWhoHeightPercentile(double ageMonths, const QString &sex, double heightCm)
{
    const bool isGirl = (sex.trimmed().toLower() == QStringLiteral("girl"));
    const WhoBand band = isGirl
        ? interpolateBand(kWhoHeightGirls, ageMonths)
        : interpolateBand(kWhoHeightBoys, ageMonths);
    return classifyWhoBand(band, heightCm);
}

// --- Queries & Models ---

QVariantMap BabyCareEngine::todayStats() const
{
    const QDate todayLocal = QDate::currentDate();
    int feedingCount = 0;
    int bottleTotalMl = 0;
    int sleepTotalMinutes = 0;
    int wetDiapers = 0;
    int dirtyDiapers = 0;
    bool vitaminDGivenToday = false;

    QDateTime lastFeedingUtc;
    QDateTime lastSleepUtc;
    QString lastBreastSide = QStringLiteral("Belirtilmedi");

    for (const auto &ev : m_events) {
        if (ev.deleted || ev.babyId != m_activeBabyId) continue;
        const QDateTime ts = QDateTime::fromString(ev.timestampIso, Qt::ISODate);
        const bool isToday = ts.isValid() && (ts.toLocalTime().date() == todayLocal);

        if (ev.category == QStringLiteral("feeding")) {
            if (!lastFeedingUtc.isValid() || ts > lastFeedingUtc) {
                lastFeedingUtc = ts;
            }
            if (ev.subtype == QStringLiteral("breast") && !ev.side.isEmpty()) {
                lastBreastSide = (ev.side == QStringLiteral("left")) ? QStringLiteral("Sol") : QStringLiteral("Sağ");
            }
            if (isToday) {
                ++feedingCount;
                bottleTotalMl += ev.amountMl;
            }
        } else if (ev.category == QStringLiteral("sleep")) {
            if (!lastSleepUtc.isValid() || ts > lastSleepUtc) {
                lastSleepUtc = ts;
            }
            if (isToday) {
                sleepTotalMinutes += ev.durationMinutes;
            }
        } else if (ev.category == QStringLiteral("diaper") && isToday) {
            if (ev.subtype == QStringLiteral("wet")) ++wetDiapers;
            else if (ev.subtype == QStringLiteral("dirty")) ++dirtyDiapers;
            else {
                ++wetDiapers;
                ++dirtyDiapers;
            }
        } else if (ev.category == QStringLiteral("care") && ev.subtype == QStringLiteral("vitamin_d") && isToday) {
            vitaminDGivenToday = true;
        }
    }

    double latestWeight = 0.0;
    double latestHeight = 0.0;
    QString latestWeightPct = QStringLiteral("—");
    const BabyProfile *baby = findActiveBaby();
    const QString sex = baby ? baby->sex : QStringLiteral("boy");
    const double ageM = activeBabyAgeMonths();

    QList<GrowthRecord> babyGrowth;
    for (const auto &gr : m_growthRecords) {
        if (!gr.deleted && gr.babyId == m_activeBabyId) babyGrowth.append(gr);
    }
    std::sort(babyGrowth.begin(), babyGrowth.end(), [](const GrowthRecord &a, const GrowthRecord &b) {
        return a.dateIso < b.dateIso;
    });
    if (!babyGrowth.isEmpty()) {
        latestWeight = babyGrowth.last().weightKg;
        latestHeight = babyGrowth.last().heightCm;
        latestWeightPct = evaluateWhoWeightPercentile(ageM, sex, latestWeight);
    }

    QVariantMap stats;
    stats.insert(QStringLiteral("feedingCount"), feedingCount);
    stats.insert(QStringLiteral("bottleTotalMl"), bottleTotalMl);
    stats.insert(QStringLiteral("sleepTotalMinutes"), sleepTotalMinutes);
    stats.insert(QStringLiteral("sleepTotalLabel"), formatDurationHuman(sleepTotalMinutes));
    stats.insert(QStringLiteral("wetDiapers"), wetDiapers);
    stats.insert(QStringLiteral("dirtyDiapers"), dirtyDiapers);
    stats.insert(QStringLiteral("vitaminDGivenToday"), vitaminDGivenToday);
    stats.insert(QStringLiteral("lastFeedingAgo"), formatElapsedAgo(lastFeedingUtc));
    stats.insert(QStringLiteral("lastSleepAgo"), formatElapsedAgo(lastSleepUtc));
    stats.insert(QStringLiteral("lastBreastSide"), lastBreastSide);
    stats.insert(QStringLiteral("recommendedWakeWindow"), recommendedWakeWindowForMonths(ageM));
    stats.insert(QStringLiteral("latestWeight"), latestWeight);
    stats.insert(QStringLiteral("latestHeight"), latestHeight);
    stats.insert(QStringLiteral("latestWeightPercentile"), latestWeightPct);
    return stats;
}

QVariantList BabyCareEngine::buildEventList(const QString &categoryFilter, int maxItems) const
{
    QList<CareEvent> filtered;
    for (const auto &ev : m_events) {
        if (ev.deleted || ev.babyId != m_activeBabyId) continue;
        if (!categoryFilter.isEmpty() && ev.category != categoryFilter) continue;
        filtered.append(ev);
    }
    std::sort(filtered.begin(), filtered.end(), [](const auto &a, const auto &b) {
        return a.timestampIso > b.timestampIso;
    });

    QVariantList out;
    const int limit = std::min<int>(maxItems, filtered.size());
    for (int i = 0; i < limit; ++i) {
        const auto &ev = filtered[i];
        const QDateTime localTs = QDateTime::fromString(ev.timestampIso, Qt::ISODate).toLocalTime();
        QString summary;
        if (ev.category == QStringLiteral("feeding")) {
            QStringList parts;
            if (ev.amountMl > 0) parts << QStringLiteral("%1 ml").arg(ev.amountMl);
            if (ev.durationMinutes > 0) parts << formatDurationHuman(ev.durationMinutes);
            if (!ev.detail.isEmpty()) parts << ev.detail;
            summary = parts.join(QStringLiteral(" · "));
        } else if (ev.category == QStringLiteral("sleep")) {
            summary = formatDurationHuman(ev.durationMinutes);
        } else if (ev.category == QStringLiteral("diaper")) {
            summary = ev.detail.isEmpty() ? QStringLiteral("Normal") : ev.detail;
        } else {
            QStringList parts;
            if (ev.subtype == QStringLiteral("fever") && ev.valueNum > 0.0) {
                parts << QStringLiteral("%1 °C").arg(QString::number(ev.valueNum, 'f', 1));
            }
            if (!ev.detail.isEmpty()) parts << ev.detail;
            summary = parts.join(QStringLiteral(" · "));
        }
        if (!ev.notes.isEmpty()) {
            summary = summary.isEmpty() ? ev.notes : (summary + QStringLiteral(" — ") + ev.notes);
        }

        QVariantMap m;
        m.insert(QStringLiteral("id"), ev.id);
        m.insert(QStringLiteral("category"), ev.category);
        m.insert(QStringLiteral("subtype"), ev.subtype);
        m.insert(QStringLiteral("title"), subtypeDisplayName(ev.category, ev.subtype, ev.side));
        m.insert(QStringLiteral("summary"), summary);
        m.insert(QStringLiteral("caregiver"), ev.caregiver);
        m.insert(QStringLiteral("timeLabel"), localTs.isValid() ? localTs.toString(QStringLiteral("dd.MM HH:mm")) : ev.timestampIso);
        out.append(m);
    }
    return out;
}

QVariantList BabyCareEngine::recentEvents() const
{
    return buildEventList(QString(), 60);
}

QVariantList BabyCareEngine::feedingEvents() const
{
    return buildEventList(QStringLiteral("feeding"), 50);
}

QVariantList BabyCareEngine::sleepEvents() const
{
    return buildEventList(QStringLiteral("sleep"), 50);
}

QVariantList BabyCareEngine::healthEvents() const
{
    return buildEventList(QStringLiteral("care"), 50);
}

QVariantList BabyCareEngine::growthRecords() const
{
    const BabyProfile *baby = findActiveBaby();
    const QDate birth = baby ? QDate::fromString(baby->birthDateIso, Qt::ISODate) : QDate();
    const QString sex = baby ? baby->sex : QStringLiteral("boy");

    QList<GrowthRecord> filtered;
    for (const auto &r : m_growthRecords) {
        if (!r.deleted && r.babyId == m_activeBabyId) filtered.append(r);
    }
    std::sort(filtered.begin(), filtered.end(), [](const GrowthRecord &a, const GrowthRecord &b) {
        return a.dateIso > b.dateIso;
    });

    QVariantList out;
    for (const auto &r : filtered) {
        double ageM = activeBabyAgeMonths();
        if (birth.isValid()) {
            const QDate rd = QDate::fromString(r.dateIso, Qt::ISODate);
            if (rd.isValid()) ageM = std::max(0.0, static_cast<double>(birth.daysTo(rd)) / 30.4375);
        }
        QVariantMap m;
        m.insert(QStringLiteral("id"), r.id);
        m.insert(QStringLiteral("date"), r.dateIso);
        m.insert(QStringLiteral("weightKg"), r.weightKg);
        m.insert(QStringLiteral("heightCm"), r.heightCm);
        m.insert(QStringLiteral("headCm"), r.headCm);
        m.insert(QStringLiteral("weightPercentile"), evaluateWhoWeightPercentile(ageM, sex, r.weightKg));
        m.insert(QStringLiteral("heightPercentile"), evaluateWhoHeightPercentile(ageM, sex, r.heightCm));
        m.insert(QStringLiteral("notes"), r.notes);
        m.insert(QStringLiteral("caregiver"), r.caregiver);
        out.append(m);
    }
    return out;
}

QVariantList BabyCareEngine::milestones() const
{
    QVariantList out;
    for (const auto &t : kMilestones) {
        const QString id = QString::fromLatin1(t.id);
        const QString key = m_activeBabyId + QStringLiteral(":") + id;
        bool done = false;
        QString dateIso;
        QString note;
        for (const auto &st : m_milestoneStates) {
            if (st.key == key) {
                done = st.done;
                dateIso = st.dateIso;
                note = st.note;
                break;
            }
        }
        QVariantMap m;
        m.insert(QStringLiteral("id"), id);
        m.insert(QStringLiteral("rangeLabel"), QStringLiteral("%1–%2 Ay").arg(t.minMonth).arg(t.maxMonth));
        m.insert(QStringLiteral("category"), QString::fromUtf8(t.category));
        m.insert(QStringLiteral("title"), QString::fromUtf8(t.title));
        m.insert(QStringLiteral("done"), done);
        m.insert(QStringLiteral("date"), dateIso);
        m.insert(QStringLiteral("note"), note);
        out.append(m);
    }
    return out;
}

QVariantList BabyCareEngine::vaccines() const
{
    const BabyProfile *baby = findActiveBaby();
    const QDate birth = baby ? QDate::fromString(baby->birthDateIso, Qt::ISODate) : QDate::currentDate();
    const QDate today = QDate::currentDate();

    QVariantList out;
    for (const auto &t : kVaccines) {
        const QString id = QString::fromLatin1(t.id);
        const QString key = m_activeBabyId + QStringLiteral(":") + id;
        bool done = false;
        QString doneDate;
        QString note;
        for (const auto &st : m_vaccineStates) {
            if (st.key == key) {
                done = st.done;
                doneDate = st.dateIso;
                note = st.note;
                break;
            }
        }
        const QDate dueDate = birth.isValid() ? birth.addMonths(t.dueMonth) : today;
        QString status;
        if (done) {
            status = QStringLiteral("Tamamlandı");
        } else if (dueDate < today) {
            status = QStringLiteral("Gecikti");
        } else if (today.daysTo(dueDate) <= 30) {
            status = QStringLiteral("Yaklaşıyor");
        } else {
            status = QStringLiteral("Planlı");
        }

        QVariantMap m;
        m.insert(QStringLiteral("id"), id);
        m.insert(QStringLiteral("name"), QString::fromUtf8(t.name));
        m.insert(QStringLiteral("scheduleLabel"), QString::fromUtf8(t.scheduleLabel));
        m.insert(QStringLiteral("dueDate"), dueDate.toString(Qt::ISODate));
        m.insert(QStringLiteral("done"), done);
        m.insert(QStringLiteral("doneDate"), doneDate);
        m.insert(QStringLiteral("status"), status);
        m.insert(QStringLiteral("note"), note);
        out.append(m);
    }
    return out;
}

// --- Persistence & Lossless Multi-Caregiver Sync ---

QJsonObject BabyCareEngine::serializeStateToJson() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("deviceId"), m_deviceId);
    root.insert(QStringLiteral("activeBabyId"), m_activeBabyId);
    root.insert(QStringLiteral("activeCaregiver"), m_activeCaregiver);
    root.insert(QStringLiteral("sharedFolderPath"), m_sharedFolderPath);
    root.insert(QStringLiteral("nightMode"), m_nightMode);
    root.insert(QStringLiteral("exportedAtUtc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));

    QJsonArray cgArr;
    for (const auto &c : m_caregivers) cgArr.append(c);
    root.insert(QStringLiteral("caregivers"), cgArr);

    QJsonArray babiesArr;
    for (const auto &b : m_babies) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), b.id);
        o.insert(QStringLiteral("name"), b.name);
        o.insert(QStringLiteral("birthDateIso"), b.birthDateIso);
        o.insert(QStringLiteral("dueDateIso"), b.dueDateIso);
        o.insert(QStringLiteral("sex"), b.sex);
        o.insert(QStringLiteral("bloodType"), b.bloodType);
        o.insert(QStringLiteral("allergies"), b.allergies);
        o.insert(QStringLiteral("doctorNotes"), b.doctorNotes);
        o.insert(QStringLiteral("updatedAtMs"), static_cast<qint64>(b.updatedAtMs));
        o.insert(QStringLiteral("deleted"), b.deleted);
        babiesArr.append(o);
    }
    root.insert(QStringLiteral("babies"), babiesArr);

    QJsonArray evArr;
    for (const auto &ev : m_events) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), ev.id);
        o.insert(QStringLiteral("babyId"), ev.babyId);
        o.insert(QStringLiteral("category"), ev.category);
        o.insert(QStringLiteral("subtype"), ev.subtype);
        o.insert(QStringLiteral("side"), ev.side);
        o.insert(QStringLiteral("amountMl"), ev.amountMl);
        o.insert(QStringLiteral("durationMinutes"), ev.durationMinutes);
        o.insert(QStringLiteral("valueNum"), ev.valueNum);
        o.insert(QStringLiteral("detail"), ev.detail);
        o.insert(QStringLiteral("notes"), ev.notes);
        o.insert(QStringLiteral("caregiver"), ev.caregiver);
        o.insert(QStringLiteral("deviceId"), ev.deviceId);
        o.insert(QStringLiteral("timestampIso"), ev.timestampIso);
        o.insert(QStringLiteral("updatedAtMs"), static_cast<qint64>(ev.updatedAtMs));
        o.insert(QStringLiteral("deleted"), ev.deleted);
        evArr.append(o);
    }
    root.insert(QStringLiteral("events"), evArr);

    QJsonArray grArr;
    for (const auto &r : m_growthRecords) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), r.id);
        o.insert(QStringLiteral("babyId"), r.babyId);
        o.insert(QStringLiteral("dateIso"), r.dateIso);
        o.insert(QStringLiteral("weightKg"), r.weightKg);
        o.insert(QStringLiteral("heightCm"), r.heightCm);
        o.insert(QStringLiteral("headCm"), r.headCm);
        o.insert(QStringLiteral("notes"), r.notes);
        o.insert(QStringLiteral("caregiver"), r.caregiver);
        o.insert(QStringLiteral("updatedAtMs"), static_cast<qint64>(r.updatedAtMs));
        o.insert(QStringLiteral("deleted"), r.deleted);
        grArr.append(o);
    }
    root.insert(QStringLiteral("growthRecords"), grArr);

    auto writeStates = [](const QList<StateEntry> &list) {
        QJsonArray arr;
        for (const auto &s : list) {
            QJsonObject o;
            o.insert(QStringLiteral("key"), s.key);
            o.insert(QStringLiteral("babyId"), s.babyId);
            o.insert(QStringLiteral("itemId"), s.itemId);
            o.insert(QStringLiteral("done"), s.done);
            o.insert(QStringLiteral("dateIso"), s.dateIso);
            o.insert(QStringLiteral("note"), s.note);
            o.insert(QStringLiteral("caregiver"), s.caregiver);
            o.insert(QStringLiteral("updatedAtMs"), static_cast<qint64>(s.updatedAtMs));
            arr.append(o);
        }
        return arr;
    };
    root.insert(QStringLiteral("milestones"), writeStates(m_milestoneStates));
    root.insert(QStringLiteral("vaccines"), writeStates(m_vaccineStates));
    return root;
}

int BabyCareEngine::mergeStateFromJson(const QJsonObject &root)
{
    int mergedChanges = 0;

    for (const QJsonValue &v : root.value(QStringLiteral("caregivers")).toArray()) {
        const QString c = v.toString().trimmed();
        if (!c.isEmpty() && !m_caregivers.contains(c)) {
            m_caregivers.append(c);
            ++mergedChanges;
        }
    }

    for (const QJsonValue &v : root.value(QStringLiteral("babies")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) continue;
        BabyProfile incoming;
        incoming.id = id;
        incoming.name = o.value(QStringLiteral("name")).toString();
        incoming.birthDateIso = o.value(QStringLiteral("birthDateIso")).toString();
        incoming.dueDateIso = o.value(QStringLiteral("dueDateIso")).toString();
        incoming.sex = o.value(QStringLiteral("sex")).toString(QStringLiteral("boy"));
        incoming.bloodType = o.value(QStringLiteral("bloodType")).toString();
        incoming.allergies = o.value(QStringLiteral("allergies")).toString();
        incoming.doctorNotes = o.value(QStringLiteral("doctorNotes")).toString();
        incoming.updatedAtMs = static_cast<qint64>(o.value(QStringLiteral("updatedAtMs")).toDouble(0));
        incoming.deleted = o.value(QStringLiteral("deleted")).toBool(false);

        bool found = false;
        for (auto &existing : m_babies) {
            if (existing.id == id) {
                found = true;
                if (incoming.updatedAtMs > existing.updatedAtMs) {
                    existing = incoming;
                    ++mergedChanges;
                }
                break;
            }
        }
        if (!found) {
            m_babies.append(incoming);
            ++mergedChanges;
        }
    }

    for (const QJsonValue &v : root.value(QStringLiteral("events")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) continue;
        CareEvent incoming;
        incoming.id = id;
        incoming.babyId = o.value(QStringLiteral("babyId")).toString();
        incoming.category = o.value(QStringLiteral("category")).toString();
        incoming.subtype = o.value(QStringLiteral("subtype")).toString();
        incoming.side = o.value(QStringLiteral("side")).toString();
        incoming.amountMl = o.value(QStringLiteral("amountMl")).toInt(0);
        incoming.durationMinutes = o.value(QStringLiteral("durationMinutes")).toInt(0);
        incoming.valueNum = o.value(QStringLiteral("valueNum")).toDouble(0.0);
        incoming.detail = o.value(QStringLiteral("detail")).toString();
        incoming.notes = o.value(QStringLiteral("notes")).toString();
        incoming.caregiver = o.value(QStringLiteral("caregiver")).toString();
        incoming.deviceId = o.value(QStringLiteral("deviceId")).toString();
        incoming.timestampIso = o.value(QStringLiteral("timestampIso")).toString();
        incoming.updatedAtMs = static_cast<qint64>(o.value(QStringLiteral("updatedAtMs")).toDouble(0));
        incoming.deleted = o.value(QStringLiteral("deleted")).toBool(false);

        bool found = false;
        for (auto &existing : m_events) {
            if (existing.id == id) {
                found = true;
                if (incoming.updatedAtMs > existing.updatedAtMs) {
                    existing = incoming;
                    ++mergedChanges;
                }
                break;
            }
        }
        if (!found) {
            m_events.append(incoming);
            ++mergedChanges;
        }
    }

    for (const QJsonValue &v : root.value(QStringLiteral("growthRecords")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) continue;
        GrowthRecord incoming;
        incoming.id = id;
        incoming.babyId = o.value(QStringLiteral("babyId")).toString();
        incoming.dateIso = o.value(QStringLiteral("dateIso")).toString();
        incoming.weightKg = o.value(QStringLiteral("weightKg")).toDouble(0.0);
        incoming.heightCm = o.value(QStringLiteral("heightCm")).toDouble(0.0);
        incoming.headCm = o.value(QStringLiteral("headCm")).toDouble(0.0);
        incoming.notes = o.value(QStringLiteral("notes")).toString();
        incoming.caregiver = o.value(QStringLiteral("caregiver")).toString();
        incoming.updatedAtMs = static_cast<qint64>(o.value(QStringLiteral("updatedAtMs")).toDouble(0));
        incoming.deleted = o.value(QStringLiteral("deleted")).toBool(false);

        bool found = false;
        for (auto &existing : m_growthRecords) {
            if (existing.id == id) {
                found = true;
                if (incoming.updatedAtMs > existing.updatedAtMs) {
                    existing = incoming;
                    ++mergedChanges;
                }
                break;
            }
        }
        if (!found) {
            m_growthRecords.append(incoming);
            ++mergedChanges;
        }
    }

    auto mergeStateEntries = [&](const QJsonArray &arr, QList<StateEntry> &target) {
        for (const QJsonValue &v : arr) {
            const QJsonObject o = v.toObject();
            const QString key = o.value(QStringLiteral("key")).toString();
            if (key.isEmpty()) continue;
            StateEntry incoming;
            incoming.key = key;
            incoming.babyId = o.value(QStringLiteral("babyId")).toString();
            incoming.itemId = o.value(QStringLiteral("itemId")).toString();
            incoming.done = o.value(QStringLiteral("done")).toBool(false);
            incoming.dateIso = o.value(QStringLiteral("dateIso")).toString();
            incoming.note = o.value(QStringLiteral("note")).toString();
            incoming.caregiver = o.value(QStringLiteral("caregiver")).toString();
            incoming.updatedAtMs = static_cast<qint64>(o.value(QStringLiteral("updatedAtMs")).toDouble(0));

            bool found = false;
            for (auto &existing : target) {
                if (existing.key == key) {
                    found = true;
                    if (incoming.updatedAtMs > existing.updatedAtMs) {
                        existing = incoming;
                        ++mergedChanges;
                    }
                    break;
                }
            }
            if (!found) {
                target.append(incoming);
                ++mergedChanges;
            }
        }
    };
    mergeStateEntries(root.value(QStringLiteral("milestones")).toArray(), m_milestoneStates);
    mergeStateEntries(root.value(QStringLiteral("vaccines")).toArray(), m_vaccineStates);

    return mergedChanges;
}

void BabyCareEngine::loadFromDisk()
{
    QFile f(m_storageFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    const QString dev = root.value(QStringLiteral("deviceId")).toString().trimmed();
    if (!dev.isEmpty()) m_deviceId = dev;
    m_activeBabyId = root.value(QStringLiteral("activeBabyId")).toString();
    const QString cg = root.value(QStringLiteral("activeCaregiver")).toString().trimmed();
    if (!cg.isEmpty()) m_activeCaregiver = cg;
    m_sharedFolderPath = root.value(QStringLiteral("sharedFolderPath")).toString().trimmed();
    m_nightMode = root.value(QStringLiteral("nightMode")).toBool(false);

    mergeStateFromJson(root);
}

bool BabyCareEngine::saveToDisk() const
{
    QDir().mkpath(m_storageDir);
    QSaveFile f(m_storageFilePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    const QJsonDocument doc(serializeStateToJson());
    f.write(doc.toJson(QJsonDocument::Indented));
    return f.commit();
}

bool BabyCareEngine::exportSyncPackage(const QString &filePath)
{
    const QString target = normalizeLocalPath(filePath);
    if (target.isEmpty()) return false;
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) {
        setStatus(QStringLiteral("Senkronizasyon paketi yazılamadı: %1").arg(target));
        return false;
    }
    f.write(QJsonDocument(serializeStateToJson()).toJson(QJsonDocument::Indented));
    const bool ok = f.commit();
    setStatus(ok
                  ? QStringLiteral("Eşitleme paketi dışa aktarıldı: %1").arg(QFileInfo(target).fileName())
                  : QStringLiteral("Eşitleme paketi kaydedilemedi."));
    return ok;
}

int BabyCareEngine::importAndMergeSyncPackage(const QString &filePath)
{
    const QString source = normalizeLocalPath(filePath);
    QFile f(source);
    if (!f.open(QIODevice::ReadOnly)) {
        setStatus(QStringLiteral("Eşitleme dosyası okunamadı: %1").arg(source));
        return -1;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        setStatus(QStringLiteral("Geçersiz .zbc-sync dosya biçimi."));
        return -1;
    }
    const int merged = mergeStateFromJson(doc.object());
    ensureDefaultProfile();
    saveToDisk();
    setStatus(QStringLiteral("Kayıpsız birleştirme tamamlandı: %1 yeni/güncel kayıt eklendi.").arg(merged));
    emit dataChanged();
    return merged;
}

bool BabyCareEngine::setSharedFolderPath(const QString &dirPath)
{
    const QString clean = normalizeLocalPath(dirPath);
    if (clean.isEmpty()) {
        m_sharedFolderPath.clear();
        saveToDisk();
        emit dataChanged();
        return true;
    }
    QDir d(clean);
    if (!d.exists() && !QDir().mkpath(clean)) {
        setStatus(QStringLiteral("Paylaşımlı klasör oluşturulamadı: %1").arg(clean));
        return false;
    }
    m_sharedFolderPath = clean;
    saveToDisk();
    setStatus(QStringLiteral("Paylaşımlı klasör ayarlandı: %1").arg(clean));
    emit dataChanged();
    return true;
}

int BabyCareEngine::syncWithSharedFolder()
{
    if (m_sharedFolderPath.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Önce paylaşımlı bir klasör (Syncthing/Nextcloud/LAN) seçin."));
        return -1;
    }
    QDir d(m_sharedFolderPath);
    if (!d.exists()) {
        setStatus(QStringLiteral("Paylaşımlı klasör bulunamadı: %1").arg(m_sharedFolderPath));
        return -1;
    }
    int totalMerged = 0;
    const QStringList files = d.entryList({QStringLiteral("*.zbc-sync")}, QDir::Files);
    for (const QString &fname : files) {
        QFile f(d.filePath(fname));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject()) {
            totalMerged += mergeStateFromJson(doc.object());
        }
    }
    ensureDefaultProfile();
    saveToDisk();

    const QString mySyncFile = d.filePath(QStringLiteral("babycare-%1.zbc-sync").arg(m_deviceId));
    exportSyncPackage(mySyncFile);
    setStatus(QStringLiteral("Paylaşımlı klasör eşitlendi (%1 yeni/güncel kayıt).").arg(totalMerged));
    emit dataChanged();
    return totalMerged;
}

bool BabyCareEngine::exportDoctorReportHtml(const QString &filePath, int days)
{
    const QString target = normalizeLocalPath(filePath);
    if (target.isEmpty()) return false;
    const BabyProfile *baby = findActiveBaby();
    if (!baby) return false;

    const int spanDays = std::clamp(days, 1, 90);
    const QDateTime cutoffUtc = QDateTime::currentDateTimeUtc().addDays(-spanDays);

    int feedCount = 0;
    int bottleMl = 0;
    int sleepMins = 0;
    int wetCount = 0;
    int dirtyCount = 0;
    QStringList medFeverRows;

    for (const auto &ev : m_events) {
        if (ev.deleted || ev.babyId != baby->id) continue;
        const QDateTime ts = QDateTime::fromString(ev.timestampIso, Qt::ISODate);
        if (!ts.isValid() || ts < cutoffUtc) continue;

        if (ev.category == QStringLiteral("feeding")) {
            ++feedCount;
            bottleMl += ev.amountMl;
        } else if (ev.category == QStringLiteral("sleep")) {
            sleepMins += ev.durationMinutes;
        } else if (ev.category == QStringLiteral("diaper")) {
            if (ev.subtype == QStringLiteral("wet")) ++wetCount;
            else if (ev.subtype == QStringLiteral("dirty")) ++dirtyCount;
            else { ++wetCount; ++dirtyCount; }
        } else if (ev.category == QStringLiteral("care")
                   && (ev.subtype == QStringLiteral("fever") || ev.subtype == QStringLiteral("medication") || ev.subtype == QStringLiteral("vitamin_d"))) {
            const QString val = (ev.subtype == QStringLiteral("fever") && ev.valueNum > 0.0)
                ? QStringLiteral("%1 °C").arg(QString::number(ev.valueNum, 'f', 1))
                : ev.detail;
            medFeverRows << QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td></tr>")
                                .arg(ts.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
                                     subtypeDisplayName(ev.category, ev.subtype, ev.side).toHtmlEscaped(),
                                     val.toHtmlEscaped(),
                                     ev.caregiver.toHtmlEscaped());
        }
    }

    const QVariantMap stats = todayStats();
    QString html = QStringLiteral(
        "<!DOCTYPE html><html lang='tr'><head><meta charset='UTF-8'>"
        "<title>Zethropol BabyCare — Doktor Ziyaret Özeti</title>"
        "<style>"
        "body{font-family:'Noto Sans',sans-serif;color:#0B132B;margin:24px;line-height:1.5;}"
        ".hdr{background:#0B132B;color:#F0F4FF;padding:16px 20px;border-radius:10px;border-left:5px solid #00E5FF;}"
        ".hdr h1{margin:0 0 4px 0;font-size:20px;color:#00E5FF;}"
        ".grid{display:grid;grid-template-columns:repeat(3,1fr);gap:12px;margin:16px 0;}"
        ".card{border:1px solid #CBD5E1;border-radius:8px;padding:12px;background:#F8FAFC;}"
        "table{width:100%%;border-collapse:collapse;margin-top:10px;font-size:13px;}"
        "th,td{border:1px solid #CBD5E1;padding:6px 8px;text-align:left;}"
        "th{background:#EAF1FB;}"
        ".note{font-size:12px;color:#475569;margin-top:16px;}"
        "</style></head><body>"
        "<div class='hdr'><h1>Zethropol BabyCare — Doktor Ziyaret Özeti</h1>"
        "<div>%1 · %2 · Son %3 Gün · Oluşturulma: %4</div></div>"
        "<div class='grid'>"
        "<div class='card'><b>Profil</b><br>Doğum: %5<br>Kan Grubu: %6<br>Alerjiler: %7</div>"
        "<div class='card'><b>Son Büyüme (WHO)</b><br>Kilo: %8 kg (%9)<br>Boy: %10 cm</div>"
        "<div class='card'><b>Son %3 Gün Ortalaması</b><br>Beslenme: %11/gün (%12 ml/gün)<br>Uyku: %13/gün<br>Bez: %14 ıslak / %15 kirli</div>"
        "</div>"
        "<h3>Ateş, İlaç ve D Vitamini Kayıtları</h3>"
        "<table><thead><tr><th>Tarih</th><th>Tür</th><th>Değer / Detay</th><th>Bakım Veren</th></tr></thead><tbody>%16</tbody></table>"
        "<p class='note'>Bu rapor yalnızca ebeveyn kayıtlarının özetidir; tıbbi tanı niteliği taşımaz.</p>"
        "</body></html>")
        .arg(baby->name.toHtmlEscaped(),
             formatAgeLabel(baby->birthDateIso, baby->dueDateIso).toHtmlEscaped(),
             QString::number(spanDays),
             QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
             baby->birthDateIso.toHtmlEscaped(),
             baby->bloodType.toHtmlEscaped(),
             baby->allergies.isEmpty() ? QStringLiteral("Belirtilmedi") : baby->allergies.toHtmlEscaped(),
             QString::number(stats.value(QStringLiteral("latestWeight")).toDouble(), 'f', 2),
             stats.value(QStringLiteral("latestWeightPercentile")).toString().toHtmlEscaped(),
             QString::number(stats.value(QStringLiteral("latestHeight")).toDouble(), 'f', 1),
             QString::number(static_cast<double>(feedCount) / spanDays, 'f', 1),
             QString::number(bottleMl / spanDays),
             formatDurationHuman(sleepMins / spanDays),
             QString::number(wetCount),
             QString::number(dirtyCount),
             medFeverRows.isEmpty()
                 ? QStringLiteral("<tr><td colspan='4'>Bu aralıkta ateş veya ilaç kaydı yok.</td></tr>")
                 : medFeverRows.join(QString()));

    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) {
        setStatus(QStringLiteral("Doktor raporu yazılamadı: %1").arg(target));
        return false;
    }
    f.write(html.toUtf8());
    const bool ok = f.commit();
    setStatus(ok
                  ? QStringLiteral("Doktor ziyaret raporu oluşturuldu: %1").arg(QFileInfo(target).fileName())
                  : QStringLiteral("Doktor raporu kaydedilemedi."));
    return ok;
}

QString BabyCareEngine::defaultExportDirectory() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return docs.isEmpty() ? m_storageDir : docs;
}

void BabyCareEngine::setIllnessQuery(const QString &query)
{
    if (m_illnessQuery == query) return;
    m_illnessQuery = query;
    emit guideFilterChanged();
}

void BabyCareEngine::setIllnessCategory(const QString &category)
{
    const QString clean = category.trimmed().isEmpty() ? QStringLiteral("Tümü") : category.trimmed();
    if (m_illnessCategory == clean) return;
    m_illnessCategory = clean;
    emit guideFilterChanged();
}

QStringList BabyCareEngine::illnessCategories() const
{
    return {
        QStringLiteral("Tümü"),
        QStringLiteral("Ateş & Enfeksiyon"),
        QStringLiteral("Solunum"),
        QStringLiteral("Sindirim"),
        QStringLiteral("Cilt"),
        QStringLiteral("Ağız & Diş")
    };
}

QVariantList BabyCareEngine::illnessGuide() const
{
    const QString q = m_illnessQuery.trimmed().toLower();
    const bool filterCat = !m_illnessCategory.isEmpty() && m_illnessCategory != QStringLiteral("Tümü");

    QVariantList out;
    for (const auto &e : kIllnessGuide) {
        const QString cat = QString::fromUtf8(e.category);
        if (filterCat && cat != m_illnessCategory) continue;

        const QString title = QString::fromUtf8(e.title);
        const QString symptoms = QString::fromUtf8(e.symptoms);
        const QString home = QString::fromUtf8(e.homeSupport);
        const QString red = QString::fromUtf8(e.redFlags);

        if (!q.isEmpty()) {
            const bool match = title.toLower().contains(q)
                || cat.toLower().contains(q)
                || symptoms.toLower().contains(q)
                || home.toLower().contains(q);
            if (!match) continue;
        }

        QVariantMap m;
        m.insert(QStringLiteral("id"), QString::fromLatin1(e.id));
        m.insert(QStringLiteral("category"), cat);
        m.insert(QStringLiteral("title"), title);
        m.insert(QStringLiteral("symptoms"), symptoms);
        m.insert(QStringLiteral("homeSupport"), home);
        m.insert(QStringLiteral("redFlags"), red);
        out.append(m);
    }
    return out;
}

QVariantList BabyCareEngine::supplementGuide() const
{
    QVariantList out;
    for (const auto &s : kSupplementGuide) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), QString::fromLatin1(s.id));
        m.insert(QStringLiteral("name"), QString::fromUtf8(s.name));
        m.insert(QStringLiteral("ageWindow"), QString::fromUtf8(s.ageWindow));
        m.insert(QStringLiteral("badge"), QString::fromUtf8(s.badge));
        m.insert(QStringLiteral("purpose"), QString::fromUtf8(s.purpose));
        m.insert(QStringLiteral("doctorNote"), QString::fromUtf8(s.doctorNote));
        m.insert(QStringLiteral("careLogDetail"), QString::fromUtf8(s.careLogDetail));
        out.append(m);
    }
    return out;
}

QStringList BabyCareEngine::emergencyRedFlags() const
{
    return {
        QStringLiteral("0–3 ay bebekte 38.0 °C ve üzeri ateş (acil başvuru gerektirir)."),
        QStringLiteral("Hızlı nefes alma, kaburga aralarında çekilme, hırıltı veya dudak/tırnaklarda morarma."),
        QStringLiteral("Bebeğin aşırı halsiz olması, uyandırılamaması veya nöbet geçirmesi."),
        QStringLiteral("6–8 saattir ıslak bez olmaması, gözyaşsız ağlama, kuru ağız veya bıngıldakta çökme."),
        QStringLiteral("Üzerine cam bardak bastırıldığında solmayan mor/kırmızı döküntüler."),
        QStringLiteral("1 YAŞ ALTI KESİN YASAKLAR: Bal (botulizm riski), rastgele bitki çayları ve aspirin (Reye sendromu).")
    };
}
