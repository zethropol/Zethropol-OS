#include "FermentLabEngine.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

QString stripHtmlTags(QString s)
{
    s.remove(QRegularExpression(QStringLiteral("<script[^>]*>.*?</script>"),
                                QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption));
    s.remove(QRegularExpression(QStringLiteral("<style[^>]*>.*?</style>"),
                                QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption));
    s.remove(QRegularExpression(QStringLiteral("<[^>]+>")));
    s.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    s.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    s.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    s.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    s.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    s.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    s.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return s.trimmed();
}

QString inferCategoryFromText(const QString &text)
{
    const QString low = text.toLower();
    if (low.contains(QStringLiteral("ekşi maya")) || low.contains(QStringLiteral("eksi maya")) || low.contains(QStringLiteral("sourdough"))) {
        return QStringLiteral("Ekşi Maya");
    }
    if (low.contains(QStringLiteral("yoğurt")) || low.contains(QStringLiteral("yogurt"))) {
        return QStringLiteral("Yoğurt");
    }
    if (low.contains(QStringLiteral("kefir"))) {
        return QStringLiteral("Kefir");
    }
    if (low.contains(QStringLiteral("kombucha")) || low.contains(QStringLiteral("kombuça"))) {
        return QStringLiteral("Kombucha");
    }
    if (low.contains(QStringLiteral("turşu")) || low.contains(QStringLiteral("tursu"))
        || low.contains(QStringLiteral("kimchi")) || low.contains(QStringLiteral("sauerkraut"))
        || low.contains(QStringLiteral("pickle"))) {
        return QStringLiteral("Turşu");
    }
    if (low.contains(QStringLiteral("sirke")) || low.contains(QStringLiteral("vinegar"))
        || low.contains(QStringLiteral("şalgam")) || low.contains(QStringLiteral("salgam"))
        || low.contains(QStringLiteral("boza"))) {
        return QStringLiteral("Sirke & İçecek");
    }
    return QStringLiteral("Diğer");
}

QString formatDurationTr(double hours)
{
    if (hours <= 0.0) {
        return QStringLiteral("0 dk");
    }
    if (hours < 1.0) {
        return QStringLiteral("%1 dk").arg(qMax(1, static_cast<int>(std::round(hours * 60.0))));
    }
    if (hours >= 48.0) {
        const int days = static_cast<int>(hours / 24.0);
        const int remHours = static_cast<int>(std::round(hours - days * 24.0));
        return remHours > 0
            ? QStringLiteral("%1 gün %2 sa").arg(days).arg(remHours)
            : QStringLiteral("%1 gün").arg(days);
    }
    const int wholeHours = static_cast<int>(hours);
    const int mins = static_cast<int>(std::round((hours - wholeHours) * 60.0));
    return mins > 0
        ? QStringLiteral("%1 sa %2 dk").arg(wholeHours).arg(mins)
        : QStringLiteral("%1 sa").arg(wholeHours);
}

QStringList extractStepsFromJsonLd(const QJsonValue &val)
{
    QStringList out;
    if (val.isString()) {
        const QString s = stripHtmlTags(val.toString());
        if (!s.isEmpty()) out << s;
    } else if (val.isArray()) {
        for (const QJsonValue &item : val.toArray()) {
            if (item.isString()) {
                const QString s = stripHtmlTags(item.toString());
                if (!s.isEmpty()) out << s;
            } else if (item.isObject()) {
                const QJsonObject obj = item.toObject();
                if (obj.contains(QStringLiteral("itemListElement"))) {
                    out.append(extractStepsFromJsonLd(obj.value(QStringLiteral("itemListElement"))));
                } else {
                    const QString txt = stripHtmlTags(obj.value(QStringLiteral("text")).toString());
                    if (!txt.isEmpty()) out << txt;
                }
            }
        }
    }
    return out;
}

bool findRecipeJsonObject(const QJsonValue &val, QJsonObject &out)
{
    if (val.isObject()) {
        const QJsonObject obj = val.toObject();
        const QJsonValue t = obj.value(QStringLiteral("@type"));
        if ((t.isString() && t.toString().compare(QStringLiteral("Recipe"), Qt::CaseInsensitive) == 0)
            || (t.isArray() && t.toArray().contains(QStringLiteral("Recipe")))) {
            out = obj;
            return true;
        }
        if (obj.contains(QStringLiteral("@graph"))) {
            if (findRecipeJsonObject(obj.value(QStringLiteral("@graph")), out)) {
                return true;
            }
        }
    } else if (val.isArray()) {
        for (const QJsonValue &item : val.toArray()) {
            if (findRecipeJsonObject(item, out)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

FermentLabEngine::FermentLabEngine(const QString &dataDirOverride, QObject *parent)
    : QObject(parent)
{
    QString baseDir = dataDirOverride.trimmed();
    if (baseDir.isEmpty()) {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (baseDir.isEmpty()) {
            baseDir = QDir::homePath() + QStringLiteral("/.local/share/zethropol-ferment-lab");
        }
    }
    QDir().mkpath(baseDir);
    m_dataFilePath = QDir(baseDir).filePath(QStringLiteral("ferment_lab_data.json"));

    seedBuiltinRecipes();
    loadState();

    m_tickTimer.setInterval(60000);
    connect(&m_tickTimer, &QTimer::timeout, this, [this]() {
        checkDueReminders(true);
        emit dataChanged();
    });
    m_tickTimer.start();
}

double FermentLabEngine::adjustedHoursForTemp(double baseHours, double idealTempC, double ambientTempC)
{
    if (baseHours <= 0.0) {
        return 0.0;
    }
    // Fermentation kinetics (Q10-inspired): ~1.35x faster per +5°C, slower per -5°C
    const double delta = idealTempC - ambientTempC;
    const double factor = std::clamp(std::pow(1.35, delta / 5.0), 0.45, 2.50);
    return std::max(0.25, baseHours * factor);
}

void FermentLabEngine::seedBuiltinRecipes()
{
    m_recipes.clear();

    auto add = [&](const QString &id, const QString &title, const QString &cat, const QString &summary,
                   double idealTemp, double burpH, const QStringList &ings, const QStringList &steps,
                   const QList<StageDef> &stages) {
        Recipe r;
        r.id = id;
        r.title = title;
        r.category = cat;
        r.summary = summary;
        r.idealTempC = idealTemp;
        r.burpIntervalHours = burpH;
        r.ingredients = ings;
        r.steps = steps;
        r.stages = stages;
        double sumH = 0.0;
        for (const auto &st : stages) sumH += st.targetHours;
        r.totalHours = sumH;
        r.builtin = true;
        m_recipes.append(r);
    };

    add(QStringLiteral("builtin-sourdough-start"),
        QStringLiteral("Ekşi Maya (7 Günlük Sıfırdan Başlatma)"),
        QStringLiteral("Ekşi Maya"),
        QStringLiteral("Tam çavdar/buğday unu ve klorsuz su ile sıfırdan güçlü, kabarcıklı ana maya oluşturma protokolü."),
        24.0, 0.0,
        {QStringLiteral("50 g tam çavdar veya tam buğday unu"), QStringLiteral("50 g klorsuz içme suyu (24°C)"), QStringLiteral("Günlük yenileme için 50 g un + 50 g su")},
        {QStringLiteral("1. Gün: 50 g un ve 50 g klorsuz suyu cam kavanozda karıştır, kapağı gevşek bırak."),
         QStringLiteral("2–3. Gün: İlk kabarcıklar ve hafif ekşi koku başlar; yarısını ayırıp 1:1:1 oranıyla besle."),
         QStringLiteral("4–6. Gün: Günde 1–2 kez 1:2:2 oranıyla besle; hacim düzenli 2x–2.5x olmaya başlar."),
         QStringLiteral("7. Gün: Beslemeden 4–6 saat sonra 2.5x kabarıp su testinde yüzüyorsa ekmek yapımına hazırdır.")},
        {{QStringLiteral("1. Gün — İlk Karışım"), 24.0, 0.0, QStringLiteral("50 g un + 50 g su")},
         {QStringLiteral("2–3. Gün — Aktivasyon"), 48.0, 0.0, QStringLiteral("Günlük 1:1:1 besleme")},
         {QStringLiteral("4–7. Gün — Güçlendirme"), 96.0, 0.0, QStringLiteral("1:2:2 besleme ile 2.5x kabarma")}});

    add(QStringLiteral("builtin-yogurt"),
        QStringLiteral("Ev Yoğurdu (Geleneksel 43°C Protokolü)"),
        QStringLiteral("Yoğurt"),
        QStringLiteral("Taş gibi kıvamlı, tatlı-ekşi dengeli ve probiyotik açısından zengin geleneksel ev yoğurdu."),
        43.0, 0.0,
        {QStringLiteral("2 L çiğ veya günlük pastörize tam yağlı süt"), QStringLiteral("2 yemek kaşığı (40 g) oda sıcaklığında canlı yoğurt mayası")},
        {QStringLiteral("Sütü 85°C'ye kadar ısıtıp 10 dk kısık ateşte tutarak protein yapısını güçlendir."),
         QStringLiteral("Sütü 43–45°C'ye soğut (serçe parmak 7 saniye yakmadan dayanmalı)."),
         QStringLiteral("Mayayı 2 kaşık ılık sütle inceltip tencereye yavaşça karıştır; kapağı kapatıp sar."),
         QStringLiteral("4–6 saat 43°C civarında sarsmadan mayala, ardından kapağı açık 12 saat buzdolabında dinlendir.")},
        {{QStringLiteral("İnkübasyon (43°C)"), 5.0, 0.0, QStringLiteral("Sarsmadan sıcak ortamda mayalama")},
         {QStringLiteral("Buzdolabı Dinlendirme"), 12.0, 0.0, QStringLiteral("Kıvamın tam oturması için soğuk dinlendirme")}});

    add(QStringLiteral("builtin-milk-kefir"),
        QStringLiteral("Süt Kefiri (24 Saatlik Probiyotik)"),
        QStringLiteral("Kefir"),
        QStringLiteral("Canlı kefir taneleriyle oda sıcaklığında hazırlanan kremamsı, hafif köpüklü probiyotik içecek."),
        22.0, 0.0,
        {QStringLiteral("500 ml tam yağlı süt (oda sıcaklığında)"), QStringLiteral("1 yemek kaşığı (15 g) canlı süt kefiri tanesi")},
        {QStringLiteral("Cam kavanoza kefir tanelerini ve oda sıcaklığındaki sütü ekle (metal süzgeç kullanma)."),
         QStringLiteral("Ağzını tülbent veya gevşek kapakla kapatıp karanlık, 20–24°C ortamda 18–24 saat beklet."),
         QStringLiteral("Hafif kıvamlanıp kenarlarda ince peynir altı suyu çizgileri görünce plastik süzgeçle süz."),
         QStringLiteral("İsteğe bağlı: Süzülen kefiri kapalı şişede 6–12 saat daha dinlendirip soğut.")},
        {{QStringLiteral("1F Oda Sıcaklığı Mayalama"), 24.0, 0.0, QStringLiteral("20–24°C karanlık ortamda")},
         {QStringLiteral("Soğutma & Dinlendirme"), 8.0, 0.0, QStringLiteral("Buzdolabında aroma dengelenmesi")}});

    add(QStringLiteral("builtin-water-kefir"),
        QStringLiteral("Su Kefiri (1F + 2F Meyveli Gazlanma)"),
        QStringLiteral("Kefir"),
        QStringLiteral("Sütsüz, doğal gazlı ve ferahlatıcı su kefiri (tibicos) fermantasyonu."),
        23.0, 12.0,
        {QStringLiteral("1 L klorsuz su"), QStringLiteral("50 g organik şeker (veya esmer şeker)"), QStringLiteral("3 yemek kaşığı su kefiri tanesi"), QStringLiteral("1 kuru incir veya 1 dilim limon (mineral kaynağı)")},
        {QStringLiteral("Şekeri klorsuz suda tamamen erit, kefir tanelerini ve kuru meyveyi ekle."),
         QStringLiteral("1F: 24–48 saat 22–25°C'de ağzı tülbentle kapalı fermente et, sonra taneleri süz."),
         QStringLiteral("2F: Süzülen sıvıyı basınca dayanıklı cam şişeye al, %15 meyve suyu ekle ve 24–36 saat gazlandır (her 12 saatte gaz kontrolü yap).")},
        {{QStringLiteral("1F Birincil Fermantasyon"), 36.0, 0.0, QStringLiteral("Şekerli mineral suda mayalama")},
         {QStringLiteral("2F Şişede Gazlanma"), 24.0, 12.0, QStringLiteral("Basınca dayanıklı cam şişede, 12 saatte bir gaz al")}});

    add(QStringLiteral("builtin-kombucha"),
        QStringLiteral("Kombucha (1F Birincil + 2F Şişe Gazlanma)"),
        QStringLiteral("Kombucha"),
        QStringLiteral("SCOBY ve başlangıç çayı ile hazırlanan klasik, canlı ve doğal gazlı fermente çay."),
        25.0, 24.0,
        {QStringLiteral("1 L klorsuz su"), QStringLiteral("5–6 g siyah veya yeşil yaprak çay"), QStringLiteral("70 g beyaz toz şeker"), QStringLiteral("150 ml hazır kombucha starter çayı + SCOBY")},
        {QStringLiteral("Çayı 10 dk demle, şekeri erit ve tamamen oda sıcaklığına (25°C altına) soğut."),
         QStringLiteral("Cam kavanoza starter çayını ve SCOBY'yi ekle; ağzını sıkı dokulu bezle kapat."),
         QStringLiteral("1F: 7–10 gün 24–27°C'de tat-ekşi dengesi oluşana kadar beklet (hedef pH 2.8–3.4)."),
         QStringLiteral("2F: Meyve/zencefil ekleyip basınca dayanıklı şişelerde 2–4 gün gazlandır; her 24 saatte gaz al, sonra buz gibi soğut.")},
        {{QStringLiteral("1F Birincil Fermantasyon"), 168.0, 0.0, QStringLiteral("7 gün 24–27°C, 5. günden itibaren tadım yap")},
         {QStringLiteral("2F Aromalı Gazlanma"), 72.0, 24.0, QStringLiteral("3 gün şişede, her 24 saatte bir gaz al")},
         {QStringLiteral("Soğutma"), 12.0, 0.0, QStringLiteral("Açmadan önce mutlaka iyice soğut")}});

    add(QStringLiteral("builtin-lacto-cucumber"),
        QStringLiteral("Laktik Salatalık Turşusu (%3.5 Salamura)"),
        QStringLiteral("Turşu"),
        QStringLiteral("Sirkesiz, yalnızca iyotsuz kaya tuzu ve laktik asit bakterileriyle çıtır probiyotik salatalık turşusu."),
        20.0, 24.0,
        {QStringLiteral("1 kg küçük sert kornişon salatalık"), QStringLiteral("1 L klorsuz su"), QStringLiteral("35 g iyotsuz kaya tuzu (%3.5 salamura)"), QStringLiteral("4 diş sarımsak, dereotu tohumu, 2 defne veya vişne yaprağı (tannin — çıtırlık için)")},
        {QStringLiteral("Salatalıkların çiçek uçlarını 2 mm kes (yumuşama enzimini önler)."),
         QStringLiteral("Kavanoza baharatları ve salatalıkları sıkıca yerleştir; %3.5 tuzlu suyu sebzelerin üzerini 2 cm geçecek şekilde dök."),
         QStringLiteral("Cam ağırlık ile tüm sebzeleri suyun altında tut; 5–10 gün 18–22°C'de fermente et."),
         QStringLiteral("İstenen ekşiliğe ulaşınca buzdolabına alarak fermantasyonu yavaşlat.")},
        {{QStringLiteral("Aktif Laktik Fermantasyon"), 144.0, 24.0, QStringLiteral("6 gün 18–22°C, günde 1 kez gaz kontrolü")},
         {QStringLiteral("Soğuk Olgunlaşma"), 48.0, 0.0, QStringLiteral("Buzdolabında çıtırlık ve aroma oturması")}});

    add(QStringLiteral("builtin-sauerkraut"),
        QStringLiteral("Alman Lahana Turşusu — Sauerkraut (%2 Kuru Tuzlama)"),
        QStringLiteral("Turşu"),
        QStringLiteral("Kendi suyunda %2 iyotsuz tuzla fermente olan yüksek probiyotikli klasik lahana turşusu."),
        20.0, 24.0,
        {QStringLiteral("1 kg ince kıyılmış beyaz lahana"), QStringLiteral("20 g iyotsuz kaya veya deniz tuzu (%2)"), QStringLiteral("İsteğe bağlı: 1 tatlı kaşığı kimyon tohumu veya ardıç")},
        {QStringLiteral("İnce kıyılmış lahanayı %2 tuzla 5–10 dakika güçlüce ovalayarak kendi suyunu salmasını sağla."),
         QStringLiteral("Kavanoza hava boşluğu kalmayacak şekilde bastırarak doldur; kendi suyu yüzeyin 2 cm üzerine çıkmalı."),
         QStringLiteral("Üzerine bütün lahana yaprağı ve cam ağırlık koy; 14–21 gün 18–21°C karanlık ortamda fermente et.")},
        {{QStringLiteral("Birincil Aktif Aşama"), 168.0, 24.0, QStringLiteral("İlk 7 gün yoğun CO2 çıkışı, günlük gaz kontrolü")},
         {QStringLiteral("Derin Olgunlaşma"), 168.0, 0.0, QStringLiteral("7–14. gün arası pH < 4.0 ekşilik gelişimi")}});

    add(QStringLiteral("builtin-kimchi"),
        QStringLiteral("Kore Kimchi (Napa Lahanası & Gochugaru)"),
        QStringLiteral("Turşu"),
        QStringLiteral("Baharatlı, sarımsaklı, zencefilli ve derin umami aromalı geleneksel Kore laktik fermantasyonu."),
        20.0, 24.0,
        {QStringLiteral("1 kg Çin lahanası (Napa)"), QStringLiteral("25 g iyotsuz deniz tuzu"), QStringLiteral("30 g gochugaru (Kore kırmızı biberi)"), QStringLiteral("5 diş sarımsak, 20 g taze zencefil, 4 dal taze soğan, 100 g turp")},
        {QStringLiteral("Lahanayı tuzlayıp 2 saat beklet, yumuşayınca durula ve iyice süz."),
         QStringLiteral("Biber, sarımsak, zencefil ve turp ile baharat ezmesini hazırlayıp yaprak aralarına sür."),
         QStringLiteral("Kavanoza sıkıca bastır (üstte 3 cm genleşme payı bırak). 2–4 gün oda sıcaklığında başlat, sonra buzdolabında 1–3 hafta olgunlaştır.")},
        {{QStringLiteral("Oda Sıcaklığı Başlatma"), 72.0, 24.0, QStringLiteral("3 gün 19–22°C, günlük gaz al")},
         {QStringLiteral("Soğuk Olgunlaşma"), 168.0, 0.0, QStringLiteral("Buzdolabında 7 gün derin umami gelişimi")}});

    add(QStringLiteral("builtin-tarhana"),
        QStringLiteral("Ev Tarhanası (Geleneksel Türk Fermantasyonu)"),
        QStringLiteral("Diğer"),
        QStringLiteral("Yoğurt, domates, kırmızı kapya biber, soğan ve unun laktik + maya fermantasyonuyla zenginleşen geleneksel tarhana."),
        24.0, 0.0,
        {QStringLiteral("1 kg süzme yoğurt"), QStringLiteral("1 kg domates + 500 g kapya biber + 2 soğan"), QStringLiteral("1 demet nane/dereotu"), QStringLiteral("2.5–3 kg un + 40 g iyotsuz kaya tuzu")},
        {QStringLiteral("Sebzeleri yumuşayana kadar pişirip püre yap ve tamamen soğut."),
         QStringLiteral("Yoğurt, tuz ve unu ekleyip orta sertlikte hamur yoğur; geniş kabın üzerini temiz bezle ört."),
         QStringLiteral("İlk 3 gün kabardıkça günde 2 kez karıştır (havalandır). 5–7 gün ekşime ve aroma oturana kadar beklet."),
         QStringLiteral("Küçük parçalar halinde gölgede kurut, ovalayarak ele ve cam kavanozda sakla.")},
        {{QStringLiteral("Aktif Kabarma & Karıştırma"), 72.0, 12.0, QStringLiteral("İlk 3 gün günde 2 kez karıştır")},
         {QStringLiteral("Aroma Olgunlaşması"), 72.0, 0.0, QStringLiteral("4–6. gün ekşilik dengesi")},
         {QStringLiteral("Gölgede Kurutma"), 48.0, 0.0, QStringLiteral("Temiz bez üzerinde gölgede kurutma")}});

    add(QStringLiteral("builtin-salgam"),
        QStringLiteral("Ev Yapımı Şalgam Suyu (Siyah Havuç & Bulgur)"),
        QStringLiteral("Sirke & İçecek"),
        QStringLiteral("Çukurova usulü, siyah havuç ve bulgur unu hamuruyla laktik fermente geleneksel şalgam."),
        20.0, 24.0,
        {QStringLiteral("1 kg siyah havuç"), QStringLiteral("150 g şalgam turpu"), QStringLiteral("4 L klorsuz su + 60 g iyotsuz kaya tuzu"), QStringLiteral("100 g ince bulgur + 1 yemek kaşığı ekşi maya (tülbent kesede)")},
        {QStringLiteral("Bulgur ve mayayı az suyla yoğurup temiz tülbente sıkıca bağla ve bidonun dibine koy."),
         QStringLiteral("Uzun dilimlenmiş siyah havuçları, turpu ve tuzlu suyu ekleyip kapağı kapat."),
         QStringLiteral("15–20 gün serin (16–22°C) karanlık ortamda fermente et; 5. günde tülbent keseyi çıkar."),
         QStringLiteral("Derin mor renk ve ferah ekşilik oluşunca süzüp buzdolabında sakla.")},
        {{QStringLiteral("Hamur Kesesi ile Başlatma"), 120.0, 24.0, QStringLiteral("İlk 5 gün sonra bulgur kesesini çıkar")},
         {QStringLiteral("Ana Laktik Fermantasyon"), 240.0, 48.0, QStringLiteral("10 gün serin ortamda olgunlaşma")}});

    add(QStringLiteral("builtin-boza"),
        QStringLiteral("Geleneksel Ev Bozası (Darı / Bulgur)"),
        QStringLiteral("Sirke & İçecek"),
        QStringLiteral("Hafif tatlı-ekşi, yoğun kıvamlı geleneksel laktik + hafif maya fermantasyonlu kış içeceği."),
        20.0, 12.0,
        {QStringLiteral("3 su bardağı kalın bulgur veya sarı darı"), QStringLiteral("3 L su"), QStringLiteral("1.5 su bardağı toz şeker"), QStringLiteral("1 su bardağı hazır boza (veya 1 çay kaşığı maya + 1 kaşık yoğurt)")},
        {QStringLiteral("Bulguru bol suda iyice haşla, blenderdan geçirip ince süzgeçten süz."),
         QStringLiteral("Oda sıcaklığına (22°C) gelince şekeri ve maya/boza starterını ekle."),
         QStringLiteral("18–22°C'de 24–36 saat, yüzeyde ince kabarcıklar ve hafif ekşi-tatlı koku oluşana kadar beklet (12 saatte bir karıştır)."),
         QStringLiteral("İstenen ekşiliğe ulaşınca hemen buzdolabına al (aşırı bekletilirse ekşir).")},
        {{QStringLiteral("Oda Sıcaklığı Mayalama"), 30.0, 12.0, QStringLiteral("12 saatte bir karıştır ve tadım yap")},
         {QStringLiteral("Soğuk Dinlendirme"), 12.0, 0.0, QStringLiteral("Buzdolabında kıvam oturması")}});

    add(QStringLiteral("builtin-apple-vinegar"),
        QStringLiteral("Ev Yapımı Elma Sirkesi (2 Aşamalı Doğal)"),
        QStringLiteral("Sirke & İçecek"),
        QStringLiteral("İki aşamalı (alkolik → asetik asit) doğal, canlı sirke analı organik elma sirkesi."),
        24.0, 0.0,
        {QStringLiteral("1.5 kg organik elma (çekirdekli, kabuklu)"), QStringLiteral("2 L klorsuz su"), QStringLiteral("2 yemek kaşığı doğal bal veya şeker"), QStringLiteral("100 ml canlı sirke anası / pastörizesiz ev sirkesi")},
        {QStringLiteral("Elmaları doğrayıp kavanoza koy, balı erittiğin klorsuz suyu ekle; ağzını tülbentle kapat."),
         QStringLiteral("1. Aşama (14–21 gün): Elmalar dibe çökene kadar günde 1 kez tahta kaşıkla karıştır (küfü önler)."),
         QStringLiteral("Elmaları süz, canlı sirke/sirke anası ekle ve 2. Aşama için 3–4 hafta karanlıkta tülbentle beklet."),
         QStringLiteral("Keskin sirke kokusu ve pH < 3.5 oluşunca süzüp kapalı şişede sakla.")},
        {{QStringLiteral("1. Aşama — Meyve Çökme & Karıştırma"), 360.0, 24.0, QStringLiteral("15 gün boyunca günde 1 kez karıştır")},
         {QStringLiteral("2. Aşama — Asetik Olgunlaşma"), 504.0, 0.0, QStringLiteral("21 gün süzülmüş sıvıda sirke anası oluşumu")}});
}

void FermentLabEngine::loadState()
{
    QFile f(m_dataFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject root = doc.object();
    m_desktopNotificationsEnabled = root.value(QStringLiteral("desktopNotificationsEnabled")).toBool(true);

    m_batches.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("batches")).toArray()) {
        const QJsonObject o = v.toObject();
        Batch b;
        b.id = o.value(QStringLiteral("id")).toString();
        b.name = o.value(QStringLiteral("name")).toString();
        b.category = o.value(QStringLiteral("category")).toString();
        b.recipeId = o.value(QStringLiteral("recipeId")).toString();
        b.status = o.value(QStringLiteral("status")).toString(QStringLiteral("active"));
        b.startedAtMs = static_cast<qint64>(o.value(QStringLiteral("startedAtMs")).toDouble());
        b.stageStartedAtMs = static_cast<qint64>(o.value(QStringLiteral("stageStartedAtMs")).toDouble());
        b.finishedAtMs = static_cast<qint64>(o.value(QStringLiteral("finishedAtMs")).toDouble());
        b.lastBurpMs = static_cast<qint64>(o.value(QStringLiteral("lastBurpMs")).toDouble());
        b.currentStageIndex = o.value(QStringLiteral("currentStageIndex")).toInt(0);
        b.ambientTempC = o.value(QStringLiteral("ambientTempC")).toDouble(22.0);
        b.idealTempC = o.value(QStringLiteral("idealTempC")).toDouble(22.0);
        b.rating = o.value(QStringLiteral("rating")).toInt(0);
        b.notes = o.value(QStringLiteral("notes")).toString();
        b.notifiedStageDone = o.value(QStringLiteral("notifiedStageDone")).toBool(false);
        b.notifiedBurpDue = o.value(QStringLiteral("notifiedBurpDue")).toBool(false);
        for (const QJsonValue &sv : o.value(QStringLiteral("stages")).toArray()) {
            const QJsonObject so = sv.toObject();
            b.stages.append({so.value(QStringLiteral("name")).toString(),
                             so.value(QStringLiteral("targetHours")).toDouble(24.0),
                             so.value(QStringLiteral("burpIntervalHours")).toDouble(0.0),
                             so.value(QStringLiteral("note")).toString()});
        }
        for (const QJsonValue &ov : o.value(QStringLiteral("observations")).toArray()) {
            const QJsonObject oo = ov.toObject();
            b.observations.append({static_cast<qint64>(oo.value(QStringLiteral("timestampMs")).toDouble()),
                                   oo.value(QStringLiteral("tempC")).toDouble(22.0),
                                   oo.value(QStringLiteral("ph")).toDouble(0.0),
                                   oo.value(QStringLiteral("volumeMultiplier")).toDouble(1.0),
                                   oo.value(QStringLiteral("tags")).toString(),
                                   oo.value(QStringLiteral("note")).toString()});
        }
        if (!b.id.isEmpty()) m_batches.append(b);
    }

    m_starters.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("starters")).toArray()) {
        const QJsonObject o = v.toObject();
        Starter s;
        s.id = o.value(QStringLiteral("id")).toString();
        s.name = o.value(QStringLiteral("name")).toString();
        s.flourType = o.value(QStringLiteral("flourType")).toString();
        s.mode = o.value(QStringLiteral("mode")).toString(QStringLiteral("room"));
        s.feedIntervalHours = o.value(QStringLiteral("feedIntervalHours")).toInt(12);
        s.ratio = o.value(QStringLiteral("ratio")).toString(QStringLiteral("1:2:2"));
        s.hydrationPct = o.value(QStringLiteral("hydrationPct")).toInt(100);
        s.ambientTempC = o.value(QStringLiteral("ambientTempC")).toDouble(22.0);
        s.peakRiseMultiplier = o.value(QStringLiteral("peakRiseMultiplier")).toDouble(2.0);
        s.lastFedMs = static_cast<qint64>(o.value(QStringLiteral("lastFedMs")).toDouble());
        s.feedCount = o.value(QStringLiteral("feedCount")).toInt(0);
        s.notifiedFeedDue = o.value(QStringLiteral("notifiedFeedDue")).toBool(false);
        s.notes = o.value(QStringLiteral("notes")).toString();
        if (!s.id.isEmpty()) m_starters.append(s);
    }

    for (const QJsonValue &v : root.value(QStringLiteral("customRecipes")).toArray()) {
        const QJsonObject o = v.toObject();
        Recipe r;
        r.id = o.value(QStringLiteral("id")).toString();
        r.title = o.value(QStringLiteral("title")).toString();
        r.category = o.value(QStringLiteral("category")).toString(QStringLiteral("Diğer"));
        r.summary = o.value(QStringLiteral("summary")).toString();
        r.idealTempC = o.value(QStringLiteral("idealTempC")).toDouble(22.0);
        r.totalHours = o.value(QStringLiteral("totalHours")).toDouble(24.0);
        r.burpIntervalHours = o.value(QStringLiteral("burpIntervalHours")).toDouble(0.0);
        r.sourceUrl = o.value(QStringLiteral("sourceUrl")).toString();
        r.builtin = false;
        for (const QJsonValue &iv : o.value(QStringLiteral("ingredients")).toArray()) {
            r.ingredients.append(iv.toString());
        }
        for (const QJsonValue &stv : o.value(QStringLiteral("steps")).toArray()) {
            r.steps.append(stv.toString());
        }
        for (const QJsonValue &sv : o.value(QStringLiteral("stages")).toArray()) {
            const QJsonObject so = sv.toObject();
            r.stages.append({so.value(QStringLiteral("name")).toString(),
                             so.value(QStringLiteral("targetHours")).toDouble(24.0),
                             so.value(QStringLiteral("burpIntervalHours")).toDouble(0.0),
                             so.value(QStringLiteral("note")).toString()});
        }
        if (r.stages.isEmpty()) {
            r.stages.append({QStringLiteral("Ana Fermantasyon"), r.totalHours, r.burpIntervalHours, QString()});
        }
        if (!r.id.isEmpty() && !r.title.isEmpty()) {
            m_recipes.append(r);
        }
    }
}

void FermentLabEngine::saveState() const
{
    QJsonObject root;
    root.insert(QStringLiteral("desktopNotificationsEnabled"), m_desktopNotificationsEnabled);

    QJsonArray batchesArr;
    for (const Batch &b : m_batches) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), b.id);
        o.insert(QStringLiteral("name"), b.name);
        o.insert(QStringLiteral("category"), b.category);
        o.insert(QStringLiteral("recipeId"), b.recipeId);
        o.insert(QStringLiteral("status"), b.status);
        o.insert(QStringLiteral("startedAtMs"), static_cast<double>(b.startedAtMs));
        o.insert(QStringLiteral("stageStartedAtMs"), static_cast<double>(b.stageStartedAtMs));
        o.insert(QStringLiteral("finishedAtMs"), static_cast<double>(b.finishedAtMs));
        o.insert(QStringLiteral("lastBurpMs"), static_cast<double>(b.lastBurpMs));
        o.insert(QStringLiteral("currentStageIndex"), b.currentStageIndex);
        o.insert(QStringLiteral("ambientTempC"), b.ambientTempC);
        o.insert(QStringLiteral("idealTempC"), b.idealTempC);
        o.insert(QStringLiteral("rating"), b.rating);
        o.insert(QStringLiteral("notes"), b.notes);
        o.insert(QStringLiteral("notifiedStageDone"), b.notifiedStageDone);
        o.insert(QStringLiteral("notifiedBurpDue"), b.notifiedBurpDue);

        QJsonArray stagesArr;
        for (const StageDef &st : b.stages) {
            stagesArr.append(QJsonObject{
                {QStringLiteral("name"), st.name},
                {QStringLiteral("targetHours"), st.targetHours},
                {QStringLiteral("burpIntervalHours"), st.burpIntervalHours},
                {QStringLiteral("note"), st.note}
            });
        }
        o.insert(QStringLiteral("stages"), stagesArr);

        QJsonArray obsArr;
        for (const Observation &obs : b.observations) {
            obsArr.append(QJsonObject{
                {QStringLiteral("timestampMs"), static_cast<double>(obs.timestampMs)},
                {QStringLiteral("tempC"), obs.tempC},
                {QStringLiteral("ph"), obs.ph},
                {QStringLiteral("volumeMultiplier"), obs.volumeMultiplier},
                {QStringLiteral("tags"), obs.tags},
                {QStringLiteral("note"), obs.note}
            });
        }
        o.insert(QStringLiteral("observations"), obsArr);
        batchesArr.append(o);
    }
    root.insert(QStringLiteral("batches"), batchesArr);

    QJsonArray startersArr;
    for (const Starter &s : m_starters) {
        startersArr.append(QJsonObject{
            {QStringLiteral("id"), s.id},
            {QStringLiteral("name"), s.name},
            {QStringLiteral("flourType"), s.flourType},
            {QStringLiteral("mode"), s.mode},
            {QStringLiteral("feedIntervalHours"), s.feedIntervalHours},
            {QStringLiteral("ratio"), s.ratio},
            {QStringLiteral("hydrationPct"), s.hydrationPct},
            {QStringLiteral("ambientTempC"), s.ambientTempC},
            {QStringLiteral("peakRiseMultiplier"), s.peakRiseMultiplier},
            {QStringLiteral("lastFedMs"), static_cast<double>(s.lastFedMs)},
            {QStringLiteral("feedCount"), s.feedCount},
            {QStringLiteral("notifiedFeedDue"), s.notifiedFeedDue},
            {QStringLiteral("notes"), s.notes}
        });
    }
    root.insert(QStringLiteral("starters"), startersArr);

    QJsonArray customRecipesArr;
    for (const Recipe &r : m_recipes) {
        if (r.builtin) continue;
        QJsonArray stArr;
        for (const StageDef &st : r.stages) {
            stArr.append(QJsonObject{
                {QStringLiteral("name"), st.name},
                {QStringLiteral("targetHours"), st.targetHours},
                {QStringLiteral("burpIntervalHours"), st.burpIntervalHours},
                {QStringLiteral("note"), st.note}
            });
        }
        customRecipesArr.append(QJsonObject{
            {QStringLiteral("id"), r.id},
            {QStringLiteral("title"), r.title},
            {QStringLiteral("category"), r.category},
            {QStringLiteral("summary"), r.summary},
            {QStringLiteral("idealTempC"), r.idealTempC},
            {QStringLiteral("totalHours"), r.totalHours},
            {QStringLiteral("burpIntervalHours"), r.burpIntervalHours},
            {QStringLiteral("ingredients"), QJsonArray::fromStringList(r.ingredients)},
            {QStringLiteral("steps"), QJsonArray::fromStringList(r.steps)},
            {QStringLiteral("stages"), stArr},
            {QStringLiteral("sourceUrl"), r.sourceUrl}
        });
    }
    root.insert(QStringLiteral("customRecipes"), customRecipesArr);

    QFile f(m_dataFilePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

void FermentLabEngine::setStatus(const QString &msg)
{
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    emit statusChanged();
}

void FermentLabEngine::setDesktopNotificationsEnabled(bool enabled)
{
    if (m_desktopNotificationsEnabled == enabled) return;
    m_desktopNotificationsEnabled = enabled;
    saveState();
    emit settingsChanged();
}

void FermentLabEngine::setRecipeCategoryFilter(const QString &cat)
{
    if (m_recipeCategoryFilter == cat) return;
    m_recipeCategoryFilter = cat;
    emit recipesChanged();
}

void FermentLabEngine::setRecipeSearchQuery(const QString &q)
{
    if (m_recipeSearchQuery == q) return;
    m_recipeSearchQuery = q;
    emit recipesChanged();
}

QVariantMap FermentLabEngine::batchToVariant(const Batch &b, qint64 nowMs) const
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), b.id);
    m.insert(QStringLiteral("name"), b.name);
    m.insert(QStringLiteral("category"), b.category);
    m.insert(QStringLiteral("recipeId"), b.recipeId);
    m.insert(QStringLiteral("status"), b.status);
    m.insert(QStringLiteral("ambientTempC"), b.ambientTempC);
    m.insert(QStringLiteral("idealTempC"), b.idealTempC);
    m.insert(QStringLiteral("rating"), b.rating);
    m.insert(QStringLiteral("notes"), b.notes);
    m.insert(QStringLiteral("stageCount"), b.stages.size());
    m.insert(QStringLiteral("currentStageIndex"), b.currentStageIndex);
    m.insert(QStringLiteral("startedAtText"),
             QDateTime::fromMSecsSinceEpoch(b.startedAtMs).toString(QStringLiteral("dd.MM.yyyy HH:mm")));
    m.insert(QStringLiteral("finishedAtText"),
             b.finishedAtMs > 0
                 ? QDateTime::fromMSecsSinceEpoch(b.finishedAtMs).toString(QStringLiteral("dd.MM.yyyy HH:mm"))
                 : QString());

    const int safeIdx = qBound(0, b.currentStageIndex, qMax(0, b.stages.size() - 1));
    const StageDef curStage = b.stages.isEmpty()
        ? StageDef{QStringLiteral("Fermantasyon"), 24.0, 0.0, QString()}
        : b.stages.at(safeIdx);

    const double adjTargetH = adjustedHoursForTemp(curStage.targetHours, b.idealTempC, b.ambientTempC);
    const double elapsedStageH = std::max(0.0, (nowMs - b.stageStartedAtMs) / 3600000.0);
    const double remainingH = std::max(0.0, adjTargetH - elapsedStageH);
    const double progress = adjTargetH > 0.0 ? std::clamp(elapsedStageH / adjTargetH, 0.0, 1.0) : 1.0;

    const bool stageDue = (b.status == QStringLiteral("active")) && (elapsedStageH >= adjTargetH);
    bool burpDue = false;
    double hoursSinceBurp = 0.0;
    if (b.status == QStringLiteral("active") && curStage.burpIntervalHours > 0.0) {
        const qint64 refBurp = b.lastBurpMs > 0 ? b.lastBurpMs : b.stageStartedAtMs;
        hoursSinceBurp = std::max(0.0, (nowMs - refBurp) / 3600000.0);
        burpDue = (hoursSinceBurp >= curStage.burpIntervalHours);
    }

    m.insert(QStringLiteral("currentStageName"), curStage.name);
    m.insert(QStringLiteral("currentStageNote"), curStage.note);
    m.insert(QStringLiteral("adjustedTargetHours"), adjTargetH);
    m.insert(QStringLiteral("adjustedTargetText"), formatDurationTr(adjTargetH));
    m.insert(QStringLiteral("elapsedText"), formatDurationTr(elapsedStageH));
    m.insert(QStringLiteral("remainingText"), stageDue ? QStringLiteral("Süre doldu!") : formatDurationTr(remainingH));
    m.insert(QStringLiteral("progress"), progress);
    m.insert(QStringLiteral("stageDue"), stageDue);
    m.insert(QStringLiteral("hasBurpSchedule"), curStage.burpIntervalHours > 0.0);
    m.insert(QStringLiteral("burpIntervalHours"), curStage.burpIntervalHours);
    m.insert(QStringLiteral("burpDue"), burpDue);
    m.insert(QStringLiteral("hasNextStage"), safeIdx + 1 < b.stages.size());

    QVariantList obsList;
    for (int i = b.observations.size() - 1; i >= 0; --i) {
        const Observation &obs = b.observations.at(i);
        obsList.append(QVariantMap{
            {QStringLiteral("timeText"), QDateTime::fromMSecsSinceEpoch(obs.timestampMs).toString(QStringLiteral("dd.MM HH:mm"))},
            {QStringLiteral("tempC"), obs.tempC},
            {QStringLiteral("ph"), obs.ph},
            {QStringLiteral("volumeMultiplier"), obs.volumeMultiplier},
            {QStringLiteral("tags"), obs.tags},
            {QStringLiteral("note"), obs.note}
        });
    }
    m.insert(QStringLiteral("observations"), obsList);
    m.insert(QStringLiteral("observationCount"), obsList.size());
    return m;
}

QVariantMap FermentLabEngine::starterToVariant(const Starter &s, qint64 nowMs) const
{
    const double baseH = (s.mode == QStringLiteral("fridge")) ? 168.0 : static_cast<double>(qMax(6, s.feedIntervalHours));
    const double adjH = (s.mode == QStringLiteral("fridge")) ? baseH : adjustedHoursForTemp(baseH, 23.0, s.ambientTempC);
    const double elapsedH = std::max(0.0, (nowMs - s.lastFedMs) / 3600000.0);
    const double remainingH = std::max(0.0, adjH - elapsedH);
    const bool feedDue = (elapsedH >= adjH);
    const double progress = adjH > 0.0 ? std::clamp(elapsedH / adjH, 0.0, 1.0) : 1.0;

    return QVariantMap{
        {QStringLiteral("id"), s.id},
        {QStringLiteral("name"), s.name},
        {QStringLiteral("flourType"), s.flourType},
        {QStringLiteral("mode"), s.mode},
        {QStringLiteral("modeLabel"), s.mode == QStringLiteral("fridge") ? QStringLiteral("Buzdolabı Uyku (7 gün)") : QStringLiteral("Oda Sıcaklığı (Aktif)")},
        {QStringLiteral("ratio"), s.ratio},
        {QStringLiteral("hydrationPct"), s.hydrationPct},
        {QStringLiteral("ambientTempC"), s.ambientTempC},
        {QStringLiteral("peakRiseMultiplier"), s.peakRiseMultiplier},
        {QStringLiteral("feedCount"), s.feedCount},
        {QStringLiteral("lastFedText"), QDateTime::fromMSecsSinceEpoch(s.lastFedMs).toString(QStringLiteral("dd.MM HH:mm"))},
        {QStringLiteral("elapsedText"), formatDurationTr(elapsedH)},
        {QStringLiteral("remainingText"), feedDue ? QStringLiteral("Besleme zamanı!") : formatDurationTr(remainingH)},
        {QStringLiteral("progress"), progress},
        {QStringLiteral("feedDue"), feedDue},
        {QStringLiteral("notes"), s.notes}
    };
}

QVariantMap FermentLabEngine::recipeToVariant(const Recipe &r) const
{
    QVariantList stageSummary;
    for (const StageDef &st : r.stages) {
        stageSummary.append(QStringLiteral("%1 (%2)").arg(st.name, formatDurationTr(st.targetHours)));
    }
    return QVariantMap{
        {QStringLiteral("id"), r.id},
        {QStringLiteral("title"), r.title},
        {QStringLiteral("category"), r.category},
        {QStringLiteral("summary"), r.summary},
        {QStringLiteral("idealTempC"), r.idealTempC},
        {QStringLiteral("totalHours"), r.totalHours},
        {QStringLiteral("totalDurationText"), formatDurationTr(r.totalHours)},
        {QStringLiteral("burpIntervalHours"), r.burpIntervalHours},
        {QStringLiteral("ingredients"), r.ingredients},
        {QStringLiteral("steps"), r.steps},
        {QStringLiteral("stageSummary"), stageSummary},
        {QStringLiteral("sourceUrl"), r.sourceUrl},
        {QStringLiteral("builtin"), r.builtin}
    };
}

QVariantList FermentLabEngine::activeBatches() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QVariantList out;
    for (const Batch &b : m_batches) {
        if (b.status == QStringLiteral("active")) {
            out.append(batchToVariant(b, now));
        }
    }
    return out;
}

QVariantList FermentLabEngine::archivedBatches() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QVariantList out;
    for (int i = m_batches.size() - 1; i >= 0; --i) {
        if (m_batches.at(i).status != QStringLiteral("active")) {
            out.append(batchToVariant(m_batches.at(i), now));
        }
    }
    return out;
}

QVariantList FermentLabEngine::starters() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QVariantList out;
    for (const Starter &s : m_starters) {
        out.append(starterToVariant(s, now));
    }
    return out;
}

QVariantList FermentLabEngine::recipes() const
{
    QVariantList out;
    const QString needle = m_recipeSearchQuery.trimmed().toLower();
    for (const Recipe &r : m_recipes) {
        if (m_recipeCategoryFilter != QStringLiteral("Tümü")
            && r.category.compare(m_recipeCategoryFilter, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (!needle.isEmpty()) {
            const bool match = r.title.toLower().contains(needle)
                || r.category.toLower().contains(needle)
                || r.summary.toLower().contains(needle)
                || r.ingredients.join(QLatin1Char(' ')).toLower().contains(needle);
            if (!match) continue;
        }
        out.append(recipeToVariant(r));
    }
    return out;
}

int FermentLabEngine::activeBatchCount() const
{
    int count = 0;
    for (const Batch &b : m_batches) {
        if (b.status == QStringLiteral("active")) ++count;
    }
    return count;
}

int FermentLabEngine::dueAlertCount() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    int count = 0;
    for (const Batch &b : m_batches) {
        if (b.status != QStringLiteral("active")) continue;
        const QVariantMap vm = batchToVariant(b, now);
        if (vm.value(QStringLiteral("stageDue")).toBool() || vm.value(QStringLiteral("burpDue")).toBool()) {
            ++count;
        }
    }
    for (const Starter &s : m_starters) {
        if (starterToVariant(s, now).value(QStringLiteral("feedDue")).toBool()) {
            ++count;
        }
    }
    return count;
}

QString FermentLabEngine::startBatchFromRecipe(const QString &recipeId,
                                               const QString &customName,
                                               double ambientTempC,
                                               const QString &notes)
{
    const Recipe *found = nullptr;
    for (const Recipe &r : m_recipes) {
        if (r.id == recipeId) {
            found = &r;
            break;
        }
    }
    if (!found) {
        setStatus(QStringLiteral("Reçete bulunamadı."));
        return {};
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Batch b;
    b.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    b.name = customName.trimmed().isEmpty() ? found->title : customName.trimmed();
    b.category = found->category;
    b.recipeId = found->id;
    b.status = QStringLiteral("active");
    b.startedAtMs = now;
    b.stageStartedAtMs = now;
    b.lastBurpMs = now;
    b.currentStageIndex = 0;
    b.ambientTempC = std::clamp(ambientTempC, 2.0, 50.0);
    b.idealTempC = found->idealTempC;
    b.notes = notes.trimmed();
    b.stages = found->stages.isEmpty()
        ? QList<StageDef>{{QStringLiteral("Ana Fermantasyon"), found->totalHours, found->burpIntervalHours, QString()}}
        : found->stages;
    m_batches.prepend(b);
    saveState();
    setStatus(QStringLiteral("Yeni parti başlatıldı: %1").arg(b.name));
    emit dataChanged();
    return b.id;
}

QString FermentLabEngine::startCustomBatch(const QString &name,
                                           const QString &category,
                                           double ambientTempC,
                                           double idealTempC,
                                           double stage1Hours,
                                           const QString &stage1Name,
                                           double burpIntervalHours,
                                           const QString &notes)
{
    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty()) {
        setStatus(QStringLiteral("Parti adı boş olamaz."));
        return {};
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Batch b;
    b.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    b.name = cleanName;
    b.category = category.trimmed().isEmpty() ? QStringLiteral("Diğer") : category.trimmed();
    b.status = QStringLiteral("active");
    b.startedAtMs = now;
    b.stageStartedAtMs = now;
    b.lastBurpMs = now;
    b.ambientTempC = std::clamp(ambientTempC, 2.0, 50.0);
    b.idealTempC = std::clamp(idealTempC, 4.0, 48.0);
    b.notes = notes.trimmed();
    b.stages.append({stage1Name.trimmed().isEmpty() ? QStringLiteral("Birincil Fermantasyon") : stage1Name.trimmed(),
                     std::max(0.5, stage1Hours),
                     std::max(0.0, burpIntervalHours),
                     QString()});
    m_batches.prepend(b);
    saveState();
    setStatus(QStringLiteral("Özel parti başlatıldı: %1").arg(b.name));
    emit dataChanged();
    return b.id;
}

bool FermentLabEngine::advanceBatchStage(const QString &batchId)
{
    for (Batch &b : m_batches) {
        if (b.id != batchId || b.status != QStringLiteral("active")) continue;
        if (b.currentStageIndex + 1 < b.stages.size()) {
            ++b.currentStageIndex;
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            b.stageStartedAtMs = now;
            b.lastBurpMs = now;
            b.notifiedStageDone = false;
            b.notifiedBurpDue = false;
            saveState();
            setStatus(QStringLiteral("%1 → Yeni aşama: %2").arg(b.name, b.stages.at(b.currentStageIndex).name));
            emit dataChanged();
            return true;
        }
        return finishBatch(batchId, true, 5, QStringLiteral("Tüm aşamalar tamamlandı."));
    }
    return false;
}

bool FermentLabEngine::recordBurp(const QString &batchId)
{
    for (Batch &b : m_batches) {
        if (b.id != batchId || b.status != QStringLiteral("active")) continue;
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        b.lastBurpMs = now;
        b.notifiedBurpDue = false;
        b.observations.append({now, b.ambientTempC, 0.0, 1.0, QStringLiteral("Gaz Alındı"), QStringLiteral("Şişe/kavanoz basıncı kontrollü olarak alındı.")});
        saveState();
        setStatus(QStringLiteral("%1 için gaz alma kaydedildi.").arg(b.name));
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::updateBatchTemp(const QString &batchId, double ambientTempC)
{
    for (Batch &b : m_batches) {
        if (b.id != batchId) continue;
        b.ambientTempC = std::clamp(ambientTempC, 2.0, 50.0);
        saveState();
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::addObservation(const QString &batchId,
                                      double tempC,
                                      double phValue,
                                      double volumeMultiplier,
                                      const QString &tags,
                                      const QString &note,
                                      const QString &photoPathOrUrl)
{
    for (Batch &b : m_batches) {
        if (b.id != batchId) continue;
        Observation obs;
        obs.timestampMs = QDateTime::currentMSecsSinceEpoch();
        obs.tempC = std::clamp(tempC, 0.0, 60.0);
        obs.ph = std::clamp(phValue, 0.0, 14.0);
        obs.volumeMultiplier = std::clamp(volumeMultiplier, 0.5, 5.0);
        obs.tags = tags.trimmed();
        obs.note = note.trimmed();

        QString srcPhoto = photoPathOrUrl.trimmed();
        if (srcPhoto.startsWith(QStringLiteral("file://"))) srcPhoto = QUrl(srcPhoto).toLocalFile();
        if (!srcPhoto.isEmpty() && QFile::exists(srcPhoto)) {
            const QFileInfo fi(srcPhoto);
            const QString photosDir = QFileInfo(m_dataFilePath).dir().filePath(QStringLiteral("photos"));
            QDir().mkpath(photosDir);
            const QString ext = fi.suffix().isEmpty() ? QStringLiteral("jpg") : fi.suffix().toLower();
            const QString dst = QDir(photosDir).filePath(QStringLiteral("%1_%2.%3").arg(batchId).arg(obs.timestampMs).arg(ext));
            QFile::remove(dst);
            if (QFile::copy(srcPhoto, dst)) {
                obs.photoPath = dst;
            }
        }

        b.ambientTempC = obs.tempC;
        b.observations.append(obs);
        saveState();
        setStatus(QStringLiteral("Gözlem kaydedildi (%1).").arg(b.name));
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::updateBatch(const QString &batchId,
                                   const QString &name,
                                   const QString &category,
                                   double ambientTempC,
                                   const QString &notes)
{
    for (Batch &b : m_batches) {
        if (b.id != batchId) continue;
        if (!name.trimmed().isEmpty()) b.name = name.trimmed();
        if (!category.trimmed().isEmpty()) b.category = category.trimmed();
        b.ambientTempC = std::clamp(ambientTempC, 0.0, 60.0);
        b.notes = notes.trimmed();
        saveState();
        setStatus(QStringLiteral("Parti güncellendi: %1").arg(b.name));
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::updateStarter(const QString &starterId,
                                     const QString &name,
                                     const QString &flourType,
                                     const QString &mode,
                                     const QString &ratio,
                                     int hydrationPct)
{
    for (Starter &s : m_starters) {
        if (s.id != starterId) continue;
        if (!name.trimmed().isEmpty()) s.name = name.trimmed();
        if (!flourType.trimmed().isEmpty()) s.flourType = flourType.trimmed();
        if (mode == QStringLiteral("room") || mode == QStringLiteral("fridge")) {
            s.mode = mode;
            s.feedIntervalHours = (mode == QStringLiteral("fridge")) ? 168.0 : 24.0;
        }
        if (!ratio.trimmed().isEmpty()) s.ratio = ratio.trimmed();
        s.hydrationPct = qBound(50, hydrationPct, 200);
        saveState();
        setStatus(QStringLiteral("Ekşi maya güncellendi: %1").arg(s.name));
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::updateCustomRecipe(const QString &recipeId,
                                          const QString &title,
                                          const QString &category,
                                          double idealTempC,
                                          double totalHours,
                                          const QString &ingredientsText,
                                          const QString &stepsText,
                                          double burpIntervalHours)
{
    for (Recipe &r : m_recipes) {
        if (r.id != recipeId || r.builtin) continue;
        if (!title.trimmed().isEmpty()) r.title = title.trimmed();
        if (!category.trimmed().isEmpty()) r.category = category.trimmed();
        r.idealTempC = std::clamp(idealTempC, 0.0, 60.0);
        r.totalHours = qMax(1.0, totalHours);
        r.burpIntervalHours = qMax(0.0, burpIntervalHours);
        r.ingredients = ingredientsText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        r.steps = stepsText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        saveState();
        setStatus(QStringLiteral("Reçete güncellendi: %1").arg(r.title));
        emit recipesChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::exportDataJson(const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) path += QStringLiteral(".json");
    QFile src(m_dataFilePath);
    if (!src.open(QIODevice::ReadOnly)) return false;
    QFile dst(path);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    dst.write(src.readAll());
    return true;
}

bool FermentLabEngine::importDataJson(const QString &filePathOrUrl)
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty() || !QFile::exists(path)) return false;
    QFile src(path);
    if (!src.open(QIODevice::ReadOnly)) return false;
    const QByteArray payload = src.readAll();
    const QJsonDocument doc = QJsonDocument::fromJson(payload);
    if (!doc.isObject()) return false;
    QFile dst(m_dataFilePath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    dst.write(payload);
    dst.close();
    loadState();
    emit dataChanged();
    emit recipesChanged();
    setStatus(QStringLiteral("FermentLab yedeği geri yüklendi."));
    return true;
}

bool FermentLabEngine::exportJournalMarkdown(const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)) path += QStringLiteral(".md");

    QStringList lines;
    lines << QStringLiteral("# Zethropol FermentLab — Fermantasyon Günlüğü");
    lines << QStringLiteral("_Dışa aktarma tarihi: %1_")
                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")));
    lines << QString();

    for (const Batch &b : m_batches) {
        lines << QStringLiteral("## %1 (%2 · %3)").arg(b.name, b.category, b.status);
        lines << QStringLiteral("- Ortam: **%1°C** | İdeal: **%2°C** | Puan: **%3/5**")
                     .arg(b.ambientTempC, 0, 'f', 1).arg(b.idealTempC, 0, 'f', 1).arg(b.rating);
        if (!b.notes.isEmpty()) lines << QStringLiteral("- Not: %1").arg(b.notes);
        for (const Observation &obs : b.observations) {
            const QString ts = QDateTime::fromMSecsSinceEpoch(obs.timestampMs).toString(QStringLiteral("dd.MM.yyyy HH:mm"));
            QString row = QStringLiteral("  - `%1` — %2°C").arg(ts).arg(obs.tempC, 0, 'f', 1);
            if (obs.ph > 0.0) row += QStringLiteral(" · pH %1").arg(obs.ph, 0, 'f', 1);
            if (obs.volumeMultiplier > 1.0) row += QStringLiteral(" · %1x hacim").arg(obs.volumeMultiplier, 0, 'f', 1);
            if (!obs.tags.isEmpty()) row += QStringLiteral(" · [%1]").arg(obs.tags);
            if (!obs.note.isEmpty()) row += QStringLiteral(" — %1").arg(obs.note);
            lines << row;
        }
        lines << QString();
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    f.write(lines.join(QLatin1Char('\n')).toUtf8());
    return true;
}

bool FermentLabEngine::finishBatch(const QString &batchId, bool succeeded, int rating, const QString &closingNote)
{
    for (Batch &b : m_batches) {
        if (b.id != batchId) continue;
        b.status = succeeded ? QStringLiteral("completed") : QStringLiteral("failed");
        b.finishedAtMs = QDateTime::currentMSecsSinceEpoch();
        b.rating = qBound(1, rating, 5);
        if (!closingNote.trimmed().isEmpty()) {
            b.observations.append({b.finishedAtMs, b.ambientTempC, 0.0, 1.0,
                                   succeeded ? QStringLiteral("Tamamlandı") : QStringLiteral("Başarısız"),
                                   closingNote.trimmed()});
        }
        saveState();
        setStatus(succeeded
                      ? QStringLiteral("Parti başarıyla arşive eklendi: %1").arg(b.name)
                      : QStringLiteral("Parti başarısız olarak arşivlendi: %1").arg(b.name));
        emit dataChanged();
        return true;
    }
    return false;
}

QString FermentLabEngine::repeatArchivedBatch(const QString &batchId)
{
    for (const Batch &orig : m_batches) {
        if (orig.id != batchId) continue;
        if (!orig.recipeId.isEmpty()) {
            return startBatchFromRecipe(orig.recipeId, orig.name + QStringLiteral(" (Tekrar)"), orig.ambientTempC, orig.notes);
        }
        const StageDef first = orig.stages.isEmpty()
            ? StageDef{QStringLiteral("Ana Fermantasyon"), 24.0, 0.0, QString()}
            : orig.stages.first();
        return startCustomBatch(orig.name + QStringLiteral(" (Tekrar)"), orig.category, orig.ambientTempC,
                                orig.idealTempC, first.targetHours, first.name, first.burpIntervalHours, orig.notes);
    }
    return {};
}

bool FermentLabEngine::deleteBatch(const QString &batchId)
{
    for (int i = 0; i < m_batches.size(); ++i) {
        if (m_batches.at(i).id == batchId) {
            m_batches.removeAt(i);
            saveState();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QString FermentLabEngine::addStarter(const QString &name,
                                     const QString &flourType,
                                     const QString &mode,
                                     const QString &ratio,
                                     int hydrationPct,
                                     double ambientTempC)
{
    const QString cleanName = name.trimmed().isEmpty() ? QStringLiteral("Ana Ekşi Maya") : name.trimmed();
    Starter s;
    s.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    s.name = cleanName;
    s.flourType = flourType.trimmed().isEmpty() ? QStringLiteral("Tam Buğday + Çavdar") : flourType.trimmed();
    s.mode = (mode == QStringLiteral("fridge")) ? QStringLiteral("fridge") : QStringLiteral("room");
    s.feedIntervalHours = (s.mode == QStringLiteral("fridge")) ? 168 : 12;
    s.ratio = ratio.trimmed().isEmpty() ? QStringLiteral("1:2:2") : ratio.trimmed();
    s.hydrationPct = qBound(40, hydrationPct, 150);
    s.ambientTempC = std::clamp(ambientTempC, 2.0, 35.0);
    s.lastFedMs = QDateTime::currentMSecsSinceEpoch();
    s.feedCount = 1;
    m_starters.prepend(s);
    saveState();
    setStatus(QStringLiteral("Ekşi maya özel modu başlatıldı: %1").arg(s.name));
    emit dataChanged();
    return s.id;
}

bool FermentLabEngine::feedStarter(const QString &starterId,
                                   const QString &ratio,
                                   double peakRiseMultiplier,
                                   const QString &note)
{
    for (Starter &s : m_starters) {
        if (s.id != starterId) continue;
        s.lastFedMs = QDateTime::currentMSecsSinceEpoch();
        s.feedCount += 1;
        s.notifiedFeedDue = false;
        if (!ratio.trimmed().isEmpty()) s.ratio = ratio.trimmed();
        if (peakRiseMultiplier > 0.5) s.peakRiseMultiplier = std::clamp(peakRiseMultiplier, 0.5, 4.5);
        if (!note.trimmed().isEmpty()) s.notes = note.trimmed();
        saveState();
        setStatus(QStringLiteral("%1 beslendi (%2 • #%3).").arg(s.name, s.ratio).arg(s.feedCount));
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::setStarterMode(const QString &starterId, const QString &mode)
{
    for (Starter &s : m_starters) {
        if (s.id != starterId) continue;
        s.mode = (mode == QStringLiteral("fridge")) ? QStringLiteral("fridge") : QStringLiteral("room");
        s.feedIntervalHours = (s.mode == QStringLiteral("fridge")) ? 168 : 12;
        s.notifiedFeedDue = false;
        saveState();
        setStatus(QStringLiteral("%1 modu güncellendi: %2")
                      .arg(s.name, s.mode == QStringLiteral("fridge") ? QStringLiteral("Buzdolabı Uyku") : QStringLiteral("Oda Sıcaklığı")));
        emit dataChanged();
        return true;
    }
    return false;
}

bool FermentLabEngine::deleteStarter(const QString &starterId)
{
    for (int i = 0; i < m_starters.size(); ++i) {
        if (m_starters.at(i).id == starterId) {
            m_starters.removeAt(i);
            saveState();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QString FermentLabEngine::addCustomRecipe(const QString &title,
                                          const QString &category,
                                          const QString &summary,
                                          double idealTempC,
                                          double totalHours,
                                          const QString &ingredientsText,
                                          const QString &stepsText,
                                          double burpIntervalHours,
                                          const QString &sourceUrl)
{
    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) {
        setStatus(QStringLiteral("Reçete başlığı boş olamaz."));
        return {};
    }

    Recipe r;
    r.id = QStringLiteral("custom-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    r.title = cleanTitle;
    r.category = category.trimmed().isEmpty() ? inferCategoryFromText(cleanTitle) : category.trimmed();
    r.summary = summary.trimmed().isEmpty()
        ? QStringLiteral("Kullanıcı tarafından eklenen özel fermantasyon reçetesi.")
        : summary.trimmed();
    r.idealTempC = std::clamp(idealTempC, 4.0, 48.0);
    r.totalHours = std::max(1.0, totalHours);
    r.burpIntervalHours = std::max(0.0, burpIntervalHours);
    r.sourceUrl = sourceUrl.trimmed();
    r.builtin = false;

    for (const QString &line : ingredientsText.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString t = line.trimmed();
        if (!t.isEmpty()) r.ingredients.append(t);
    }
    for (const QString &line : stepsText.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString t = line.trimmed();
        if (!t.isEmpty()) r.steps.append(t);
    }
    if (r.steps.isEmpty()) {
        r.steps.append(QStringLiteral("Malzemeleri temiz cam kavanozda birleştir ve önerilen sıcaklıkta fermente et."));
    }
    r.stages.append({QStringLiteral("Ana Fermantasyon"), r.totalHours, r.burpIntervalHours, r.summary});

    m_recipes.prepend(r);
    saveState();
    setStatus(QStringLiteral("Reçete kütüphaneye eklendi: %1").arg(r.title));
    emit recipesChanged();
    return r.id;
}

bool FermentLabEngine::deleteCustomRecipe(const QString &recipeId)
{
    for (int i = 0; i < m_recipes.size(); ++i) {
        if (m_recipes.at(i).id == recipeId && !m_recipes.at(i).builtin) {
            m_recipes.removeAt(i);
            saveState();
            emit recipesChanged();
            return true;
        }
    }
    return false;
}

QVariantMap FermentLabEngine::parseRecipeHtml(const QString &html, const QString &sourceUrl)
{
    QVariantMap out;
    out.insert(QStringLiteral("ok"), false);

    // 1) Try JSON-LD schema.org/Recipe blocks
    static const QRegularExpression ldRx(
        QStringLiteral("<script[^>]*type=[\"']application/ld\\+json[\"'][^>]*>(.*?)</script>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    auto it = ldRx.globalMatch(html);
    while (it.hasNext()) {
        const QString rawJson = it.next().captured(1).trimmed();
        const QJsonDocument doc = QJsonDocument::fromJson(rawJson.toUtf8());
        if (doc.isNull()) continue;
        QJsonObject recipeObj;
        const bool found = doc.isObject()
            ? findRecipeJsonObject(doc.object(), recipeObj)
            : (doc.isArray() && findRecipeJsonObject(doc.array(), recipeObj));
        if (!found) continue;

        const QString title = stripHtmlTags(recipeObj.value(QStringLiteral("name")).toString());
        if (title.isEmpty()) continue;

        QStringList ings;
        for (const QJsonValue &iv : recipeObj.value(QStringLiteral("recipeIngredient")).toArray()) {
            const QString s = stripHtmlTags(iv.toString());
            if (!s.isEmpty()) ings << s;
        }
        const QStringList steps = extractStepsFromJsonLd(recipeObj.value(QStringLiteral("recipeInstructions")));
        const QString desc = stripHtmlTags(recipeObj.value(QStringLiteral("description")).toString());

        out.insert(QStringLiteral("ok"), true);
        out.insert(QStringLiteral("title"), title);
        out.insert(QStringLiteral("category"), inferCategoryFromText(title + QLatin1Char(' ') + desc));
        out.insert(QStringLiteral("summary"), desc.isEmpty() ? QStringLiteral("İnternetten otomatik içe aktarıldı.") : desc.left(260));
        out.insert(QStringLiteral("ingredients"), ings);
        out.insert(QStringLiteral("steps"), steps);
        out.insert(QStringLiteral("sourceUrl"), sourceUrl);
        return out;
    }

    // 2) Fallback: HTML <title> + meta description
    static const QRegularExpression titleRx(QStringLiteral("<title[^>]*>(.*?)</title>"),
                                            QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    const auto tm = titleRx.match(html);
    if (tm.hasMatch()) {
        const QString title = stripHtmlTags(tm.captured(1)).left(120);
        if (!title.isEmpty()) {
            out.insert(QStringLiteral("ok"), true);
            out.insert(QStringLiteral("title"), title);
            out.insert(QStringLiteral("category"), inferCategoryFromText(title));
            out.insert(QStringLiteral("summary"), QStringLiteral("Web sayfasından içe aktarıldı; malzeme ve aşamaları dilediğin gibi düzenleyebilirsin."));
            out.insert(QStringLiteral("ingredients"), QStringList{QStringLiteral("Kaynak sayfaya bakınız: %1").arg(sourceUrl)});
            out.insert(QStringLiteral("steps"), QStringList{QStringLiteral("Tarif kaynağı: %1").arg(sourceUrl)});
            out.insert(QStringLiteral("sourceUrl"), sourceUrl);
            return out;
        }
    }

    return out;
}

void FermentLabEngine::importRecipeFromUrl(const QString &urlText)
{
    const QString cleaned = urlText.trimmed();
    const QUrl url(cleaned);
    if (!url.isValid() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))) {
        setStatus(QStringLiteral("Geçerli bir http:// veya https:// tarif bağlantısı girin."));
        return;
    }
    m_webImportBusy = true;
    emit webImportChanged();
    setStatus(QStringLiteral("Tarif sayfası okunuyor..."));
    fetchCandidateUrls({cleaned}, 0);
}

void FermentLabEngine::searchAndImportRecipe(const QString &query)
{
    const QString q = query.trimmed();
    if (q.isEmpty()) {
        setStatus(QStringLiteral("Aranacak fermantasyon tarif adını veya URL'sini girin."));
        return;
    }
    if (q.startsWith(QStringLiteral("http://")) || q.startsWith(QStringLiteral("https://"))) {
        importRecipeFromUrl(q);
        return;
    }

    m_webImportBusy = true;
    emit webImportChanged();
    setStatus(QStringLiteral("İnternette aranıyor: %1").arg(q));

    QUrl searchUrl(QStringLiteral("https://html.duckduckgo.com/html/"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), q + QStringLiteral(" fermantasyon tarifi"));
    searchUrl.setQuery(uq);

    QNetworkRequest req(searchUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolFermentLab/0.1 (+https://zethropol.org)"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_webImportBusy = false;
            emit webImportChanged();
            setStatus(QStringLiteral("İnternet araması başarısız: %1").arg(reply->errorString()));
            return;
        }
        const QString html = QString::fromUtf8(reply->read(2 * 1024 * 1024));
        static const QRegularExpression uddgRx(QStringLiteral("uddg=([^&\"'<>\\s]+)"));
        QStringList candidates;
        auto it = uddgRx.globalMatch(html);
        while (it.hasNext() && candidates.size() < 4) {
            const QString decoded = QUrl::fromPercentEncoding(it.next().captured(1).toUtf8());
            if ((decoded.startsWith(QStringLiteral("http://")) || decoded.startsWith(QStringLiteral("https://")))
                && !decoded.contains(QStringLiteral("duckduckgo.com"))
                && !candidates.contains(decoded)) {
                candidates.append(decoded);
            }
        }
        if (candidates.isEmpty()) {
            m_webImportBusy = false;
            emit webImportChanged();
            setStatus(QStringLiteral("Aramada uygun tarif bağlantısı bulunamadı; doğrudan URL yapıştırmayı deneyin."));
            return;
        }
        fetchCandidateUrls(candidates, 0);
    });
}

void FermentLabEngine::fetchCandidateUrls(const QStringList &urls, int index)
{
    if (index >= urls.size()) {
        m_webImportBusy = false;
        emit webImportChanged();
        setStatus(QStringLiteral("Sayfalardan yapılandırılmış tarif çıkarılamadı."));
        return;
    }

    const QString targetUrl = urls.at(index);
    QNetworkRequest req{QUrl(targetUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolFermentLab/0.1 (+https://zethropol.org)"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, urls, index, targetUrl]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const QString html = QString::fromUtf8(reply->read(2 * 1024 * 1024));
            const QVariantMap parsed = parseRecipeHtml(html, targetUrl);
            if (parsed.value(QStringLiteral("ok")).toBool()) {
                addCustomRecipe(
                    parsed.value(QStringLiteral("title")).toString(),
                    parsed.value(QStringLiteral("category")).toString(),
                    parsed.value(QStringLiteral("summary")).toString(),
                    22.0,
                    48.0,
                    parsed.value(QStringLiteral("ingredients")).toStringList().join(QLatin1Char('\n')),
                    parsed.value(QStringLiteral("steps")).toStringList().join(QLatin1Char('\n')),
                    24.0,
                    targetUrl);
                m_webImportBusy = false;
                emit webImportChanged();
                return;
            }
        }
        fetchCandidateUrls(urls, index + 1);
    });
}

QVariantMap FermentLabEngine::calculateBrine(double vegetableGrams, double waterGrams, double saltPct) const
{
    const double veg = std::max(0.0, vegetableGrams);
    const double water = std::max(0.0, waterGrams);
    const double pct = std::clamp(saltPct, 1.5, 10.0);
    const double total = veg + water;
    const double saltGrams = (total * pct) / 100.0;
    const double teaspoons = saltGrams / 6.0; // ~6 g per tsp coarse sea/rock salt
    QString safetyNote;
    if (pct < 2.0) {
        safetyNote = QStringLiteral("Uyarı: %2 altındaki tuzluluk istenmeyen bakterileri baskılamada yetersiz kalabilir.");
    } else if (pct <= 2.5) {
        safetyNote = QStringLiteral("Lahana (sauerkraut) ve ince doğranmış sebzeler için ideal laktik aralık.");
    } else if (pct <= 4.0) {
        safetyNote = QStringLiteral("Salatalık, biber, havuç ve bütün sebze turşuları için en güvenli çıtır aralık.");
    } else {
        safetyNote = QStringLiteral("Yüksek tuzluluk — sıcak hava veya uzun süreli saklama için uygun.");
    }
    return QVariantMap{
        {QStringLiteral("totalGrams"), std::round(total * 10.0) / 10.0},
        {QStringLiteral("saltGrams"), std::round(saltGrams * 10.0) / 10.0},
        {QStringLiteral("approxTeaspoons"), std::round(teaspoons * 10.0) / 10.0},
        {QStringLiteral("safetyNote"), safetyNote}
    };
}

QVariantMap FermentLabEngine::calculateStarterFeed(double targetTotalGrams, int ratioParts, int hydrationPct) const
{
    const double target = std::max(30.0, targetTotalGrams);
    const int parts = qBound(1, ratioParts, 10);
    const double hyd = qBound(40, hydrationPct, 150) / 100.0;
    // total = starter * (1 + parts + parts * hyd)
    const double denom = 1.0 + parts + parts * hyd;
    const double starterG = target / denom;
    const double flourG = starterG * parts;
    const double waterG = flourG * hyd;
    return QVariantMap{
        {QStringLiteral("starterGrams"), std::round(starterG)},
        {QStringLiteral("flourGrams"), std::round(flourG)},
        {QStringLiteral("waterGrams"), std::round(waterG)},
        {QStringLiteral("totalGrams"), std::round(starterG + flourG + waterG)},
        {QStringLiteral("ratioLabel"), QStringLiteral("1:%1:%1 (%2% hidrasyon)").arg(parts).arg(qBound(40, hydrationPct, 150))}
    };
}

QVariantMap FermentLabEngine::calculateKombucha(double liters) const
{
    const double l = std::clamp(liters, 0.5, 20.0);
    return QVariantMap{
        {QStringLiteral("waterMl"), std::round(l * 850.0)},
        {QStringLiteral("teaGrams"), std::round(l * 6.0 * 10.0) / 10.0},
        {QStringLiteral("sugarGrams"), std::round(l * 70.0)},
        {QStringLiteral("starterMl"), std::round(l * 150.0)},
        {QStringLiteral("secondFermentFruitMl"), std::round(l * 120.0)}
    };
}

QVariantMap FermentLabEngine::estimateTempDuration(double baseHours, double idealTempC, double actualTempC) const
{
    const double adj = adjustedHoursForTemp(baseHours, idealTempC, actualTempC);
    const double ratio = baseHours > 0.0 ? (adj / baseHours) : 1.0;
    QString note;
    if (actualTempC > idealTempC + 2.0) {
        note = QStringLiteral("Ortam sıcak — fermantasyon hızlanır; aşırı ekşimeyi önlemek için daha erken tadım yap.");
    } else if (actualTempC < idealTempC - 2.0) {
        note = QStringLiteral("Ortam serin — fermantasyon yavaşlar; daha derin ve dengeli aroma oluşur.");
    } else {
        note = QStringLiteral("İdeal sıcaklık aralığında — standart süre geçerlidir.");
    }
    return QVariantMap{
        {QStringLiteral("adjustedHours"), std::round(adj * 10.0) / 10.0},
        {QStringLiteral("adjustedText"), formatDurationTr(adj)},
        {QStringLiteral("speedFactor"), std::round(ratio * 100.0) / 100.0},
        {QStringLiteral("note"), note}
    };
}

void FermentLabEngine::dispatchDesktopNotification(const QString &title, const QString &body) const
{
    if (!m_desktopNotificationsEnabled) return;
    const QString notifyBin = QStandardPaths::findExecutable(QStringLiteral("notify-send"));
    if (notifyBin.isEmpty()) return;
    QProcess::startDetached(notifyBin, {
        QStringLiteral("-a"), QStringLiteral("Zethropol FermentLab"),
        QStringLiteral("-i"), QStringLiteral("zethropol-ferment-lab"),
        QStringLiteral("-u"), QStringLiteral("normal"),
        title,
        body
    });
}

int FermentLabEngine::checkDueReminders(bool sendNotifications)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    int triggered = 0;
    bool dirty = false;

    for (Batch &b : m_batches) {
        if (b.status != QStringLiteral("active")) continue;
        const QVariantMap vm = batchToVariant(b, now);
        if (vm.value(QStringLiteral("stageDue")).toBool() && !b.notifiedStageDone) {
            b.notifiedStageDone = true;
            dirty = true;
            ++triggered;
            if (sendNotifications) {
                dispatchDesktopNotification(
                    QStringLiteral("FermentLab — Aşama Tamamlandı"),
                    QStringLiteral("%1 (%2) süresi doldu; kontrol veya sonraki aşama zamanı.").arg(b.name, vm.value(QStringLiteral("currentStageName")).toString()));
            }
        }
        if (vm.value(QStringLiteral("burpDue")).toBool() && !b.notifiedBurpDue) {
            b.notifiedBurpDue = true;
            dirty = true;
            ++triggered;
            if (sendNotifications) {
                dispatchDesktopNotification(
                    QStringLiteral("FermentLab — Gaz Alma Zamanı"),
                    QStringLiteral("%1 kavanoz/şişe basıncını kontrollü şekilde alın.").arg(b.name));
            }
        }
    }

    for (Starter &s : m_starters) {
        if (starterToVariant(s, now).value(QStringLiteral("feedDue")).toBool() && !s.notifiedFeedDue) {
            s.notifiedFeedDue = true;
            dirty = true;
            ++triggered;
            if (sendNotifications) {
                dispatchDesktopNotification(
                    QStringLiteral("FermentLab — Ekşi Maya Besleme"),
                    QStringLiteral("%1 (%2) besleme zamanı geldi.").arg(s.name, s.ratio));
            }
        }
    }

    if (dirty) {
        saveState();
        emit dataChanged();
    }
    return triggered;
}

void FermentLabEngine::sendTestNotification()
{
    dispatchDesktopNotification(
        QStringLiteral("Zethropol FermentLab"),
        QStringLiteral("Masaüstü bildirimleri aktif! Besleme, gaz alma ve aşama süreleri buradan bildirilecek."));
    setStatus(QStringLiteral("Test bildirimi gönderildi."));
}

QVariantList FermentLabEngine::safetyGuides() const
{
    return {
        QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("danger")},
            {QStringLiteral("title"), QStringLiteral("Kahm Mayası vs Gerçek Küf Ayrımı")},
            {QStringLiteral("summary"), QStringLiteral("Beyaz, düz veya ince kırışık zar genellikle zararsız Kahm mayasıdır (yüzeyden alınıp soğutulabilir). Tüylü, kadifemsi, yeşil, mavi, siyah veya pembe lekeler GERÇEK KÜFTÜR — üstten sıyırmak yetmez, tüm kavanoz kesinlikle atılmalıdır.")}
        },
        QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("danger")},
            {QStringLiteral("title"), QStringLiteral("Kırmızı Bayraklar — Ne Zaman Atılmalı?")},
            {QStringLiteral("summary"), QStringLiteral("Çürük, lağım, amonyak veya bozuk et kokusu; tüylü/renkli küf; sümüksü yapışkan bozulma; düşük asitli/yağlı ortamda pH > 4.6 şüphesi (botulizm riski) varsa kesinlikle tadına bile bakmadan imha edin.")}
        },
        QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("warning")},
            {QStringLiteral("title"), QStringLiteral("2F Cam Şişe Patlama Riski (Kombucha / Su Kefiri)")},
            {QStringLiteral("summary"), QStringLiteral("İkincil gazlanma (2F) için yalnızca basınca dayanıklı kalın yuvarlak cam şişeler (flip-top) kullanın; kare/dekoratif şişeler patlayabilir. 12–24 saatte bir kontrollü gaz alın ve açmadan önce mutlaka buzdolabında iyice soğutun.")}
        },
        QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("info")},
            {QStringLiteral("title"), QStringLiteral("Su, Tuz ve Kap Hijyeni Altın Kuralları")},
            {QStringLiteral("summary"), QStringLiteral("Klorlu musluk suyu probiyotikleri öldürür (içme/filtre su kullanın). İyotlu sofra tuzu laktik bakterileri baskılar (iyotsuz kaya/deniz tuzu kullanın). Asidik fermantasyonda alüminyum/bakır yerine cam veya gıda sınıfı seramik kap kullanın; sebzeleri her zaman salamura altında tutun.")}
        }
    };
}

QVariantList FermentLabEngine::troubleshootingGuides() const
{
    return {
        QVariantMap{
            {QStringLiteral("problem"), QStringLiteral("Ekşi maya kabarmıyor veya çok yavaş")},
            {QStringLiteral("cause"), QStringLiteral("Ortam sıcaklığı 18°C altında, klorlu su kullanımı veya yetersiz besleme sıklığı.")},
            {QStringLiteral("solution"), QStringLiteral("24–26°C ılık bir ortama alın, %30 tam çavdar unu + klorsuz ılık su ile 1:1:1 oranında 2 gün üst üste besleyin.")}
        },
        QVariantMap{
            {QStringLiteral("problem"), QStringLiteral("Ev yoğurdu tutmadı veya çok sulandı")},
            {QStringLiteral("cause"), QStringLiteral("Mayalama sıcaklığı 48°C üstündeyse bakteriler ölür; 38°C altındaysa yavaş kalır. Sütün 85°C ön ısıtması atlanırsa su salar.")},
            {QStringLiteral("solution"), QStringLiteral("Sütü 85°C'de 10 dk tutup 43–45°C'ye indirin, mayalarken sarsmayın ve mayalama sonrası kapağı açık 12 saat buzdolabında dinlendirin.")}
        },
        QVariantMap{
            {QStringLiteral("problem"), QStringLiteral("Turşu yumuşadı veya içi boşaldı")},
            {QStringLiteral("cause"), QStringLiteral("Yetersiz tuz (%2 altı), çok sıcak ortam (>26°C) veya salatalık çiçek ucunun kesilmemesi.")},
            {QStringLiteral("solution"), QStringLiteral("%3–3.5 iyotsuz kaya tuzu kullanın, çiçek ucunu 2 mm kesin ve kavanoza tannin kaynağı (vişne/defne/üzüm yaprağı) ekleyin.")}
        },
        QVariantMap{
            {QStringLiteral("problem"), QStringLiteral("Kombucha aşırı sirkeleşti veya gazlanmadı")},
            {QStringLiteral("cause"), QStringLiteral("1F süresi çok uzun tutuldu (sirkeleşme) veya 2F şişe kapağı hava kaçırıyor (gazsızlık).")},
            {QStringLiteral("solution"), QStringLiteral("1F'yi 5. günden itibaren tadın. Aşırı sirkeleşen partiyi yeni partide starter çayı veya salata sirkesi olarak kullanın; 2F için contası sağlam şişe seçin.")}
        },
        QVariantMap{
            {QStringLiteral("problem"), QStringLiteral("Turşu/kombucha yüzeyinde beyaz ince zar oluştu")},
            {QStringLiteral("cause"), QStringLiteral("Oksijen teması sonucu oluşan zararsız Kahm mayası (sebzeler suyun üzerine çıkmış olabilir).")},
            {QStringLiteral("solution"), QStringLiteral("Tüylü veya renkli değilse temiz kaşıkla yüzeyi alın, sebzeleri ağırlıkla salamura altına bastırın ve kavanozu buzdolabına kaldırın.")}
        }
    };
}
