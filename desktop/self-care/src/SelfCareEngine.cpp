#include "SelfCareEngine.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

struct HairGuideItem {
    const char *hairType;
    const char *shampooActives;
    const char *conditionerActives;
    const char *avoidIngredients;
    const char *routineTip;
};

constexpr HairGuideItem kHairGuides[] = {
    {
        "Normal / Dalgalı",
        "Nazik sülfatsız temizleyiciler (Coco-Glucoside), Panthenol (B5), Aloe Vera, hafif bitkisel proteinler.",
        "Hafif nemlendirici saç kremleri: Jojoba yağı, Gliserin, İpek amino asitleri (saç boylarına ve uçlarına).",
        "Ağır silikon birikimi (Dimethicone yüksek oranda) ve her gün sert sülfatlı yıkama.",
        "Haftada 2–3 kez yıkama yeterlidir; haftada 1 kez hafif nem maskesi dalga formunu korur."
    },
    {
        "Yağlı Saç Derisi",
        "Niacinamide, Salisilik Asit (BHA), Çay Ağacı yağı, Biberiye özü, Kil veya arındırıcı nazik sürfaktanlar.",
        "Yalnızca saç uçlarına uygulanan su bazlı, yağsız ve hafif saç kremleri (Panthenol, Yeşil Çay).",
        "Saç dibine ağır yağlar (Hindistan cevizi/shea), aşırı silikon ve krem bazlı yoğun şampuanlar.",
        "Saç kremini asla köklere sürmeyin; 2 haftada 1 nazik saç derisi peelingi yağ dengesini destekler."
    },
    {
        "Kuru / Nemsiz",
        "Sülfatsız (SLS/SLES-free) kremsi şampuanlar, Hyaluronik Asit, Gliserin, Yulaf özü, Argan yağı.",
        "Shea yağı, Seramid, Argan/Avokado yağı, Panthenol içeren yoğun nemlendirici saç kremi ve maskeler.",
        "SLS/SLES gibi sert sülfatlar, kurutucu alkoller (Alcohol Denat.) ve çok sıcak suyla yıkama.",
        "Ilık suyla yıkayıp haftada 1–2 kez yoğun nem maskesi uygulayın; ısı koruyucu olmadan fön çekmeyin."
    },
    {
        "Boyalı / İşlem Görmüş",
        "Renk koruyucu, düşük pH (4.5–5.5), sülfatsız şampuanlar; UV filtreleri ve antioksidanlar (E Vitamini).",
        "Hidrolize Keratin, Seramid, Amino Asit kompleksi ve bağ onarıcı (bond-building) maskeler.",
        "Sert arındırıcı şampuanlar, sık yüksek ısı şekillendirme ve klorlu/tuzlu suya korumasız temas.",
        "Protein (keratin) ve nem maskelerini dönüşümlü kullanın — aşırı protein tek başına saçı sertleştirebilir."
    },
    {
        "Kıvırcık / Bukleli",
        "Sülfatsız temizleyici veya co-wash, Aloe Vera, Keten tohumu özü, Gliserin, Hindistan cevizi türevleri.",
        "Yüksek kayganlık (slip) veren Shea, Jojoba, Babassu yağı ve durulanmayan (leave-in) bukle kremleri.",
        "Sülfatlar, suda çözünmeyen ağır silikonlar ve kuru saçı ince dişli tarakla tarama.",
        "Saçı yalnızca duşta bol kremle geniş dişli tarakla açın; mikrofiber havlu veya pamuklu tişörtle kurulayın."
    },
    {
        "İnce Telli / Dökülmeye Eğilimli",
        "Kafein, Biotin, Niacinamide, Biberiye özü, Saw Palmetto ve hacim veren hafif temizleyiciler.",
        "Ağırlık yapmayan sprey saç kremleri, Pirinç proteini ve Panthenol (sadece uçlara).",
        "Saçı ağırlaştıran yoğun yağlar/butters, çok sıkı topuz/at kuyruğu ve sert tarama.",
        "Dökülme ani veya yoğun ise demir, ferritin, B12, D vitamini ve tiroid değerleri için mutlaka doktora danışın."
    },
    {
        "Hassas / Kepekli Saç Derisi",
        "Pirokton Olamin, Çinko Pirition, Salisilik Asit veya parfümsüz yatıştırıcı Bisabolol / Yulaf içerikleri.",
        "Parfümsüz, alerjensiz, sade içerikli ve yalnızca saç uçlarına uygulanan nemlendiriciler.",
        "Yoğun sentetik parfümler, mentol/nane gibi yakıcı esansiyel yağlar ve tırnakla kazıyarak yıkama.",
        "Şampuanı saç derisinde 2–3 dakika bekletip nazikçe durulayın; inatçı kepek/kaşıntıda dermatoloğa başvurun."
    }
};

struct BodyWashGuideItem {
    const char *bodyType;
    const char *recommendedType;
    const char *lookFor;
    const char *avoid;
    const char *tip;
};

constexpr BodyWashGuideItem kBodyWashGuides[] = {
    {
        "Normal / Günlük",
        "pH 5.5 Dengeli Duş Jeli veya Zeytinyağlı / Gliserinli Doğal Sabun",
        "Gliserin, Panthenol, Aloe Vera, nazik sürfaktanlar (Coco-Betaine) ve cilt dostu pH 5.5 formüller.",
        "Cildi gıcır gıcır kurutan yüksek alkali (pH 9–10) sert kalıp sabunların her gün aşırı kullanımı.",
        "Duş sonrası ilk 3 dakikada nemli cilde hafif bir vücut losyonu sürmek nemi hapseder."
    },
    {
        "Kuru / Hassas",
        "Parfümsüz Duş Yağı (Cleansing Oil) veya pH 5.5 Syndet Bar (Sabunsuz Temizleyici)",
        "Seramid, Kolloidal Yulaf, Shea Yağı, Skualan, Gliserin, Niacinamide ve sabunsuz (soap-free) yapı.",
        "SLS/SLES, yoğun sentetik parfüm, sert kese/lif ve uzun süreli çok sıcak duşlar.",
        "Klasik sabun yerine syndet bar veya duş yağı tercih edin; havluyla ovmadan tampon yaparak kurulayın."
    },
    {
        "Yağlı / Akneye Eğilimli",
        "Salisilik Asit (BHA) veya Çay Ağacı İçerikli Nazik Vücut Temizleyici",
        "Salisilik Asit (%0.5–2), Niacinamide, Çay Ağacı özü, Laktik Asit ve gözenek tıkamayan (non-comedogenic) yapı.",
        "Ağır mineral yağlı duş kremleri, komedojenik vücut yağları ve cildi tahriş eden sert granüllü scrub'lar.",
        "Saç kremini duruladıktan SONRA sırt ve omuzları vücut temizleyiciyle yıkamak sırt sivilcesini azaltır."
    }
};

struct SupplementGuideItem {
    const char *name;
    const char *focus;
    const char *role;
    const char *caution;
};

constexpr SupplementGuideItem kSupplements[] = {
    {
        "Biotin (B7 Vitamini)",
        "Saç & Tırnak Desteği",
        "Keratin yapım süreçlerinde rol oynar; tırnak kırılganlığı ve saç kalitesi desteği için sık değerlendirilir.",
        "Doktor/diyetisyen kontrolünde kullanın. Yüksek doz biotin bazı kan tahlili (tiroid/troponin) sonuçlarını geçici etkileyebilir."
    },
    {
        "Çinko (Zinc)",
        "Cilt Bariyeri & Saç Derisi",
        "Hücre yenilenmesi, sebum dengesi ve saç/tırnak bütünlüğü için temel eser elementtir.",
        "Mide hassasiyeti yapabilir (genelde tok alınır); uzun süre yüksek doz bakır emilimini azaltabilir — uzman önerisi şarttır."
    },
    {
        "Kollajen Peptit (Tip 1 & 3)",
        "Cilt Elastikiyeti & Nem",
        "Cildin nem tutma kapasitesi ve elastikiyetini desteklemek amacıyla hidrolize peptit formunda tercih edilir.",
        "C vitamini ile birlikte sentez desteklenir; deniz/sığır kaynaklı alerji durumlarına dikkat edin."
    },
    {
        "Omega-3 (EPA / DHA)",
        "Cilt Bariyeri & Kuruluk",
        "Kuru ve hassas ciltlerde lipid bariyerini ve saç parlaklığını içeriden destekler.",
        "Kan sulandırıcı kullananlar mutlaka doktoruna danışmalıdır."
    },
    {
        "D Vitamini",
        "Saç Döngüsü & Genel Bağışıklık",
        "Eksikliği yorgunluk ve saç dökülmesiyle ilişkilendirilebilir; kan tahliliyle düzeyi ölçülmelidir.",
        "Yağda çözünen bir vitamindir; rastgele yüksek doz alınmaz, doz mutlaka kan tahliline göre doktorca belirlenir."
    },
    {
        "C Vitamini",
        "Antioksidan & Kollajen Desteği",
        "Kollajen sentezinde yardımcıdır ve oksidatif strese karşı cildi içeriden destekler.",
        "Böbrek taşı öyküsü veya mide hassasiyeti olanlar uzman görüşü almalıdır."
    },
    {
        "Demir (Ferritin) & B12",
        "Saç Dökülmesi & Enerji",
        "Özellikle açıklanamayan saç dökülmesi ve solgunlukta eksiklik taraması en kritik iki parametredir.",
        "Kan tahliliyle eksiklik doğrulanmadan ASLA demir takviyesine başlanmamalıdır (fazlası organlarda birikir)."
    }
};

struct IngredientGlossaryItem {
    const char *name;
    const char *area;
    const char *role;
    const char *usageTip;
};

constexpr IngredientGlossaryItem kIngredients[] = {
    {"Retinol / Retinoid", "Cilt (Akşam)", "Hücre yenilenmesini destekler, ince çizgi ve doku görünümünü iyileştirir.", "Sadece akşam, haftada 2–3 kez başlayın; ertesi sabah mutlaka SPF kullanın."},
    {"C Vitamini (L-AA)", "Cilt (Sabah)", "Antioksidan koruma, canlılık ve ton eşitliği desteği.", "Sabah nemlendirici ve SPF öncesinde kullanılır; güneş koruyucunun etkisini destekler."},
    {"Niacinamide (B3)", "Cilt & Saç", "Gözenek görünümü, sebum dengesi ve cilt bariyeri güçlendirme.", "Hem sabah hem akşam neredeyse tüm içeriklerle uyumludur (%2–5 oran idealdir)."},
    {"AHA / BHA (Glikolik / Salisilik)", "Cilt & Vücut", "Kimyasal eksfoliasyon: ölü deri ve gözenek temizliği.", "Retinol ile aynı akşam kullanmayın; haftada 1–3 akşam yeterlidir."},
    {"Hyaluronik Asit", "Cilt & Saç", "Ağırlığının kat kat fazlası su tutarak yüzeyi dolgunlaştırır.", "Hafif nemli cilde uygulayıp hemen üzerine nemlendirici ile kilitleyin."},
    {"Seramid & Panthenol (B5)", "Cilt, Saç & Vücut", "Bariyer onarımı, yatıştırma ve nem kaybını önleme.", "Aktif içerik (retinol/asit) gecelerinin en iyi tamamlayıcısıdır."},
    {"Güneş Koruyucu (SPF 30–50+)", "Cilt (Sabah)", "UV kaynaklı erken yaşlanma ve leke oluşumuna karşı en temel adım.", "Sabah rutininin en son adımı olarak yeterli miktarda (iki parmak kuralı) uygulayın."},
    {"Keratin & Amino Asit", "Saç", "İşlem görmüş ve kırılgan saç tellerini geçici olarak güçlendirir.", "Nem maskesiyle dönüşümlü kullanın; aşırı protein saçı sertleştirebilir."}
};

QString normalizeLocalPath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

bool containsAnyToken(const QString &haystackLower, const QStringList &tokens)
{
    for (const QString &t : tokens) {
        if (haystackLower.contains(t)) return true;
    }
    return false;
}

} // namespace

SelfCareEngine::SelfCareEngine(const QString &customStorageDir, QObject *parent)
    : QObject(parent)
{
    if (!customStorageDir.trimmed().isEmpty()) {
        m_storageDir = customStorageDir.trimmed();
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_storageDir = QDir(base).filePath(QStringLiteral("zethropol/self-care"));
    }
    QDir().mkpath(m_storageDir);
    m_storageFilePath = QDir(m_storageDir).filePath(QStringLiteral("selfcare.json"));

    loadFromDisk();
    ensureSampleData();
    setStatus(QStringLiteral("SelfCare hazır — kişisel bakım rutinleri ve ürün rafı yerelde saklanır."));
}

void SelfCareEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusChanged();
}

QStringList SelfCareEngine::skinTypes() const
{
    return {QStringLiteral("Normal"), QStringLiteral("Karma"), QStringLiteral("Kuru"), QStringLiteral("Yağlı"), QStringLiteral("Hassas")};
}

QStringList SelfCareEngine::hairTypes() const
{
    QStringList out;
    for (const auto &g : kHairGuides) out.append(QString::fromUtf8(g.hairType));
    return out;
}

QStringList SelfCareEngine::bodyTypes() const
{
    QStringList out;
    for (const auto &g : kBodyWashGuides) out.append(QString::fromUtf8(g.bodyType));
    return out;
}

QStringList SelfCareEngine::careAreas() const
{
    return {QStringLiteral("Tümü"), QStringLiteral("Cilt"), QStringLiteral("Saç"), QStringLiteral("Vücut"), QStringLiteral("Genel")};
}

QStringList SelfCareEngine::productCategories() const
{
    return {
        QStringLiteral("Temizleyici"),
        QStringLiteral("Tonik / Esans"),
        QStringLiteral("Serum / Aktif"),
        QStringLiteral("Nemlendirici"),
        QStringLiteral("Güneş Kremi (SPF)"),
        QStringLiteral("Şampuan"),
        QStringLiteral("Saç Kremi / Maske"),
        QStringLiteral("Duş Jeli / Sabun"),
        QStringLiteral("Vücut Losyonu / Peeling"),
        QStringLiteral("Genel Bakım")
    };
}

QStringList SelfCareEngine::routineSlots() const
{
    return {QStringLiteral("Sabah"), QStringLiteral("Akşam"), QStringLiteral("Sabah & Akşam"), QStringLiteral("Haftalık")};
}

void SelfCareEngine::setSkinType(const QString &v)
{
    if (m_skinType == v) return;
    m_skinType = v;
    saveToDisk();
    emit dataChanged();
}

void SelfCareEngine::setHairType(const QString &v)
{
    if (m_hairType == v) return;
    m_hairType = v;
    saveToDisk();
    emit dataChanged();
}

void SelfCareEngine::setBodyType(const QString &v)
{
    if (m_bodyType == v) return;
    m_bodyType = v;
    saveToDisk();
    emit dataChanged();
}

void SelfCareEngine::setCareGoals(const QString &v)
{
    if (m_careGoals == v) return;
    m_careGoals = v;
    saveToDisk();
    emit dataChanged();
}

void SelfCareEngine::setSensitivities(const QString &v)
{
    if (m_sensitivities == v) return;
    m_sensitivities = v;
    saveToDisk();
    emit dataChanged();
}

void SelfCareEngine::setShelfAreaFilter(const QString &area)
{
    if (m_shelfAreaFilter == area) return;
    m_shelfAreaFilter = area;
    emit filterChanged();
    emit dataChanged();
}

void SelfCareEngine::setIngredientQuery(const QString &q)
{
    if (m_ingredientQuery == q) return;
    m_ingredientQuery = q;
    emit filterChanged();
}

void SelfCareEngine::ensureSampleData()
{
    if (!m_steps.isEmpty() || !m_products.isEmpty()) return;

    m_steps = {
        {QStringLiteral("st-m1"), QStringLiteral("Sabah"), QStringLiteral("Cilt"), QStringLiteral("1. Nazik Yüz Temizleyici"), QStringLiteral("Ilık su ile"), 1, {}},
        {QStringLiteral("st-m2"), QStringLiteral("Sabah"), QStringLiteral("Cilt"), QStringLiteral("2. Antioksidan / Nem Serumu"), QStringLiteral("C Vitamini veya Hyaluronik Asit"), 2, {}},
        {QStringLiteral("st-m3"), QStringLiteral("Sabah"), QStringLiteral("Cilt"), QStringLiteral("3. Nemlendirici + Güneş Kremi (SPF 50)"), QStringLiteral("İki parmak kuralı"), 3, {}},
        {QStringLiteral("st-e1"), QStringLiteral("Akşam"), QStringLiteral("Cilt"), QStringLiteral("1. Yüz Temizleme (Çift Aşama)"), QStringLiteral("Güneş kremi arındırma"), 1, {}},
        {QStringLiteral("st-e2"), QStringLiteral("Akşam"), QStringLiteral("Cilt"), QStringLiteral("2. Bariyer Onarıcı Nemlendirici"), QStringLiteral("Seramid / Panthenol"), 2, {}},
        {QStringLiteral("st-e3"), QStringLiteral("Akşam"), QStringLiteral("Vücut"), QStringLiteral("3. Duş & Vücut Nemlendirme"), QStringLiteral("pH 5.5 temizleyici + losyon"), 3, {}},
        {QStringLiteral("st-w1"), QStringLiteral("Haftalık"), QStringLiteral("Saç"), QStringLiteral("Saç Maskesi & Saç Derisi Bakımı"), QStringLiteral("Haftada 1–2 kez"), 1, {}},
        {QStringLiteral("st-w2"), QStringLiteral("Haftalık"), QStringLiteral("Vücut"), QStringLiteral("Nazik Vücut Peelingi & Tırnak Bakımı"), QStringLiteral("Haftada 1 kez"), 2, {}}
    };

    const QString opened = QDate::currentDate().addMonths(-2).toString(Qt::ISODate);
    const QString exp = QDate::currentDate().addMonths(14).toString(Qt::ISODate);
    m_products = {
        {QStringLiteral("pr-1"), QStringLiteral("Nazik Temizleme Jeli"), QStringLiteral("Örnek Marka"), QStringLiteral("Cilt"), QStringLiteral("Temizleyici"), QStringLiteral("Sabah & Akşam"), QStringLiteral("Niacinamide, Seramid"), opened, 12, exp},
        {QStringLiteral("pr-2"), QStringLiteral("SPF 50+ Akışkan Güneş Kremi"), QStringLiteral("Örnek Marka"), QStringLiteral("Cilt"), QStringLiteral("Güneş Kremi (SPF)"), QStringLiteral("Sabah"), QStringLiteral("SPF 50, E Vitamini"), opened, 12, exp},
        {QStringLiteral("pr-3"), QStringLiteral("Sülfatsız Nem Şampuanı"), QStringLiteral("Örnek Marka"), QStringLiteral("Saç"), QStringLiteral("Şampuan"), QStringLiteral("Haftalık"), QStringLiteral("Panthenol, Aloe Vera"), opened, 12, exp}
    };
    saveToDisk();
}

// --- Routines ---

QVariantList SelfCareEngine::stepsForSlot(const QString &slot) const
{
    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    QVariantList out;
    for (const auto &s : m_steps) {
        if (s.slot != slot) continue;
        QVariantMap m;
        m.insert(QStringLiteral("id"), s.id);
        m.insert(QStringLiteral("slot"), s.slot);
        m.insert(QStringLiteral("area"), s.area);
        m.insert(QStringLiteral("title"), s.title);
        m.insert(QStringLiteral("productNote"), s.productNote);
        m.insert(QStringLiteral("doneToday"), s.completedDates.contains(todayIso));
        m.insert(QStringLiteral("totalDone"), s.completedDates.size());
        out.append(m);
    }
    return out;
}

QVariantList SelfCareEngine::morningSteps() const { return stepsForSlot(QStringLiteral("Sabah")); }
QVariantList SelfCareEngine::eveningSteps() const { return stepsForSlot(QStringLiteral("Akşam")); }
QVariantList SelfCareEngine::weeklySteps() const { return stepsForSlot(QStringLiteral("Haftalık")); }

QVariantMap SelfCareEngine::routineStats() const
{
    const QDate today = QDate::currentDate();
    const QString todayIso = today.toString(Qt::ISODate);
    int dailyTotal = 0;
    int dailyDoneToday = 0;
    QSet<QString> activeDates;

    for (const auto &s : m_steps) {
        for (const QString &d : s.completedDates) activeDates.insert(d);
        if (s.slot == QStringLiteral("Sabah") || s.slot == QStringLiteral("Akşam")) {
            ++dailyTotal;
            if (s.completedDates.contains(todayIso)) ++dailyDoneToday;
        }
    }

    // 7-day consistency percentage
    int daysActiveLast7 = 0;
    for (int i = 0; i < 7; ++i) {
        if (activeDates.contains(today.addDays(-i).toString(Qt::ISODate))) ++daysActiveLast7;
    }
    int streak = 0;
    for (int i = 0; i < 365; ++i) {
        if (activeDates.contains(today.addDays(-i).toString(Qt::ISODate))) ++streak;
        else break;
    }

    int expiringSoon = 0;
    for (const auto &p : m_products) {
        const QVariantMap fr = evaluateProductFreshness(p.openedDateIso, p.paoMonths, p.expiryDateIso, today);
        if (fr.value(QStringLiteral("severity")).toString() != QStringLiteral("ok")) ++expiringSoon;
    }

    const int todayPct = (dailyTotal > 0) ? static_cast<int>(std::round((dailyDoneToday * 100.0) / dailyTotal)) : 0;
    const int weekPct = static_cast<int>(std::round((daysActiveLast7 * 100.0) / 7.0));

    QVariantMap out;
    out.insert(QStringLiteral("todayDone"), dailyDoneToday);
    out.insert(QStringLiteral("todayTotal"), dailyTotal);
    out.insert(QStringLiteral("todayPct"), todayPct);
    out.insert(QStringLiteral("weekConsistencyPct"), weekPct);
    out.insert(QStringLiteral("streakDays"), streak);
    out.insert(QStringLiteral("productCount"), m_products.size());
    out.insert(QStringLiteral("expiringCount"), expiringSoon);
    return out;
}

bool SelfCareEngine::addRoutineStep(const QString &slot,
                                    const QString &area,
                                    const QString &title,
                                    const QString &productNote)
{
    if (title.trimmed().isEmpty()) return false;
    RoutineStep st;
    st.id = QStringLiteral("st-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6);
    st.slot = (slot == QStringLiteral("Akşam") || slot == QStringLiteral("Haftalık")) ? slot : QStringLiteral("Sabah");
    st.area = area.trimmed().isEmpty() ? QStringLiteral("Cilt") : area.trimmed();
    st.title = title.trimmed();
    st.productNote = productNote.trimmed();
    st.orderIndex = m_steps.size() + 1;
    m_steps.append(st);
    saveToDisk();
    setStatus(QStringLiteral("Rutin adımı eklendi: %1").arg(st.title));
    emit dataChanged();
    return true;
}

bool SelfCareEngine::toggleRoutineStepToday(const QString &stepId)
{
    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    for (auto &s : m_steps) {
        if (s.id == stepId) {
            if (s.completedDates.contains(todayIso)) s.completedDates.removeAll(todayIso);
            else s.completedDates.append(todayIso);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool SelfCareEngine::deleteRoutineStep(const QString &stepId)
{
    for (int i = 0; i < m_steps.size(); ++i) {
        if (m_steps[i].id == stepId) {
            m_steps.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

// --- Products & PAO / EXP ---

QVariantMap SelfCareEngine::evaluateProductFreshness(const QString &openedDateIso,
                                                     int paoMonths,
                                                     const QString &expiryDateIso,
                                                     const QDate &referenceDate)
{
    QDate paoDeadline;
    const QDate opened = QDate::fromString(openedDateIso.trimmed(), Qt::ISODate);
    if (opened.isValid() && paoMonths > 0) {
        paoDeadline = opened.addMonths(paoMonths);
    }
    const QDate expDate = QDate::fromString(expiryDateIso.trimmed(), Qt::ISODate);

    QDate effectiveDeadline;
    if (paoDeadline.isValid() && expDate.isValid()) {
        effectiveDeadline = std::min(paoDeadline, expDate);
    } else if (paoDeadline.isValid()) {
        effectiveDeadline = paoDeadline;
    } else if (expDate.isValid()) {
        effectiveDeadline = expDate;
    }

    QVariantMap out;
    if (!effectiveDeadline.isValid()) {
        out.insert(QStringLiteral("daysLeft"), 999);
        out.insert(QStringLiteral("severity"), QStringLiteral("ok"));
        out.insert(QStringLiteral("label"), QStringLiteral("Tarih belirtilmedi"));
        return out;
    }

    const qint64 daysLeft = referenceDate.daysTo(effectiveDeadline);
    out.insert(QStringLiteral("daysLeft"), static_cast<int>(daysLeft));
    out.insert(QStringLiteral("deadline"), effectiveDeadline.toString(Qt::ISODate));

    if (daysLeft < 0) {
        out.insert(QStringLiteral("severity"), QStringLiteral("expired"));
        out.insert(QStringLiteral("label"), QStringLiteral("Süresi doldu! (%1 gün geçti)").arg(-daysLeft));
    } else if (daysLeft <= 30) {
        out.insert(QStringLiteral("severity"), QStringLiteral("warning"));
        out.insert(QStringLiteral("label"), QStringLiteral("Yaklaşıyor (%1 gün kaldı)").arg(daysLeft));
    } else {
        out.insert(QStringLiteral("severity"), QStringLiteral("ok"));
        out.insert(QStringLiteral("label"), QStringLiteral("Taze ✓ (%1 gün)").arg(daysLeft));
    }
    return out;
}

QVariantList SelfCareEngine::products() const
{
    QVariantList out;
    for (const auto &p : m_products) {
        if (m_shelfAreaFilter != QStringLiteral("Tümü") && p.area != m_shelfAreaFilter) continue;
        const QVariantMap fr = evaluateProductFreshness(p.openedDateIso, p.paoMonths, p.expiryDateIso);
        QVariantMap m;
        m.insert(QStringLiteral("id"), p.id);
        m.insert(QStringLiteral("name"), p.name);
        m.insert(QStringLiteral("brand"), p.brand);
        m.insert(QStringLiteral("area"), p.area);
        m.insert(QStringLiteral("category"), p.category);
        m.insert(QStringLiteral("routineSlot"), p.routineSlot);
        m.insert(QStringLiteral("actives"), p.actives);
        m.insert(QStringLiteral("openedDate"), p.openedDateIso);
        m.insert(QStringLiteral("paoMonths"), p.paoMonths);
        m.insert(QStringLiteral("expiryDate"), p.expiryDateIso);
        m.insert(QStringLiteral("freshnessLabel"), fr.value(QStringLiteral("label")).toString());
        m.insert(QStringLiteral("severity"), fr.value(QStringLiteral("severity")).toString());
        out.append(m);
    }
    return out;
}

QString SelfCareEngine::addProduct(const QString &name,
                                   const QString &brand,
                                   const QString &area,
                                   const QString &category,
                                   const QString &routineSlot,
                                   const QString &actives,
                                   const QString &openedDateIso,
                                   int paoMonths,
                                   const QString &expiryDateIso)
{
    if (name.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Ürün adı boş olamaz."));
        return {};
    }
    CareProduct p;
    p.id = QStringLiteral("pr-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6);
    p.name = name.trimmed();
    p.brand = brand.trimmed().isEmpty() ? QStringLiteral("Belirtilmedi") : brand.trimmed();
    p.area = area.trimmed().isEmpty() ? QStringLiteral("Cilt") : area.trimmed();
    p.category = category.trimmed().isEmpty() ? QStringLiteral("Genel Bakım") : category.trimmed();
    p.routineSlot = routineSlot.trimmed().isEmpty() ? QStringLiteral("Sabah & Akşam") : routineSlot.trimmed();
    p.actives = actives.trimmed();
    p.openedDateIso = QDate::fromString(openedDateIso.trimmed(), Qt::ISODate).isValid()
        ? openedDateIso.trimmed()
        : QDate::currentDate().toString(Qt::ISODate);
    p.paoMonths = std::clamp(paoMonths, 1, 60);
    p.expiryDateIso = QDate::fromString(expiryDateIso.trimmed(), Qt::ISODate).isValid()
        ? expiryDateIso.trimmed()
        : QString();

    m_products.prepend(p);
    saveToDisk();
    setStatus(QStringLiteral("Ürün rafa eklendi: %1").arg(p.name));
    emit dataChanged();
    return p.id;
}

bool SelfCareEngine::deleteProduct(const QString &productId)
{
    for (int i = 0; i < m_products.size(); ++i) {
        if (m_products[i].id == productId) {
            m_products.removeAt(i);
            saveToDisk();
            setStatus(QStringLiteral("Ürün raftan kaldırıldı."));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

// --- Ingredient Compatibility & Personalized Tips ---

bool SelfCareEngine::hasMorningSpfProduct() const
{
    for (const auto &p : m_products) {
        const QString all = (p.name + QLatin1Char(' ') + p.category + QLatin1Char(' ') + p.actives).toLower();
        if (p.routineSlot.contains(QStringLiteral("Sabah")) && all.contains(QStringLiteral("spf"))) {
            return true;
        }
    }
    return false;
}

QVariantList SelfCareEngine::analyzeRoutineCompatibility(const QStringList &activesList,
                                                         const QString &routineSlot,
                                                         bool hasMorningSpf)
{
    const QString joined = activesList.join(QStringLiteral(" , ")).toLower();
    const bool hasRetinol = containsAnyToken(joined, {QStringLiteral("retinol"), QStringLiteral("retinal"), QStringLiteral("retinoid"), QStringLiteral("adapalen")});
    const bool hasAhaBha = containsAnyToken(joined, {QStringLiteral("aha"), QStringLiteral("bha"), QStringLiteral("glikolik"), QStringLiteral("salisilik"), QStringLiteral("laktik")});
    const bool hasVitC = containsAnyToken(joined, {QStringLiteral("c vitamini"), QStringLiteral("askorbik"), QStringLiteral("vitamin c")});
    const bool hasBpo = containsAnyToken(joined, {QStringLiteral("benzoil"), QStringLiteral("benzoyl")});
    const bool hasKeratin = containsAnyToken(joined, {QStringLiteral("keratin"), QStringLiteral("protein")});
    const bool hasSulfate = containsAnyToken(joined, {QStringLiteral("sls"), QStringLiteral("sles"), QStringLiteral("sülfat")});

    QVariantList warnings;
    auto addWarn = [&](const QString &level, const QString &title, const QString &detail) {
        warnings.append(QVariantMap{
            {QStringLiteral("level"), level},
            {QStringLiteral("slot"), routineSlot},
            {QStringLiteral("title"), title},
            {QStringLiteral("detail"), detail}
        });
    };

    if (hasRetinol && hasAhaBha) {
        addWarn(QStringLiteral("high"),
                QStringLiteral("Retinol + AHA/BHA Çakışması (%1)").arg(routineSlot),
                QStringLiteral("Aynı rutinde birlikte kullanmak bariyer tahrişi ve kuruluk riskini artırır. Farklı akşamlara ayırın (Skin Cycling)."));
    }
    if (hasRetinol && hasBpo) {
        addWarn(QStringLiteral("high"),
                QStringLiteral("Retinol + Benzoil Peroksit (%1)").arg(routineSlot),
                QStringLiteral("Birlikte uygulandığında tahriş artabilir ve etkinlik azalabilir. Farklı zaman dilimlerinde kullanın."));
    }
    if (hasVitC && hasAhaBha) {
        addWarn(QStringLiteral("medium"),
                QStringLiteral("C Vitamini + Güçlü Asitler (%1)").arg(routineSlot),
                QStringLiteral("Hassas ciltlerde kızarıklık oluşturabilir. C Vitaminini sabah, AHA/BHA ürünlerini akşam kullanmak daha dengelidir."));
    }
    if (hasRetinol && routineSlot == QStringLiteral("Sabah")) {
        addWarn(QStringLiteral("medium"),
                QStringLiteral("Retinol Gündüz Kullanımı Uyarısı"),
                QStringLiteral("Retinol güneş ışığına duyarlıdır; akşam rutinine taşımanız önerilir."));
    }
    if ((hasRetinol || hasAhaBha) && !hasMorningSpf) {
        addWarn(QStringLiteral("high"),
                QStringLiteral("Güneş Koruyucu (SPF) Eksik!"),
                QStringLiteral("Rafınızda Retinol veya AHA/BHA bulunuyor ancak Sabah rutininde SPF ürününüz kayıtlı değil. Gündüz mutlaka SPF 30–50+ ekleyin."));
    }
    if (hasKeratin && hasSulfate) {
        addWarn(QStringLiteral("medium"),
                QStringLiteral("Saç Bakımı: Keratin + Sert Sülfat"),
                QStringLiteral("Sülfatlı (SLS/SLES) şampuanlar keratin bakımının kalıcılığını azaltıp saçı kurutabilir; sülfatsız temizleyici tercih edin."));
    }
    return warnings;
}

QVariantList SelfCareEngine::compatibilityWarnings() const
{
    QVariantList all;
    const bool hasSpf = hasMorningSpfProduct();
    for (const QString &slot : {QStringLiteral("Sabah"), QStringLiteral("Akşam"), QStringLiteral("Haftalık")}) {
        QStringList actives;
        for (const auto &p : m_products) {
            if (p.routineSlot == slot || (p.routineSlot == QStringLiteral("Sabah & Akşam") && (slot == QStringLiteral("Sabah") || slot == QStringLiteral("Akşam")))) {
                actives << p.actives;
            }
        }
        const QVariantList w = analyzeRoutineCompatibility(actives, slot, hasSpf);
        for (const auto &item : w) all.append(item);
    }
    return all;
}

QVariantList SelfCareEngine::compatibilitySynergies() const
{
    QVariantList out;
    QStringList allActives;
    for (const auto &p : m_products) allActives << p.actives.toLower();
    const QString joined = allActives.join(QStringLiteral(" , "));

    if (containsAnyToken(joined, {QStringLiteral("c vitamini"), QStringLiteral("vitamin c")}) && hasMorningSpfProduct()) {
        out.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("C Vitamini + SPF 50 (Altın İkili ✓)")},
                               {QStringLiteral("detail"), QStringLiteral("Sabah antioksidan + güneş koruyucu birlikte serbest radikallere karşı güçlü koruma sağlar.")}});
    }
    if (joined.contains(QStringLiteral("niacinamide")) && (joined.contains(QStringLiteral("seramid")) || joined.contains(QStringLiteral("hyaluronik")))) {
        out.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("Niacinamide + Seramid / Hyaluronik Asit ✓")},
                               {QStringLiteral("detail"), QStringLiteral("Cilt bariyerini ve nem tutma kapasitesini tahrişsiz destekler.")}});
    }
    if (containsAnyToken(joined, {QStringLiteral("retinol"), QStringLiteral("retinoid")})
        && containsAnyToken(joined, {QStringLiteral("seramid"), QStringLiteral("panthenol")})) {
        out.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("Retinol + Seramid / Panthenol ✓")},
                               {QStringLiteral("detail"), QStringLiteral("Retinol kaynaklı kuruluğu bariyer onarıcı nemlendirici ile dengeler.")}});
    }
    return out;
}

QVariantList SelfCareEngine::personalizedTips() const
{
    QVariantList tips;
    const QVariantMap stats = routineStats();

    if (!hasMorningSpfProduct()) {
        tips.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("Sabah Rutinine SPF Ekleyin")},
                                {QStringLiteral("detail"), QStringLiteral("Rafınızda sabah için Güneş Kremi (SPF) görünmüyor. Tüm cilt tiplerinde gündüz bakımının en temel adımıdır.")}});
    }
    if (stats.value(QStringLiteral("expiringCount")).toInt() > 0) {
        tips.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("PAO / SKT Süresi Yaklaşan Ürün Var")},
                                {QStringLiteral("detail"), QStringLiteral("Rafınızdaki %1 ürünün açıldıktan sonraki kullanım ömrü (PAO) veya SKT'si yaklaşmış/dolmuş.").arg(stats.value(QStringLiteral("expiringCount")).toInt())}});
    }
    if (stats.value(QStringLiteral("weekConsistencyPct")).toInt() < 50) {
        tips.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("Sade ve Sürdürülebilir Rutin")},
                                {QStringLiteral("detail"), QStringLiteral("Haftalık tutarlılık %%%1. Az adımlı (Temizle · Nemlendir · Koru) bir rutinle devamlılık sağlamak daha kolaydır.").arg(stats.value(QStringLiteral("weekConsistencyPct")).toInt())}});
    }
    tips.append(QVariantMap{{QStringLiteral("title"), QStringLiteral("Cilt Tipi Profiliniz: %1").arg(m_skinType)},
                            {QStringLiteral("detail"), m_skinType == QStringLiteral("Kuru")
                                 ? QStringLiteral("Köpürmeyen kremsi temizleyici, hyaluronik asit ve seramid bazlı yoğun nemlendirici önceliklendirin.")
                                 : (m_skinType == QStringLiteral("Yağlı")
                                     ? QStringLiteral("Jel temizleyici, niacinamide ve yağsız/hafif su bazlı nemlendiriciler sebum dengesini korur.")
                                     : QStringLiteral("Dengeli nazik temizleyici ve bariyer dostu nemlendiricilerle cildinizi yormadan koruyun."))}});
    return tips;
}

// --- Offline Guides ---

QVariantMap SelfCareEngine::hairCareRecommendation() const
{
    for (const auto &g : kHairGuides) {
        if (QString::fromUtf8(g.hairType) == m_hairType) {
            return {
                {QStringLiteral("hairType"), QString::fromUtf8(g.hairType)},
                {QStringLiteral("shampooActives"), QString::fromUtf8(g.shampooActives)},
                {QStringLiteral("conditionerActives"), QString::fromUtf8(g.conditionerActives)},
                {QStringLiteral("avoidIngredients"), QString::fromUtf8(g.avoidIngredients)},
                {QStringLiteral("routineTip"), QString::fromUtf8(g.routineTip)}
            };
        }
    }
    return {};
}

QVariantList SelfCareEngine::allHairGuides() const
{
    QVariantList out;
    for (const auto &g : kHairGuides) {
        out.append(QVariantMap{
            {QStringLiteral("hairType"), QString::fromUtf8(g.hairType)},
            {QStringLiteral("shampooActives"), QString::fromUtf8(g.shampooActives)},
            {QStringLiteral("conditionerActives"), QString::fromUtf8(g.conditionerActives)},
            {QStringLiteral("avoidIngredients"), QString::fromUtf8(g.avoidIngredients)},
            {QStringLiteral("routineTip"), QString::fromUtf8(g.routineTip)}
        });
    }
    return out;
}

QVariantMap SelfCareEngine::bodyWashRecommendation() const
{
    for (const auto &g : kBodyWashGuides) {
        if (QString::fromUtf8(g.bodyType) == m_bodyType) {
            return {
                {QStringLiteral("bodyType"), QString::fromUtf8(g.bodyType)},
                {QStringLiteral("recommendedType"), QString::fromUtf8(g.recommendedType)},
                {QStringLiteral("lookFor"), QString::fromUtf8(g.lookFor)},
                {QStringLiteral("avoid"), QString::fromUtf8(g.avoid)},
                {QStringLiteral("tip"), QString::fromUtf8(g.tip)}
            };
        }
    }
    return {};
}

QVariantList SelfCareEngine::allBodyWashGuides() const
{
    QVariantList out;
    for (const auto &g : kBodyWashGuides) {
        out.append(QVariantMap{
            {QStringLiteral("bodyType"), QString::fromUtf8(g.bodyType)},
            {QStringLiteral("recommendedType"), QString::fromUtf8(g.recommendedType)},
            {QStringLiteral("lookFor"), QString::fromUtf8(g.lookFor)},
            {QStringLiteral("avoid"), QString::fromUtf8(g.avoid)},
            {QStringLiteral("tip"), QString::fromUtf8(g.tip)}
        });
    }
    return out;
}

QVariantList SelfCareEngine::supplementGuide() const
{
    QVariantList out;
    for (const auto &s : kSupplements) {
        out.append(QVariantMap{
            {QStringLiteral("name"), QString::fromUtf8(s.name)},
            {QStringLiteral("focus"), QString::fromUtf8(s.focus)},
            {QStringLiteral("role"), QString::fromUtf8(s.role)},
            {QStringLiteral("caution"), QString::fromUtf8(s.caution)}
        });
    }
    return out;
}

QVariantList SelfCareEngine::ingredientGlossary() const
{
    const QString q = m_ingredientQuery.trimmed().toLower();
    QVariantList out;
    for (const auto &i : kIngredients) {
        const QString name = QString::fromUtf8(i.name);
        const QString area = QString::fromUtf8(i.area);
        const QString role = QString::fromUtf8(i.role);
        const QString tip = QString::fromUtf8(i.usageTip);
        if (!q.isEmpty() && !name.toLower().contains(q) && !area.toLower().contains(q) && !role.toLower().contains(q)) {
            continue;
        }
        out.append(QVariantMap{
            {QStringLiteral("name"), name},
            {QStringLiteral("area"), area},
            {QStringLiteral("role"), role},
            {QStringLiteral("usageTip"), tip}
        });
    }
    return out;
}

// --- Persistence & Export ---

bool SelfCareEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("skinType"), m_skinType);
    root.insert(QStringLiteral("hairType"), m_hairType);
    root.insert(QStringLiteral("bodyType"), m_bodyType);
    root.insert(QStringLiteral("careGoals"), m_careGoals);
    root.insert(QStringLiteral("sensitivities"), m_sensitivities);

    QJsonArray sArr;
    for (const auto &s : m_steps) {
        QJsonArray dates;
        for (const auto &d : s.completedDates) dates.append(d);
        sArr.append(QJsonObject{
            {QStringLiteral("id"), s.id},
            {QStringLiteral("slot"), s.slot},
            {QStringLiteral("area"), s.area},
            {QStringLiteral("title"), s.title},
            {QStringLiteral("productNote"), s.productNote},
            {QStringLiteral("orderIndex"), s.orderIndex},
            {QStringLiteral("completedDates"), dates}
        });
    }
    root.insert(QStringLiteral("steps"), sArr);

    QJsonArray pArr;
    for (const auto &p : m_products) {
        pArr.append(QJsonObject{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("name"), p.name},
            {QStringLiteral("brand"), p.brand},
            {QStringLiteral("area"), p.area},
            {QStringLiteral("category"), p.category},
            {QStringLiteral("routineSlot"), p.routineSlot},
            {QStringLiteral("actives"), p.actives},
            {QStringLiteral("openedDateIso"), p.openedDateIso},
            {QStringLiteral("paoMonths"), p.paoMonths},
            {QStringLiteral("expiryDateIso"), p.expiryDateIso}
        });
    }
    root.insert(QStringLiteral("products"), pArr);

    QDir().mkpath(m_storageDir);
    QSaveFile f(m_storageFilePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

void SelfCareEngine::loadFromDisk()
{
    QFile f(m_storageFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    if (root.contains(QStringLiteral("skinType"))) m_skinType = root.value(QStringLiteral("skinType")).toString();
    if (root.contains(QStringLiteral("hairType"))) m_hairType = root.value(QStringLiteral("hairType")).toString();
    if (root.contains(QStringLiteral("bodyType"))) m_bodyType = root.value(QStringLiteral("bodyType")).toString();
    if (root.contains(QStringLiteral("careGoals"))) m_careGoals = root.value(QStringLiteral("careGoals")).toString();
    if (root.contains(QStringLiteral("sensitivities"))) m_sensitivities = root.value(QStringLiteral("sensitivities")).toString();

    m_steps.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("steps")).toArray()) {
        const QJsonObject o = v.toObject();
        QStringList dates;
        for (const QJsonValue &dv : o.value(QStringLiteral("completedDates")).toArray()) dates.append(dv.toString());
        m_steps.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("slot")).toString(),
            o.value(QStringLiteral("area")).toString(),
            o.value(QStringLiteral("title")).toString(),
            o.value(QStringLiteral("productNote")).toString(),
            o.value(QStringLiteral("orderIndex")).toInt(0),
            dates
        });
    }

    m_products.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("products")).toArray()) {
        const QJsonObject o = v.toObject();
        m_products.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("name")).toString(),
            o.value(QStringLiteral("brand")).toString(),
            o.value(QStringLiteral("area")).toString(),
            o.value(QStringLiteral("category")).toString(),
            o.value(QStringLiteral("routineSlot")).toString(),
            o.value(QStringLiteral("actives")).toString(),
            o.value(QStringLiteral("openedDateIso")).toString(),
            o.value(QStringLiteral("paoMonths")).toInt(12),
            o.value(QStringLiteral("expiryDateIso")).toString()
        });
    }
}

bool SelfCareEngine::exportRoutineReportHtml(const QString &filePath)
{
    const QString target = normalizeLocalPath(filePath);
    if (target.isEmpty()) return false;

    QStringList prodRows;
    for (const auto &p : m_products) {
        const QVariantMap fr = evaluateProductFreshness(p.openedDateIso, p.paoMonths, p.expiryDateIso);
        prodRows << QStringLiteral("<tr><td>%1 (%2)</td><td>%3 · %4</td><td>%5</td><td>%6</td><td>%7</td></tr>")
                        .arg(p.name.toHtmlEscaped(), p.brand.toHtmlEscaped(), p.area.toHtmlEscaped(), p.category.toHtmlEscaped(),
                             p.routineSlot.toHtmlEscaped(), p.actives.toHtmlEscaped(), fr.value(QStringLiteral("label")).toString().toHtmlEscaped());
    }

    const QString html = QStringLiteral(
        "<!DOCTYPE html><html lang='tr'><head><meta charset='UTF-8'><title>Zethropol SelfCare — Bakım Özeti</title>"
        "<style>body{font-family:'Noto Sans',sans-serif;color:#0B132B;margin:24px;} "
        ".hdr{background:#0B132B;color:#F0F4FF;padding:16px 20px;border-radius:10px;border-left:5px solid #10B981;} "
        ".hdr h1{margin:0;font-size:20px;color:#10B981;} "
        "table{width:100%%;border-collapse:collapse;margin-top:12px;font-size:13px;} th,td{border:1px solid #CBD5E1;padding:6px 8px;text-align:left;} th{background:#EAF1FB;}</style></head><body>"
        "<div class='hdr'><h1>Zethropol SelfCare — Kişisel Bakım & Ürün Rafı Özeti</h1>"
        "<div>Cilt: %1 · Saç: %2 · Vücut: %3 · %4</div></div>"
        "<h3>Ürün Rafı & PAO/SKT Durumu</h3>"
        "<table><thead><tr><th>Ürün</th><th>Alan / Kategori</th><th>Rutin</th><th>Aktif İçerikler</th><th>Tazelik</th></tr></thead><tbody>%5</tbody></table>"
        "<p style='font-size:12px;color:#475569;margin-top:14px;'>Bu özet yalnızca kişisel bakım ve kozmetik rutin takibi amaçlıdır; tıbbi tanı veya tedavi yerine geçmez.</p>"
        "</body></html>")
        .arg(m_skinType.toHtmlEscaped(), m_hairType.toHtmlEscaped(), m_bodyType.toHtmlEscaped(),
             QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
             prodRows.join(QString()));

    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(html.toUtf8());
    const bool ok = f.commit();
    setStatus(ok ? QStringLiteral("Bakım özeti dışa aktarıldı: %1").arg(QFileInfo(target).fileName())
                 : QStringLiteral("Özet kaydedilemedi."));
    return ok;
}

bool SelfCareEngine::exportBackupJson(const QString &filePath)
{
    const QString target = normalizeLocalPath(filePath);
    if (target.isEmpty()) return false;
    saveToDisk();
    QFile src(m_storageFilePath);
    if (!src.open(QIODevice::ReadOnly)) return false;
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile dst(target);
    if (!dst.open(QIODevice::WriteOnly)) return false;
    dst.write(src.readAll());
    const bool ok = dst.commit();
    setStatus(ok ? QStringLiteral("Yedek kaydedildi: %1").arg(QFileInfo(target).fileName())
                 : QStringLiteral("Yedek kaydedilemedi."));
    return ok;
}

bool SelfCareEngine::importBackupJson(const QString &filePath)
{
    const QString source = normalizeLocalPath(filePath);
    QFile src(source);
    if (!src.open(QIODevice::ReadOnly)) return false;
    const QByteArray bytes = src.readAll();
    if (!QJsonDocument::fromJson(bytes).isObject()) return false;
    QSaveFile dst(m_storageFilePath);
    if (!dst.open(QIODevice::WriteOnly)) return false;
    dst.write(bytes);
    if (!dst.commit()) return false;
    loadFromDisk();
    setStatus(QStringLiteral("SelfCare yedeği geri yüklendi."));
    emit dataChanged();
    return true;
}

QString SelfCareEngine::defaultExportDirectory() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return docs.isEmpty() ? m_storageDir : docs;
}
