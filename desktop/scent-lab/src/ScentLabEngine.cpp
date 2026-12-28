#include "ScentLabEngine.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

struct ReferencePerfume {
    const char *name;
    const char *brand;
    const char *concentration;
    const char *family;
    const char *topNotes;
    const char *heartNotes;
    const char *baseNotes;
    const char *season;
    int longevityHours;
    const char *sillage;
    const char *priceTier;
    const char *occasionsPipe;
    const char *dressCodesPipe;
};

constexpr ReferencePerfume kCatalog[] = {
    {"Bleu de Chanel", "Chanel", "EDP", "Odunsu", "Greyfurt, Limon, Nane", "Zencefil, Yasemin, Kavun", "Tütsü, Sedir, Sandal Ağacı, Amber", "4 Mevsim", 8, "Orta", "Orta / Designer", "Günlük / Ofis|İş Toplantısı / Sunum|Resmi Davet / Düğün / Gala", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)|Minimalist / Modern"},
    {"Terre d'Hermès", "Hermès", "EDT", "Odunsu", "Portakal, Greyfurt", "Biber, Sardunya, Çakmaktaşı", "Vetiver, Sedir, Paçuli, Benzoin", "İlkbahar / Sonbahar", 8, "Orta", "Orta / Designer", "Günlük / Ofis|İş Toplantısı / Sunum", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)"},
    {"Dior Homme Intense", "Dior", "EDP", "Çiçeksi / Odunsu", "Lavanta", "İris, Ambrette, Armut", "Virginia Sediri, Vetiver", "Sonbahar / Kış", 9, "Güçlü", "Orta / Designer", "Resmi Davet / Düğün / Gala|Romantik Akşam Yemeği", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)"},
    {"Acqua di Giò Parfum", "Giorgio Armani", "Parfum", "Akuatik", "Bergamot, Deniz Notaları", "Biberiye, Adaçayı, Sardunya", "Tütsü, Paçuli", "İlkbahar / Yaz", 8, "Orta", "Orta / Designer", "Günlük / Ofis|Açık Hava / Bahçe / Yaz Gecesi|Spor / Hafta Sonu", "Smart Casual (Ceket / Gömlek)|Minimalist / Modern|Spor / Rahat"},
    {"Prada L'Homme", "Prada", "EDT", "Çiçeksi / Temiz", "Neroli, Karabiber, Kakule", "İris, Menekşe, Sardunya", "Amber, Sedir, Sandal Ağacı", "4 Mevsim", 7, "Ten", "Orta / Designer", "Günlük / Ofis|İş Toplantısı / Sunum", "Takım Elbise / Smokin / Abiye|Minimalist / Modern"},
    {"YSL La Nuit de L'Homme", "Yves Saint Laurent", "EDT", "Oryantal / Baharatlı", "Kakule", "Lavanta, Bergamot, Sedir", "Vetiver, Kimyon", "Sonbahar / Kış", 6, "Ten", "Orta / Designer", "Romantik Akşam Yemeği|Resmi Davet / Düğün / Gala", "Smart Casual (Ceket / Gömlek)|Takım Elbise / Smokin / Abiye"},
    {"YSL Libre Intense", "Yves Saint Laurent", "EDP", "Çiçeksi / Oryantal", "Mandalina, Bergamot, Lavanta", "Portakal Çiçeği, Yasemin, Orkide", "Madagaskar Vanilyası, Tonka, Ambergris", "Sonbahar / Kış", 9, "Güçlü", "Orta / Designer", "Resmi Davet / Düğün / Gala|Romantik Akşam Yemeği", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)"},
    {"Coco Mademoiselle", "Chanel", "EDP", "Şipre / Çiçeksi", "Portakal, Mandalina, Bergamot", "Türk Gülü, Yasemin, Mimoza", "Paçuli, Beyaz Misk, Vanilya, Vetiver", "4 Mevsim", 9, "Orta", "Orta / Designer", "Günlük / Ofis|Resmi Davet / Düğün / Gala|İş Toplantısı / Sunum", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)|Minimalist / Modern"},
    {"Tom Ford Oud Wood", "Tom Ford", "EDP", "Odunsu / Oryantal", "Gül Ağacı, Kakule, Biber", "Ud (Oud), Sandal Ağacı, Vetiver", "Tonka Fasulyesi, Vanilya, Amber", "Sonbahar / Kış", 8, "Orta", "Niş / Lüks", "Resmi Davet / Düğün / Gala|İş Toplantısı / Sunum|Romantik Akşam Yemeği", "Takım Elbise / Smokin / Abiye|Minimalist / Modern"},
    {"Nishane Hacivat", "Nishane", "Extrait", "Şipre / Meyvemsi", "Ananas, Greyfurt, Bergamot", "Sedir, Paçuli, Yasemin", "Meşe Yosunu, Odunsu Notalar", "4 Mevsim", 11, "Güçlü", "Niş / Lüks", "Resmi Davet / Düğün / Gala|Açık Hava / Bahçe / Yaz Gecesi|İş Toplantısı / Sunum", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)"},
    {"Nishane Ani", "Nishane", "Extrait", "Oryantal / Gurme", "Zencefil, Bergamot, Pembe Biber", "Kakule, Türk Gülü, Frenk Üzümü", "Vanilya, Benzoin, Sandal Ağacı, Ambergris", "Sonbahar / Kış", 11, "Güçlü", "Niş / Lüks", "Romantik Akşam Yemeği|Resmi Davet / Düğün / Gala", "Takım Elbise / Smokin / Abiye|Bohem / Doğal Kumaşlar"},
    {"Creed Aventus", "Creed", "EDP", "Şipre / Meyvemsi", "Ananas, Bergamot, Frenk Üzümü, Elma", "Huş Ağacı, Paçuli, Yasemin", "Misk, Meşe Yosunu, Ambergris, Vanilya", "4 Mevsim", 9, "Güçlü", "Niş / Lüks", "İş Toplantısı / Sunum|Resmi Davet / Düğün / Gala|Günlük / Ofis", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)"},
    {"MFK Gentle Fluidity Silver", "Maison Francis Kurkdjian", "EDP", "Aromatik / Fougère", "Ardıç Meyvesi, Muskat, Kişniş", "Aromatik Akorlar", "Misk, Amber Ağacı, Hafif Vanilya", "4 Mevsim", 9, "Orta", "Niş / Lüks", "Günlük / Ofis|İş Toplantısı / Sunum|Açık Hava / Bahçe / Yaz Gecesi", "Minimalist / Modern|Takım Elbise / Smokin / Abiye"},
    {"Jo Malone Wood Sage & Sea Salt", "Jo Malone", "EDC", "Akuatik / Aromatik", "Ambrette Tohumu", "Deniz Tuzu", "Adaçayı, Greyfurt, Kırmızı Yosun", "İlkbahar / Yaz", 5, "Ten", "Orta / Designer", "Günlük / Ofis|Spor / Hafta Sonu|Açık Hava / Bahçe / Yaz Gecesi", "Minimalist / Modern|Bohem / Doğal Kumaşlar|Spor / Rahat"},
    {"By the Fireplace", "Maison Margiela", "EDT", "Gurme / Odunsu", "Karanfil, Pembe Biber, Portakal Çiçeği", "Kestane, Guaiac Ağacı, Ardıç", "Vanilya, Peru Balsamı, Kaşmir", "Sonbahar / Kış", 8, "Orta", "Orta / Designer", "Romantik Akşam Yemeği|Spor / Hafta Sonu", "Bohem / Doğal Kumaşlar|Smart Casual (Ceket / Gömlek)"},
    {"Byredo Bal d'Afrique", "Byredo", "EDP", "Odunsu / Narenciye", "Bergamot, Limon, Afrika Kadife Çiçeği", "Menekşe, Yasemin, Siklamen", "Vetiver, Misk, Amber, Sedir", "İlkbahar / Yaz", 7, "Orta", "Niş / Lüks", "Açık Hava / Bahçe / Yaz Gecesi|Günlük / Ofis", "Bohem / Doğal Kumaşlar|Minimalist / Modern|Smart Casual (Ceket / Gömlek)"},
    {"Diptyque Philosykos", "Diptyque", "EDP", "Aromatik / Yeşil", "İncir Yaprağı, İncir", "Yeşil Notalar, Hindistan Cevizi", "İncir Ağacı, Sedir, Odunsu Notalar", "İlkbahar / Yaz", 7, "Ten", "Niş / Lüks", "Açık Hava / Bahçe / Yaz Gecesi|Günlük / Ofis|Spor / Hafta Sonu", "Bohem / Doğal Kumaşlar|Minimalist / Modern"},
    {"Versace Pour Homme", "Versace", "EDT", "Narenciye / Aromatik", "Limon, Bergamot, Neroli", "Sümbül, Sedir, Adaçayı", "Tonka Fasulyesi, Misk, Amber", "İlkbahar / Yaz", 6, "Orta", "Ekonomik", "Günlük / Ofis|Spor / Hafta Sonu|Açık Hava / Bahçe / Yaz Gecesi", "Spor / Rahat|Minimalist / Modern|Smart Casual (Ceket / Gömlek)"},
    {"Montblanc Explorer", "Montblanc", "EDP", "Odunsu / Aromatik", "Bergamot, Pembe Biber, Adaçayı", "Haiti Vetiveri, Deri", "Ambroxan, Akigalawood, Paçuli, Kakao", "4 Mevsim", 7, "Orta", "Ekonomik", "Günlük / Ofis|İş Toplantısı / Sunum|Spor / Hafta Sonu", "Smart Casual (Ceket / Gömlek)|Spor / Rahat"},
    {"Zara Vibrant Leather", "Zara", "EDP", "Odunsu / Narenciye", "Bergamot, Limon", "Bambu", "Deri, Paçuli, Papirüs", "İlkbahar / Yaz", 5, "Ten", "Ekonomik", "Günlük / Ofis|Spor / Hafta Sonu", "Spor / Rahat|Minimalist / Modern"},
    {"Guerlain L'Homme Idéal EDP", "Guerlain", "EDP", "Oryantal / Gurme", "Badem, Baharatlar, Lavanta, Bergamot", "Vişne, Vanilya, Tütsü, Gül", "Deri, Sandal Ağacı, Tonka", "Sonbahar / Kış", 8, "Orta", "Orta / Designer", "Romantik Akşam Yemeği|Resmi Davet / Düğün / Gala", "Smart Casual (Ceket / Gömlek)|Takım Elbise / Smokin / Abiye"},
    {"Hermès Un Jardin sur le Nil", "Hermès", "EDT", "Narenciye / Yeşil", "Yeşil Mango, Greyfurt, Havuç", "Nilüfer, Kamış, Portakal", "Tütsü, Çınar Ağacı, Misk, İris", "İlkbahar / Yaz", 6, "Ten", "Orta / Designer", "Açık Hava / Bahçe / Yaz Gecesi|Günlük / Ofis", "Bohem / Doğal Kumaşlar|Minimalist / Modern"},
    {"Ombré Leather", "Tom Ford", "EDP", "Deri / Şipre", "Kakule", "Deri, Arap Yasemini", "Amber, Meşe Yosunu, Paçuli", "Sonbahar / Kış", 10, "Güçlü", "Niş / Lüks", "Resmi Davet / Düğün / Gala|Romantik Akşam Yemeği", "Takım Elbise / Smokin / Abiye|Smart Casual (Ceket / Gömlek)"},
    {"Nautica Voyage", "Nautica", "EDT", "Akuatik", "Yeşil Yapraklar, Elma", "Nilüfer, Mimoza", "Misk, Sedir, Meşe Yosunu, Amber", "İlkbahar / Yaz", 5, "Ten", "Ekonomik", "Spor / Hafta Sonu|Açık Hava / Bahçe / Yaz Gecesi", "Spor / Rahat"}
};

struct ScentGuideEntry {
    const char *title;
    const char *badge;
    const char *body;
};

constexpr ScentGuideEntry kScentGuide[] = {
    {"Konsantrasyon Farkları (EDC · EDT · EDP · Extrait)", "Kalıcılık Temeli", "EDC (%2–5 yağ, 2–3 sa): Ferah ve hafif.\nEDT (%5–15 yağ, 4–6 sa): Üst notaları canlı, günlük/yazlık.\nEDP (%15–20 yağ, 7–9 sa): Dengeli derinlik, dört mevsim & akşam.\nParfum / Extrait (%20–35 yağ, 10+ sa): Yüksek kalıcılık, daha yakın ama zengin iz."},
    {"Doğru Uygulama & Fıs Rütuşu", "Ortam Nezaketi", "• Kapalı ofis veya toplantı: 2–3 fıs (boyun yanları / ense), ten kokusuna yakın.\n• Resmi davet / akşam yemeği: 3–4 fıs, giysiden 20 cm uzaktan.\n• Açık hava / yaz gecesi: 4–5 fıs ferah EDT/EDP.\n• Bilekleri birbirine sürtmek üst notaları hızla parçalar — sıktıktan sonra kurumaya bırakın."},
    {"Katmanlama (Layering) Kuralları", "Koku Mimarisi", "1) Önce ağır/baz kokuyu (ör. odunsu/amber), üzerine hafif/ferah kokuyu (narenciye/çiçeksi) sıkın.\n2) Kokusuz nemlendirici sürülmüş nemli ten, parfüm kalıcılığını %30–40 artırır.\n3) İki farklı güçlü baharatlı/tatlı kokuyu üst üste bindirmekten kaçının."},
    {"Saklama Koşulları", "Ömür Koruma", "Parfümleri banyoda (sıcaklık + nem dalgalanması) veya doğrudan güneş gören rafta tutmayın. Serin, karanlık çekmece veya dolapta orijinal kutusunda saklanan parfüm yıllarca bozulmaz."}
};

QString normalizeLocalPath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

bool seasonMatches(const QString &perfumeSeason, const QString &targetSeason)
{
    if (perfumeSeason.contains(QStringLiteral("4 Mevsim"), Qt::CaseInsensitive)
        || targetSeason.contains(QStringLiteral("4 Mevsim"), Qt::CaseInsensitive)) {
        return true;
    }
    if (targetSeason.contains(QStringLiteral("Yaz")) && perfumeSeason.contains(QStringLiteral("Yaz"))) return true;
    if (targetSeason.contains(QStringLiteral("Bahar")) && (perfumeSeason.contains(QStringLiteral("İlkbahar")) || perfumeSeason.contains(QStringLiteral("Sonbahar")))) return true;
    if (targetSeason.contains(QStringLiteral("Sonbahar")) && perfumeSeason.contains(QStringLiteral("Sonbahar"))) return true;
    if (targetSeason.contains(QStringLiteral("Kış")) && perfumeSeason.contains(QStringLiteral("Kış"))) return true;
    return false;
}

QString buildSprayRefinement(const QString &occasion, const QString &dressCode, const QString &sillage, const QString &conc)
{
    if (occasion.contains(QStringLiteral("Ofis")) || occasion.contains(QStringLiteral("Toplantı"))) {
        return QStringLiteral("Kapalı iş ortamı rütuşu: %1 (%2) için 2–3 fıs (kulak arkası / ense) yeterli; zarif ve rahatsız etmeyen mesafe korur.").arg(conc, sillage);
    }
    if (occasion.contains(QStringLiteral("Resmi")) || dressCode.contains(QStringLiteral("Takım"))) {
        return QStringLiteral("Resmi davet & şık giyim rütuşu: 3 fıs (boyun yanları + ceket astarı/ense); %1 yayılımla akılda kalıcı ama ağırlaşmayan imza bırakır.").arg(sillage.toLower());
    }
    if (occasion.contains(QStringLiteral("Romantik"))) {
        return QStringLiteral("Yakın mesafe rütuşu: 2–3 fıs boyun ve bilek içi (sürtmeden); yakınlaştıkça hissedilen sıcak etki sağlar.");
    }
    if (occasion.contains(QStringLiteral("Açık Hava"))) {
        return QStringLiteral("Açık hava rütuşu: Rüzgar dağılımı için 4–5 fıs (boyun + omuz/yaka çevresi) idealdir.");
    }
    return QStringLiteral("Günlük rütuş: 3–4 fıs temiz ve nemlendirilmiş tene uygulayın.");
}

} // namespace

ScentLabEngine::ScentLabEngine(const QString &customStorageDir, QObject *parent)
    : QObject(parent)
{
    if (!customStorageDir.trimmed().isEmpty()) {
        m_storageDir = customStorageDir.trimmed();
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_storageDir = QDir(base).filePath(QStringLiteral("zethropol/scent-lab"));
    }
    QDir().mkpath(m_storageDir);
    m_storageFilePath = QDir(m_storageDir).filePath(QStringLiteral("scentlab.json"));

    loadFromDisk();
    ensureSampleData();
    setStatus(QStringLiteral("ScentLab hazır — koku koleksiyonu ve Koku DNA'nız yerelde saklanır."));
}

void ScentLabEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusChanged();
}

QStringList ScentLabEngine::scentFamilies() const
{
    return {
        QStringLiteral("Odunsu"),
        QStringLiteral("Narenciye / Aromatik"),
        QStringLiteral("Oryantal / Amber"),
        QStringLiteral("Çiçeksi"),
        QStringLiteral("Gurme"),
        QStringLiteral("Akuatik"),
        QStringLiteral("Deri / Şipre"),
        QStringLiteral("Aromatik / Fougère")
    };
}

QStringList ScentLabEngine::concentrations() const
{
    return {QStringLiteral("EDC"), QStringLiteral("EDT"), QStringLiteral("EDP"), QStringLiteral("Parfum"), QStringLiteral("Extrait")};
}

QStringList ScentLabEngine::seasons() const
{
    return {QStringLiteral("4 Mevsim"), QStringLiteral("İlkbahar / Yaz"), QStringLiteral("Sonbahar / Kış"), QStringLiteral("İlkbahar / Sonbahar")};
}

QStringList ScentLabEngine::sillageLevels() const
{
    return {QStringLiteral("Ten"), QStringLiteral("Orta"), QStringLiteral("Güçlü")};
}

QStringList ScentLabEngine::priceTiers() const
{
    return {QStringLiteral("Tümü"), QStringLiteral("Ekonomik"), QStringLiteral("Orta / Designer"), QStringLiteral("Niş / Lüks")};
}

QStringList ScentLabEngine::occasions() const
{
    return {
        QStringLiteral("Günlük / Ofis"),
        QStringLiteral("Resmi Davet / Düğün / Gala"),
        QStringLiteral("Romantik Akşam Yemeği"),
        QStringLiteral("İş Toplantısı / Sunum"),
        QStringLiteral("Açık Hava / Bahçe / Yaz Gecesi"),
        QStringLiteral("Spor / Hafta Sonu")
    };
}

QStringList ScentLabEngine::dressCodes() const
{
    return {
        QStringLiteral("Takım Elbise / Smokin / Abiye"),
        QStringLiteral("Smart Casual (Ceket / Gömlek)"),
        QStringLiteral("Minimalist / Modern"),
        QStringLiteral("Spor / Rahat"),
        QStringLiteral("Bohem / Doğal Kumaşlar")
    };
}

QStringList ScentLabEngine::desiredImpacts() const
{
    return {
        QStringLiteral("Zarif & Mesafeli (Ten Kokusu)"),
        QStringLiteral("Fark Edilen & Dengeli"),
        QStringLiteral("İmza & Akılda Kalıcı")
    };
}

void ScentLabEngine::setDislikedNotes(const QString &notes)
{
    if (m_dislikedNotes == notes) return;
    m_dislikedNotes = notes;
    saveToDisk();
    emit dataChanged();
}

void ScentLabEngine::setPreferredSeason(const QString &season)
{
    if (m_preferredSeason == season) return;
    m_preferredSeason = season;
    saveToDisk();
    emit dataChanged();
}

void ScentLabEngine::setBudgetTier(const QString &tier)
{
    if (m_budgetTier == tier) return;
    m_budgetTier = tier;
    saveToDisk();
    emit dataChanged();
}

void ScentLabEngine::setMinLongevityHours(int hours)
{
    const int c = std::clamp(hours, 2, 12);
    if (m_minLongevityHours == c) return;
    m_minLongevityHours = c;
    saveToDisk();
    emit dataChanged();
}

void ScentLabEngine::ensureSampleData()
{
    if (!m_collection.isEmpty()) return;
    m_collection.append({
        QStringLiteral("pf-sample-1"),
        QStringLiteral("Bleu de Chanel"),
        QStringLiteral("Chanel"),
        QStringLiteral("EDP"),
        QStringLiteral("Odunsu"),
        QStringLiteral("Greyfurt, Limon, Nane"),
        QStringLiteral("Zencefil, Yasemin"),
        QStringLiteral("Tütsü, Sedir, Sandal Ağacı, Amber"),
        QStringLiteral("4 Mevsim"),
        8,
        QStringLiteral("Orta"),
        QStringLiteral("Orta / Designer"),
        9.0,
        5,
        QDate::currentDate().addDays(-1).toString(Qt::ISODate),
        QStringLiteral("Ofis ve davetlerde risksiz imza koku.")
    });
    saveToDisk();
}

QStringList ScentLabEngine::parsedDislikedTokens() const
{
    QStringList out;
    const QStringList raw = m_dislikedNotes.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &r : raw) {
        const QString t = r.trimmed().toLower();
        if (t.size() >= 2) out.append(t);
    }
    return out;
}

bool ScentLabEngine::containsDislikedNote(const QString &allNotesLower, const QStringList &disliked) const
{
    for (const QString &d : disliked) {
        if (allNotesLower.contains(d)) return true;
    }
    return false;
}

bool ScentLabEngine::ownsPerfume(const QString &name, const QString &brand) const
{
    for (const auto &p : m_collection) {
        if (p.name.compare(name, Qt::CaseInsensitive) == 0 && p.brand.compare(brand, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

QMap<QString, double> ScentLabEngine::computeFamilyWeights() const
{
    QMap<QString, double> weights;
    for (const auto &p : m_collection) {
        // Higher rating + more wears -> stronger affinity in Scent DNA
        const double score = std::max(0.5, (p.rating - 4.0)) * (1.0 + p.wearCount * 0.35);
        const QStringList parts = p.family.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        for (const QString &part : parts) {
            const QString k = part.trimmed();
            if (!k.isEmpty()) weights[k] += score;
        }
    }
    return weights;
}

QVariantMap ScentLabEngine::scentDna() const
{
    const QMap<QString, double> famW = computeFamilyWeights();
    QList<QPair<double, QString>> sortedFam;
    for (auto it = famW.cbegin(); it != famW.cend(); ++it) {
        sortedFam.append({it.value(), it.key()});
    }
    std::sort(sortedFam.begin(), sortedFam.end(), [](const auto &a, const auto &b) { return a.first > b.first; });

    QStringList topFamilies;
    for (int i = 0; i < std::min<int>(3, sortedFam.size()); ++i) topFamilies << sortedFam[i].second;

    // Extract most-loved notes from collection rated >= 7.5
    QMap<QString, int> noteCounts;
    int totalWears = 0;
    double avgLongevity = 0.0;
    for (const auto &p : m_collection) {
        totalWears += p.wearCount;
        avgLongevity += p.longevityHours;
        if (p.rating >= 7.5) {
            const QString combined = p.topNotes + QLatin1Char(',') + p.heartNotes + QLatin1Char(',') + p.baseNotes;
            for (const QString &n : combined.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                const QString clean = n.trimmed();
                if (!clean.isEmpty()) noteCounts[clean] += (1 + p.wearCount);
            }
        }
    }
    if (!m_collection.isEmpty()) avgLongevity /= static_cast<double>(m_collection.size());

    QList<QPair<int, QString>> sortedNotes;
    for (auto it = noteCounts.cbegin(); it != noteCounts.cend(); ++it) sortedNotes.append({it.value(), it.key()});
    std::sort(sortedNotes.begin(), sortedNotes.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    QStringList topNotes;
    for (int i = 0; i < std::min<int>(6, sortedNotes.size()); ++i) topNotes << sortedNotes[i].second;

    QVariantMap dna;
    dna.insert(QStringLiteral("collectionCount"), m_collection.size());
    dna.insert(QStringLiteral("totalWears"), totalWears);
    dna.insert(QStringLiteral("avgLongevity"), QString::number(avgLongevity, 'f', 1));
    dna.insert(QStringLiteral("topFamilies"), topFamilies.isEmpty() ? QStringLiteral("Henüz veri yok") : topFamilies.join(QStringLiteral(" · ")));
    dna.insert(QStringLiteral("topNotes"), topNotes.isEmpty() ? QStringLiteral("Parfüm ekledikçe öğrenilir") : topNotes.join(QStringLiteral(", ")));
    dna.insert(QStringLiteral("blacklistCount"), parsedDislikedTokens().size());
    return dna;
}

QVariantList ScentLabEngine::collection() const
{
    QVariantList out;
    for (const auto &p : m_collection) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), p.id);
        m.insert(QStringLiteral("name"), p.name);
        m.insert(QStringLiteral("brand"), p.brand);
        m.insert(QStringLiteral("concentration"), p.concentration);
        m.insert(QStringLiteral("family"), p.family);
        m.insert(QStringLiteral("topNotes"), p.topNotes);
        m.insert(QStringLiteral("heartNotes"), p.heartNotes);
        m.insert(QStringLiteral("baseNotes"), p.baseNotes);
        m.insert(QStringLiteral("season"), p.season);
        m.insert(QStringLiteral("longevityHours"), p.longevityHours);
        m.insert(QStringLiteral("sillage"), p.sillage);
        m.insert(QStringLiteral("priceTier"), p.priceTier);
        m.insert(QStringLiteral("rating"), p.rating);
        m.insert(QStringLiteral("wearCount"), p.wearCount);
        m.insert(QStringLiteral("lastWorn"), p.lastWornDateIso);
        m.insert(QStringLiteral("notes"), p.notes);
        out.append(m);
    }
    return out;
}

QString ScentLabEngine::addPerfume(const QString &name,
                                   const QString &brand,
                                   const QString &concentration,
                                   const QString &family,
                                   const QString &topNotes,
                                   const QString &heartNotes,
                                   const QString &baseNotes,
                                   const QString &season,
                                   int longevityHours,
                                   const QString &sillage,
                                   const QString &priceTier,
                                   double rating,
                                   const QString &notes)
{
    if (name.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Parfüm adı boş olamaz."));
        return {};
    }
    PerfumeEntry p;
    p.id = QStringLiteral("pf-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6);
    p.name = name.trimmed();
    p.brand = brand.trimmed().isEmpty() ? QStringLiteral("Belirtilmedi") : brand.trimmed();
    p.concentration = concentration.trimmed().isEmpty() ? QStringLiteral("EDP") : concentration.trimmed();
    p.family = family.trimmed().isEmpty() ? QStringLiteral("Odunsu") : family.trimmed();
    p.topNotes = topNotes.trimmed();
    p.heartNotes = heartNotes.trimmed();
    p.baseNotes = baseNotes.trimmed();
    p.season = season.trimmed().isEmpty() ? QStringLiteral("4 Mevsim") : season.trimmed();
    p.longevityHours = std::clamp(longevityHours, 1, 24);
    p.sillage = sillage.trimmed().isEmpty() ? QStringLiteral("Orta") : sillage.trimmed();
    p.priceTier = priceTier.trimmed().isEmpty() ? QStringLiteral("Orta / Designer") : priceTier.trimmed();
    p.rating = std::clamp(rating, 1.0, 10.0);
    p.notes = notes.trimmed();

    m_collection.prepend(p);
    saveToDisk();
    setStatus(QStringLiteral("Koleksiyona eklendi: %1 (%2) — Koku DNA'sı güncellendi.").arg(p.name, p.brand));
    emit dataChanged();
    return p.id;
}

bool ScentLabEngine::wearToday(const QString &perfumeId)
{
    for (auto &p : m_collection) {
        if (p.id == perfumeId) {
            ++p.wearCount;
            p.lastWornDateIso = QDate::currentDate().toString(Qt::ISODate);
            saveToDisk();
            setStatus(QStringLiteral("Bugün kullanıldı: %1 (Toplam %2 kez).").arg(p.name).arg(p.wearCount));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool ScentLabEngine::deletePerfume(const QString &perfumeId)
{
    for (int i = 0; i < m_collection.size(); ++i) {
        if (m_collection[i].id == perfumeId) {
            m_collection.removeAt(i);
            saveToDisk();
            setStatus(QStringLiteral("Parfüm koleksiyondan kaldırıldı."));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

// --- Occasion & Dress-Code Stylist ---

QVariantMap ScentLabEngine::recommendForOccasion(const QString &occasion,
                                                 const QString &dressCode,
                                                 const QString &season,
                                                 const QString &desiredImpact) const
{
    const QStringList disliked = parsedDislikedTokens();
    const QMap<QString, double> famW = computeFamilyWeights();

    // 1) Own Collection Match (Always prioritized!)
    QVariantMap bestOwn;
    double bestOwnScore = -1.0;
    for (const auto &p : m_collection) {
        double sc = 50.0 + (p.rating - 5.0) * 4.0;
        if (seasonMatches(p.season, season)) sc += 18.0;
        if (desiredImpact.contains(QStringLiteral("Ten")) && p.sillage == QStringLiteral("Ten")) sc += 14.0;
        else if (desiredImpact.contains(QStringLiteral("Dengeli")) && p.sillage == QStringLiteral("Orta")) sc += 14.0;
        else if (desiredImpact.contains(QStringLiteral("İmza")) && p.sillage == QStringLiteral("Güçlü")) sc += 14.0;

        if (dressCode.contains(QStringLiteral("Takım")) && (p.family.contains(QStringLiteral("Odunsu")) || p.family.contains(QStringLiteral("Oryantal")) || p.family.contains(QStringLiteral("Deri")) || p.family.contains(QStringLiteral("Şipre")))) sc += 12.0;
        if (dressCode.contains(QStringLiteral("Spor")) && (p.family.contains(QStringLiteral("Akuatik")) || p.family.contains(QStringLiteral("Narenciye")) || p.family.contains(QStringLiteral("Aromatik")))) sc += 12.0;

        const int pct = std::clamp(static_cast<int>(std::round(sc)), 55, 99);
        if (sc > bestOwnScore) {
            bestOwnScore = sc;
            bestOwn = {
                {QStringLiteral("name"), p.name},
                {QStringLiteral("brand"), p.brand},
                {QStringLiteral("family"), p.family},
                {QStringLiteral("matchPct"), pct},
                {QStringLiteral("sprayAdvice"), buildSprayRefinement(occasion, dressCode, p.sillage, p.concentration)},
                {QStringLiteral("notesSummary"), p.topNotes + QStringLiteral(" → ") + p.baseNotes}
            };
        }
    }

    // 2) Tailored Discovery Match (strictly excludes disliked notes!)
    QVariantMap bestDiscovery;
    double bestDiscScore = -1.0;
    for (const auto &ref : kCatalog) {
        const QString name = QString::fromUtf8(ref.name);
        const QString brand = QString::fromUtf8(ref.brand);
        const QString allNotes = (QString::fromUtf8(ref.topNotes) + QLatin1Char(',') + QString::fromUtf8(ref.heartNotes) + QLatin1Char(',') + QString::fromUtf8(ref.baseNotes)).toLower();
        if (containsDislikedNote(allNotes, disliked)) continue;

        double sc = 48.0;
        QStringList reasons;
        const QString occStr = QString::fromUtf8(ref.occasionsPipe);
        const QString dressStr = QString::fromUtf8(ref.dressCodesPipe);
        if (occStr.contains(occasion, Qt::CaseInsensitive)) { sc += 18.0; reasons << QStringLiteral("Ortam uyumlu"); }
        if (dressStr.contains(dressCode, Qt::CaseInsensitive)) { sc += 15.0; reasons << QStringLiteral("Giyim tarzına uyumlu"); }
        if (seasonMatches(QString::fromUtf8(ref.season), season)) { sc += 10.0; reasons << QStringLiteral("Mevsim uyumlu"); }

        // Scent DNA affinity boost
        const QString famStr = QString::fromUtf8(ref.family);
        for (const QString &part : famStr.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
            if (famW.value(part.trimmed(), 0.0) > 0.0) {
                sc += 10.0;
                reasons << QStringLiteral("Koku DNA'nda sevilen aile (%1)").arg(part.trimmed());
                break;
            }
        }
        if (ref.longevityHours >= m_minLongevityHours) sc += 5.0;
        if (m_budgetTier != QStringLiteral("Tümü") && QString::fromUtf8(ref.priceTier) == m_budgetTier) sc += 5.0;
        if (ownsPerfume(name, brand)) sc -= 15.0; // Prefer fresh discovery here

        if (sc > bestDiscScore) {
            bestDiscScore = sc;
            const int pct = std::clamp(static_cast<int>(std::round(sc)), 58, 99);
            bestDiscovery = {
                {QStringLiteral("name"), name},
                {QStringLiteral("brand"), brand},
                {QStringLiteral("concentration"), QString::fromUtf8(ref.concentration)},
                {QStringLiteral("family"), famStr},
                {QStringLiteral("priceTier"), QString::fromUtf8(ref.priceTier)},
                {QStringLiteral("longevityHours"), ref.longevityHours},
                {QStringLiteral("matchPct"), pct},
                {QStringLiteral("reason"), reasons.join(QStringLiteral(" · "))},
                {QStringLiteral("sprayAdvice"), buildSprayRefinement(occasion, dressCode, QString::fromUtf8(ref.sillage), QString::fromUtf8(ref.concentration))},
                {QStringLiteral("pyramid"), QStringLiteral("Üst: %1 | Kalp: %2 | Dip: %3").arg(QString::fromUtf8(ref.topNotes), QString::fromUtf8(ref.heartNotes), QString::fromUtf8(ref.baseNotes))}
            };
        }
    }

    return {
        {QStringLiteral("ownMatch"), bestOwn},
        {QStringLiteral("discoveryMatch"), bestDiscovery}
    };
}

// --- Anti-Spam Discovery Recommendations ---

QVariantList ScentLabEngine::discoveryRecommendations() const
{
    const QStringList disliked = parsedDislikedTokens();
    const QMap<QString, double> famW = computeFamilyWeights();

    struct Scored {
        double score = 0.0;
        QVariantMap map;
    };
    QList<Scored> ranked;

    for (const auto &ref : kCatalog) {
        const QString name = QString::fromUtf8(ref.name);
        const QString brand = QString::fromUtf8(ref.brand);
        if (ownsPerfume(name, brand)) continue;

        const QString allNotes = (QString::fromUtf8(ref.topNotes) + QLatin1Char(',') + QString::fromUtf8(ref.heartNotes) + QLatin1Char(',') + QString::fromUtf8(ref.baseNotes)).toLower();
        if (containsDislikedNote(allNotes, disliked)) continue; // Strict blacklist exclusion!

        double sc = 55.0;
        QStringList reasons;
        const QString famStr = QString::fromUtf8(ref.family);
        for (const QString &part : famStr.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
            const double w = famW.value(part.trimmed(), 0.0);
            if (w > 0.0) {
                sc += std::min(22.0, 8.0 + w * 0.6);
                reasons << QStringLiteral("Sevdiğin '%1' ailesi").arg(part.trimmed());
                break;
            }
        }
        if (seasonMatches(QString::fromUtf8(ref.season), m_preferredSeason)) {
            sc += 10.0;
            reasons << QStringLiteral("%1 uyumlu").arg(QString::fromUtf8(ref.season));
        }
        if (ref.longevityHours >= m_minLongevityHours) {
            sc += 8.0;
            reasons << QStringLiteral("%1+ sa kalıcılık").arg(ref.longevityHours);
        }
        if (m_budgetTier != QStringLiteral("Tümü")) {
            if (QString::fromUtf8(ref.priceTier) == m_budgetTier) {
                sc += 10.0;
                reasons << QStringLiteral("Bütçe uyumlu (%1)").arg(m_budgetTier);
            } else {
                sc -= 12.0;
            }
        }
        if (!disliked.isEmpty()) {
            reasons << QStringLiteral("Kara liste notası yok ✓");
        }

        const int pct = std::clamp(static_cast<int>(std::round(sc)), 52, 99);
        QVariantMap m;
        m.insert(QStringLiteral("name"), name);
        m.insert(QStringLiteral("brand"), brand);
        m.insert(QStringLiteral("concentration"), QString::fromUtf8(ref.concentration));
        m.insert(QStringLiteral("family"), famStr);
        m.insert(QStringLiteral("topNotes"), QString::fromUtf8(ref.topNotes));
        m.insert(QStringLiteral("heartNotes"), QString::fromUtf8(ref.heartNotes));
        m.insert(QStringLiteral("baseNotes"), QString::fromUtf8(ref.baseNotes));
        m.insert(QStringLiteral("season"), QString::fromUtf8(ref.season));
        m.insert(QStringLiteral("longevityHours"), ref.longevityHours);
        m.insert(QStringLiteral("sillage"), QString::fromUtf8(ref.sillage));
        m.insert(QStringLiteral("priceTier"), QString::fromUtf8(ref.priceTier));
        m.insert(QStringLiteral("matchPct"), pct);
        m.insert(QStringLiteral("reason"), reasons.join(QStringLiteral(" · ")));
        ranked.append({sc, m});
    }

    std::sort(ranked.begin(), ranked.end(), [](const Scored &a, const Scored &b) { return a.score > b.score; });

    QVariantList out;
    // Curated, focused top 8 (not an overwhelming spam catalog!)
    const int limit = std::min<int>(8, ranked.size());
    for (int i = 0; i < limit; ++i) out.append(ranked[i].map);
    return out;
}

// --- Test / Decant List ---

QVariantList ScentLabEngine::testList() const
{
    QVariantList out;
    for (const auto &it : m_testList) {
        out.append(QVariantMap{
            {QStringLiteral("id"), it.id},
            {QStringLiteral("name"), it.name},
            {QStringLiteral("brand"), it.brand},
            {QStringLiteral("reason"), it.reason},
            {QStringLiteral("tested"), it.tested}
        });
    }
    return out;
}

bool ScentLabEngine::addToTestList(const QString &name, const QString &brand, const QString &reason)
{
    if (name.trimmed().isEmpty()) return false;
    for (const auto &it : m_testList) {
        if (it.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0) {
            setStatus(QStringLiteral("'%1' zaten denenecekler listesinde.").arg(name.trimmed()));
            return false;
        }
    }
    m_testList.prepend({QStringLiteral("tst-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                        name.trimmed(), brand.trimmed(), reason.trimmed(), false});
    saveToDisk();
    setStatus(QStringLiteral("Denenecekler (Decant) listesine eklendi: %1").arg(name.trimmed()));
    emit dataChanged();
    return true;
}

bool ScentLabEngine::toggleTestItem(const QString &itemId)
{
    for (auto &it : m_testList) {
        if (it.id == itemId) {
            it.tested = !it.tested;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool ScentLabEngine::deleteTestItem(const QString &itemId)
{
    for (int i = 0; i < m_testList.size(); ++i) {
        if (m_testList[i].id == itemId) {
            m_testList.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QVariantList ScentLabEngine::scentGuide() const
{
    QVariantList out;
    for (const auto &g : kScentGuide) {
        out.append(QVariantMap{
            {QStringLiteral("title"), QString::fromUtf8(g.title)},
            {QStringLiteral("badge"), QString::fromUtf8(g.badge)},
            {QStringLiteral("body"), QString::fromUtf8(g.body)}
        });
    }
    return out;
}

// --- Persistence & Export ---

bool ScentLabEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("dislikedNotes"), m_dislikedNotes);
    root.insert(QStringLiteral("preferredSeason"), m_preferredSeason);
    root.insert(QStringLiteral("budgetTier"), m_budgetTier);
    root.insert(QStringLiteral("minLongevityHours"), m_minLongevityHours);

    QJsonArray cArr;
    for (const auto &p : m_collection) {
        cArr.append(QJsonObject{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("name"), p.name},
            {QStringLiteral("brand"), p.brand},
            {QStringLiteral("concentration"), p.concentration},
            {QStringLiteral("family"), p.family},
            {QStringLiteral("topNotes"), p.topNotes},
            {QStringLiteral("heartNotes"), p.heartNotes},
            {QStringLiteral("baseNotes"), p.baseNotes},
            {QStringLiteral("season"), p.season},
            {QStringLiteral("longevityHours"), p.longevityHours},
            {QStringLiteral("sillage"), p.sillage},
            {QStringLiteral("priceTier"), p.priceTier},
            {QStringLiteral("rating"), p.rating},
            {QStringLiteral("wearCount"), p.wearCount},
            {QStringLiteral("lastWornDateIso"), p.lastWornDateIso},
            {QStringLiteral("notes"), p.notes}
        });
    }
    root.insert(QStringLiteral("collection"), cArr);

    QJsonArray tArr;
    for (const auto &t : m_testList) {
        tArr.append(QJsonObject{
            {QStringLiteral("id"), t.id},
            {QStringLiteral("name"), t.name},
            {QStringLiteral("brand"), t.brand},
            {QStringLiteral("reason"), t.reason},
            {QStringLiteral("tested"), t.tested}
        });
    }
    root.insert(QStringLiteral("testList"), tArr);

    QDir().mkpath(m_storageDir);
    QSaveFile f(m_storageFilePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

void ScentLabEngine::loadFromDisk()
{
    QFile f(m_storageFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    m_dislikedNotes = root.value(QStringLiteral("dislikedNotes")).toString();
    if (root.contains(QStringLiteral("preferredSeason"))) m_preferredSeason = root.value(QStringLiteral("preferredSeason")).toString();
    if (root.contains(QStringLiteral("budgetTier"))) m_budgetTier = root.value(QStringLiteral("budgetTier")).toString();
    if (root.contains(QStringLiteral("minLongevityHours"))) m_minLongevityHours = root.value(QStringLiteral("minLongevityHours")).toInt(6);

    m_collection.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("collection")).toArray()) {
        const QJsonObject o = v.toObject();
        m_collection.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("name")).toString(),
            o.value(QStringLiteral("brand")).toString(),
            o.value(QStringLiteral("concentration")).toString(),
            o.value(QStringLiteral("family")).toString(),
            o.value(QStringLiteral("topNotes")).toString(),
            o.value(QStringLiteral("heartNotes")).toString(),
            o.value(QStringLiteral("baseNotes")).toString(),
            o.value(QStringLiteral("season")).toString(),
            o.value(QStringLiteral("longevityHours")).toInt(7),
            o.value(QStringLiteral("sillage")).toString(),
            o.value(QStringLiteral("priceTier")).toString(),
            o.value(QStringLiteral("rating")).toDouble(8.0),
            o.value(QStringLiteral("wearCount")).toInt(0),
            o.value(QStringLiteral("lastWornDateIso")).toString(),
            o.value(QStringLiteral("notes")).toString()
        });
    }

    m_testList.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("testList")).toArray()) {
        const QJsonObject o = v.toObject();
        m_testList.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("name")).toString(),
            o.value(QStringLiteral("brand")).toString(),
            o.value(QStringLiteral("reason")).toString(),
            o.value(QStringLiteral("tested")).toBool(false)
        });
    }
}

bool ScentLabEngine::exportCollectionHtml(const QString &filePath)
{
    const QString target = normalizeLocalPath(filePath);
    if (target.isEmpty()) return false;
    const QVariantMap dna = scentDna();

    QStringList rows;
    for (const auto &p : m_collection) {
        rows << QStringLiteral("<tr><td><b>%1</b> (%2 · %3)</td><td>%4</td><td>%5 / %6 / %7</td><td>%8 · %9 sa</td><td>%10/10 (%11 kez)</td></tr>")
                    .arg(p.name.toHtmlEscaped(), p.brand.toHtmlEscaped(), p.concentration.toHtmlEscaped(),
                         p.family.toHtmlEscaped(), p.topNotes.toHtmlEscaped(), p.heartNotes.toHtmlEscaped(), p.baseNotes.toHtmlEscaped(),
                         p.season.toHtmlEscaped(), QString::number(p.longevityHours), QString::number(p.rating, 'f', 1), QString::number(p.wearCount));
    }

    const QString html = QStringLiteral(
        "<!DOCTYPE html><html lang='tr'><head><meta charset='UTF-8'><title>Zethropol ScentLab — Koleksiyon & Koku DNA</title>"
        "<style>body{font-family:'Noto Sans',sans-serif;color:#0B132B;margin:24px;} "
        ".hdr{background:#0B132B;color:#F0F4FF;padding:16px 20px;border-radius:10px;border-left:5px solid #F59E0B;} "
        ".hdr h1{margin:0;font-size:20px;color:#F59E0B;} "
        "table{width:100%%;border-collapse:collapse;margin-top:12px;font-size:13px;} th,td{border:1px solid #CBD5E1;padding:6px 8px;text-align:left;} th{background:#EAF1FB;}</style></head><body>"
        "<div class='hdr'><h1>Zethropol ScentLab — Koku DNA'm & Parfüm Koleksiyonum</h1>"
        "<div>Favori Aileler: %1 · Favori Notalar: %2 · %3</div></div>"
        "<table><thead><tr><th>Parfüm</th><th>Aile</th><th>Üst / Kalp / Dip Notalar</th><th>Mevsim & Kalıcılık</th><th>Puan & Kullanım</th></tr></thead><tbody>%4</tbody></table></body></html>")
        .arg(dna.value(QStringLiteral("topFamilies")).toString().toHtmlEscaped(),
             dna.value(QStringLiteral("topNotes")).toString().toHtmlEscaped(),
             QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
             rows.join(QString()));

    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(html.toUtf8());
    const bool ok = f.commit();
    setStatus(ok ? QStringLiteral("Koleksiyon özeti dışa aktarıldı: %1").arg(QFileInfo(target).fileName())
                 : QStringLiteral("Özet kaydedilemedi."));
    return ok;
}

bool ScentLabEngine::exportBackupJson(const QString &filePath)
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

bool ScentLabEngine::importBackupJson(const QString &filePath)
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
    setStatus(QStringLiteral("ScentLab yedeği geri yüklendi."));
    emit dataChanged();
    return true;
}

QString ScentLabEngine::defaultExportDirectory() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return docs.isEmpty() ? m_storageDir : docs;
}
