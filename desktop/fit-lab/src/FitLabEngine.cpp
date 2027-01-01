#include "FitLabEngine.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

QString evidenceLabelTr(const QString &grade)
{
    if (grade == QStringLiteral("A")) return QStringLiteral("A — Güçlü Bilimsel Kanıt");
    if (grade == QStringLiteral("B")) return QStringLiteral("B — Orta Düzey Kanıt");
    if (grade == QStringLiteral("C")) return QStringLiteral("C — Sınırlı Kanıt");
    return QStringLiteral("D — Yetersiz / Desteklenmeyen İddia");
}

} // namespace

FitLabEngine::FitLabEngine(const QString &dataDirOverride, QObject *parent)
    : QObject(parent)
{
    QString baseDir = dataDirOverride.trimmed();
    if (baseDir.isEmpty()) {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (baseDir.isEmpty()) {
            baseDir = QDir::homePath() + QStringLiteral("/.local/share/zethropol-fit-lab");
        }
    }
    QDir().mkpath(baseDir);
    m_dataFilePath = QDir(baseDir).filePath(QStringLiteral("fit_lab_data.json"));

    seedExercises();
    seedPrograms();
    seedSupplements();
    seedScienceAndGlossary();
    loadState();

    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        if (!m_timerRunning) return;
        if (m_timerRemainingSeconds > 1) {
            --m_timerRemainingSeconds;
            emit timerChanged();
            return;
        }
        // Phase reached zero
        if (m_timerMode == QStringLiteral("rest")) {
            m_timerRemainingSeconds = 0;
            m_timerRunning = false;
            m_timerPhase = QStringLiteral("Dinlenme Bitti!");
            m_timer.stop();
            dispatchNotification(QStringLiteral("FitLab — Dinlenme Süresi Doldu"),
                                 QStringLiteral("Sonraki set için hazırsın!"));
            setStatus(QStringLiteral("Dinlenme süresi doldu."));
            emit timerChanged();
        } else {
            // HIIT state machine
            if (m_timerPhase == QStringLiteral("Çalışma")) {
                if (m_timerCurrentRound >= m_timerTotalRounds) {
                    m_timerRemainingSeconds = 0;
                    m_timerRunning = false;
                    m_timerPhase = QStringLiteral("HIIT Tamamlandı!");
                    m_timer.stop();
                    dispatchNotification(QStringLiteral("FitLab — HIIT Tamamlandı"),
                                         QStringLiteral("%1 turluk HIIT antrenmanını bitirdin!").arg(m_timerTotalRounds));
                    setStatus(QStringLiteral("HIIT antrenmanı tamamlandı!"));
                } else {
                    m_timerPhase = QStringLiteral("Dinlenme");
                    m_timerRemainingSeconds = m_hiitRestSec;
                    dispatchNotification(QStringLiteral("FitLab — Dinlenme"),
                                         QStringLiteral("Tur %1/%2 bitti, %3 sn nefeslen.").arg(m_timerCurrentRound).arg(m_timerTotalRounds).arg(m_hiitRestSec));
                }
            } else {
                ++m_timerCurrentRound;
                m_timerPhase = QStringLiteral("Çalışma");
                m_timerRemainingSeconds = m_hiitWorkSec;
                dispatchNotification(QStringLiteral("FitLab — Çalışma Başladı"),
                                     QStringLiteral("Tur %1/%2 — %3 sn yüksek tempo!").arg(m_timerCurrentRound).arg(m_timerTotalRounds).arg(m_hiitWorkSec));
            }
            emit timerChanged();
        }
    });
}

void FitLabEngine::seedExercises()
{
    m_exercises.clear();
    auto add = [&](const QString &id, const QString &name, const QString &energy, const QString &env,
                   const QString &equip, const QString &diff, const QString &prim, const QString &sec,
                   const QString &mtype, const QStringList &steps, const QStringList &mistakes,
                   const QString &safety, const QString &altId, const QString &altLabel) {
        m_exercises.append(Exercise{id, name, energy, env, equip, diff, prim, sec, mtype, steps, mistakes, safety, altId, altLabel});
    };

    // --- AEROBİK AĞIRLIKLI (14 Hareket) ---
    add(QStringLiteral("ex-brisk-walk"), QStringLiteral("Tempolu Yürüyüş"), QStringLiteral("Aerobik"), QStringLiteral("Açık Alan"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Alt vücut, kardiyovasküler sistem"), QStringLiteral("Kalça, core"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("Dik duruşla omuzları geride tut."), QStringLiteral("Kolları 90° bükerek ritmik salla."), QStringLiteral("Konuşabilir ama şarkı söyleyemez tempoda (Zone 2) yürü.")},
        {QStringLiteral("Aşırı uzun adım atmak"), QStringLiteral("Öne kambur eğilmek")},
        QStringLiteral("Eklem dostu en güvenli başlangıç kardiyosudur; destekleyici ayakkabı seç."),
        QStringLiteral("ex-elliptical"), QStringLiteral("Eliptik Bisiklet (Salon)"));

    add(QStringLiteral("ex-running"), QStringLiteral("Tempo / Zone 2 Koşu"), QStringLiteral("Aerobik"), QStringLiteral("Açık Alan"), QStringLiteral("Ekipmansız"), QStringLiteral("Orta"),
        QStringLiteral("Quadriceps, hamstring, baldır, kalp"), QStringLiteral("Kalça, core"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("5 dk yürüyüşle ısın."), QStringLiteral("Orta ayak inişi ve dakikada ~170–180 kadans hedefle."), QStringLiteral("Burun-ağız kontrollü ritmik nefes al.")},
        {QStringLiteral("Isınmadan hızlı başlamak"), QStringLiteral("Haftalık mesafeyi %10'dan fazla artırmak")},
        QStringLiteral("Diz veya kaval kemiği ağrısında düşük darbeli alternatiflere geç."),
        QStringLiteral("ex-treadmill"), QStringLiteral("Koşu Bandı (Salon)"));

    add(QStringLiteral("ex-treadmill"), QStringLiteral("Koşu Bandı (Eğimli Yürüyüş / Koşu)"), QStringLiteral("Aerobik"), QStringLiteral("Salon"), QStringLiteral("Kardiyo"), QStringLiteral("Başlangıç"),
        QStringLiteral("Kalça, bacak, kardiyovasküler sistem"), QStringLiteral("Baldır, core"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("Eğimi %1–%8 arası hedefine göre ayarla."), QStringLiteral("Tutamaklara yaslanmadan doğal kol salınımı kullan."), QStringLiteral("Son 5 dakikada hızı kademeli düşürerek soğuma yap.")},
        {QStringLiteral("Yan korkuluklara tutunarak yürümek"), QStringLiteral("Ekrana bakarken boynu bükmek")},
        QStringLiteral("Emniyet klipsini tak; yüksek eğimde düşük hız seç."),
        QStringLiteral("ex-brisk-walk"), QStringLiteral("Tempolu Yürüyüş (Açık Alan)"));

    add(QStringLiteral("ex-cycling"), QStringLiteral("Sabit Bisiklet / Spinning"), QStringLiteral("Aerobik"), QStringLiteral("Salon"), QStringLiteral("Kardiyo"), QStringLiteral("Başlangıç"),
        QStringLiteral("Quadriceps, hamstring, kalp"), QStringLiteral("Kalça, baldır"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("Sele yüksekliğini pedal en alttayken diz hafif bükülü (25°) olacak şekilde ayarla."), QStringLiteral("75–95 RPM kadansla akıcı çevir."), QStringLiteral("Gidona aşırı yüklenmeden core kaslarını aktif tut.")},
        {QStringLiteral("Selenin çok alçak olması (diz önü ağrısı)"), QStringLiteral("Aşırı düşük kadansta yüksek direnç")},
        QStringLiteral("Diz eklemine darbesiz yük bindirdiği için toparlanma ve kilo yönetimi için idealdir."),
        QStringLiteral("ex-jumping-jacks"), QStringLiteral("Jumping Jacks (Ev)"));

    add(QStringLiteral("ex-rowing"), QStringLiteral("Kürek Ergometresi (Rowing)"), QStringLiteral("Aerobik"), QStringLiteral("Salon"), QStringLiteral("Kardiyo"), QStringLiteral("Orta"),
        QStringLiteral("Tüm vücut (%60 bacak, %20 core, %20 sırt)"), QStringLiteral("Ön kol, omuz"), QStringLiteral("Kondisyon"),
        {QStringLiteral("Bacaklarla güçlü itişle başla, gövdeyi hafif geriye yatır, en son kolları göğüs altına çek."), QStringLiteral("Dönüşte tam tersi sıra: kollar → gövde → bacaklar."), QStringLiteral("Damper ayarını 4–6 arasında tut.")},
        {QStringLiteral("Sadece kollarla çekmek"), QStringLiteral("Sırtı yuvarlamak")},
        QStringLiteral("Bel gerginliğini önlemek için gövde açısını kontrollü tut."),
        QStringLiteral("ex-mountain-climber"), QStringLiteral("Mountain Climber (Ev)"));

    add(QStringLiteral("ex-elliptical"), QStringLiteral("Eliptik Bisiklet"), QStringLiteral("Aerobik"), QStringLiteral("Salon"), QStringLiteral("Kardiyo"), QStringLiteral("Başlangıç"),
        QStringLiteral("Alt vücut, üst vücut itiş/çekiş, kalp"), QStringLiteral("Core"), QStringLiteral("Düşük Darbeli Kardiyo"),
        {QStringLiteral("Topukları pedalda sabit tut."), QStringLiteral("Kolları aktif itip çekerek tüm vücudu devreye sok."), QStringLiteral("Direnci zıplama olmadan akıcı hareket edecek seviyede seç.")},
        {QStringLiteral("Sıfır dirençte kontrolsüz hızlı çevirmek"), QStringLiteral("Parmak ucunda basmak")},
        QStringLiteral("Eklem hassasiyeti olanlar için koşuya mükemmel düşük darbeli alternatiftir."),
        QStringLiteral("ex-brisk-walk"), QStringLiteral("Tempolu Yürüyüş (Açık Alan)"));

    add(QStringLiteral("ex-jump-rope"), QStringLiteral("İp Atlama"), QStringLiteral("Aerobik"), QStringLiteral("İkisi"), QStringLiteral("Kardiyo"), QStringLiteral("Orta"),
        QStringLiteral("Baldır, kardiyovasküler sistem"), QStringLiteral("Omuz, ön kol, koordinasyon"), QStringLiteral("Kondisyon"),
        {QStringLiteral("Dirsekleri gövdeye yakın tut, ipi bileklerden çevir."), QStringLiteral("Yalnızca 2–3 cm yüksekliğe yumuşakça zıpla."), QStringLiteral("Başlangıçta 30 sn atla / 30 sn dinlen aralıklarıyla başla.")},
        {QStringLiteral("Çok yükseğe zıplamak"), QStringLiteral("Kolları geniş açarak çevirmek")},
        QStringLiteral("Sert beton yerine mat veya kauçuk zemin tercih et."),
        QStringLiteral("ex-jumping-jacks"), QStringLiteral("Jumping Jacks (Ev)"));

    add(QStringLiteral("ex-swimming"), QStringLiteral("Yüzme (Serbest / Sırtüstü)"), QStringLiteral("Aerobik"), QStringLiteral("Açık Alan"), QStringLiteral("Ekipmansız"), QStringLiteral("Orta"),
        QStringLiteral("Sırt, omuz, core, kalp"), QStringLiteral("Bacak, göğüs"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("Gövdeyi su yüzeyinde yatay ve uzun tut."), QStringLiteral("Suyun içinde nefes ver, yana dönüşte nefes al."), QStringLiteral("Tekniği bozmadan düzenli setler (örn. 4x100m) yüz.")},
        {QStringLiteral("Başı fazla kaldırmak (kalçanın batması)"), QStringLiteral("Nefesi su altında tutmak")},
        QStringLiteral("Sıfır eklem darbesi ile tüm vücut aerobik kapasite geliştirir."),
        QStringLiteral("ex-rowing"), QStringLiteral("Kürek Ergometresi (Salon)"));

    add(QStringLiteral("ex-jumping-jacks"), QStringLiteral("Jumping Jacks"), QStringLiteral("Aerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Kardiyovasküler sistem, baldır, omuz"), QStringLiteral("Kalça abdüktörleri, core"), QStringLiteral("Isınma / Kardiyo"),
        {QStringLiteral("Ayakları yanlara açarken kolları baş üstünde birleştir."), QStringLiteral("Dizleri hafif yumuşak tutarak parmak uçlarına in."), QStringLiteral("Düşük darbeli versiyon için sıçramadan yana adım at.")},
        {QStringLiteral("Topuklara sert basmak"), QStringLiteral("Omuzları kulaklara çekmek")},
        QStringLiteral("Diz hassasiyetinde düşük darbeli 'Step Jack' varyasyonunu kullan."),
        QStringLiteral("ex-cycling"), QStringLiteral("Sabit Bisiklet (Salon)"));

    add(QStringLiteral("ex-high-knees"), QStringLiteral("High Knees (Yüksek Diz)"), QStringLiteral("Aerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Orta"),
        QStringLiteral("Kalça fleksörleri, quadriceps, kalp"), QStringLiteral("Core, baldır"), QStringLiteral("Kardiyo"),
        {QStringLiteral("Dik duruşta dizleri sırayla kalça hizasına çek."), QStringLiteral("Karşı kolu koşu ritminde yukarı kaldır."), QStringLiteral("Yumuşak ayak önü inişleriyle ritmi koru.")},
        {QStringLiteral("Gövdeyi geriye yaslamak"), QStringLiteral("Nefesi tutmak")},
        QStringLiteral("Kısa aralıklarla (20–40 sn) uygula."),
        QStringLiteral("ex-stair-climber"), QStringLiteral("Stair Climber (Salon)"));

    add(QStringLiteral("ex-stair-climber"), QStringLiteral("Stair Climber / Merdiven Çıkma"), QStringLiteral("Aerobik"), QStringLiteral("Salon"), QStringLiteral("Kardiyo"), QStringLiteral("Orta"),
        QStringLiteral("Gluteal kaslar, quadriceps, kalp"), QStringLiteral("Baldır, hamstring"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("Tüm ayağını basamağa tam yerleştir."), QStringLiteral("Korkuluklara abanmadan dik duruşla çık."), QStringLiteral("Sabit ve sürdürülebilir basamak hızı seç.")},
        {QStringLiteral("Korkuluklara tüm vücut ağırlığını vermek"), QStringLiteral("Sadece parmak ucuyla basmak")},
        QStringLiteral("Kalça ve aerobik güç için çok etkilidir; diz ağrısında hızı düşür."),
        QStringLiteral("ex-high-knees"), QStringLiteral("High Knees (Ev)"));

    add(QStringLiteral("ex-shadow-boxing"), QStringLiteral("Gölge Boksu (Shadow Boxing)"), QStringLiteral("Aerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Omuz, core, kardiyovasküler sistem"), QStringLiteral("Bacak, sırt"), QStringLiteral("Kondisyon"),
        {QStringLiteral("Gard pozisyonunda hafif ayak hareketleriyle başla."), QStringLiteral("Direkt, kroşe ve aparkat kombinasyonlarını kalça rotasyonuyla at."), QStringLiteral("Her yumrukta kısa nefes ver (2–3 dakikalık rauntlar).")},
        {QStringLiteral("Dirsekleri tamamen kilitlemek"), QStringLiteral("Omuzları kasmak")},
        QStringLiteral("Dirsek eklemini korumak için yumruk sonunda hafif yumuşaklık bırak."),
        QStringLiteral("ex-battle-rope"), QStringLiteral("Battle Rope (Salon)"));

    add(QStringLiteral("ex-mountain-climber"), QStringLiteral("Mountain Climber"), QStringLiteral("Aerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Orta"),
        QStringLiteral("Core, kalça fleksörleri, omuz"), QStringLiteral("Quadriceps, kalp"), QStringLiteral("Kondisyon"),
        {QStringLiteral("Yüksek plank pozisyonunda elleri omuz altına yerleştir."), QStringLiteral("Kalçayı sabit tutarak dizleri sırayla göğse çek."), QStringLiteral("Bel çukurlaşmadan nefesle tempo tut.")},
        {QStringLiteral("Kalçayı çok yukarı kaldırmak"), QStringLiteral("Omuzların ellerin gerisinde kalması")},
        QStringLiteral("El bileği hassasiyetinde yükseltilmiş sehpa/bank üzerinde uygula."),
        QStringLiteral("ex-rowing"), QStringLiteral("Kürek Ergometresi (Salon)"));

    add(QStringLiteral("ex-hiking"), QStringLiteral("Doğa Yürüyüşü (Hiking)"), QStringLiteral("Aerobik"), QStringLiteral("Açık Alan"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Alt vücut, denge, kardiyovasküler sistem"), QStringLiteral("Core, ayak bileği stabilizatörleri"), QStringLiteral("Dayanıklılık"),
        {QStringLiteral("Zemine uygun kaymaz tabanlı ayakkabı seç."), QStringLiteral("Yokuşlarda kısa ve ritmik adımlar at."), QStringLiteral("Su ve elektrolit alımını düzenli planla.")},
        {QStringLiteral("Susuz kalmak"), QStringLiteral("İnişlerde dizleri kilitlemek")},
        QStringLiteral("İnişlerde baton kullanımı diz yükünü belirgin biçimde azaltır."),
        QStringLiteral("ex-treadmill"), QStringLiteral("Eğimli Koşu Bandı (Salon)"));

    // --- ANAEROBİK AĞIRLIKLI (22 Hareket) ---
    add(QStringLiteral("ex-bw-squat"), QStringLiteral("Bodyweight Squat"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Quadriceps, gluteal kaslar"), QStringLiteral("Hamstring, core"), QStringLiteral("Kuvvet"),
        {QStringLiteral("Ayakları omuz genişliğinde aç, parmak uçları hafif dışa baksın."), QStringLiteral("Kalçayı geriye ve aşağıya indir, göğsü dik tut."), QStringLiteral("Dizleri ayak parmak yönünde tutarak topuklardan itişle kalk.")},
        {QStringLiteral("Dizlerin içe çökmesi (valgus)"), QStringLiteral("Topukların yerden kalkması")},
        QStringLiteral("Ağrısız hareket açıklığında çalış; gerekirse arkaya sandalye koy."),
        QStringLiteral("ex-barbell-squat"), QStringLiteral("Barbell Back Squat (Salon)"));

    add(QStringLiteral("ex-goblet-squat"), QStringLiteral("Goblet Squat"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Başlangıç"),
        QStringLiteral("Quadriceps, gluteal kaslar"), QStringLiteral("Core, üst sırt"), QStringLiteral("Kuvvet"),
        {QStringLiteral("Dambılı veya kettlebell'i göğüs hizasında dikey tut."), QStringLiteral("Dirsekler dizlerin içine gelecek şekilde kontrollü çömel."), QStringLiteral("Gövdeyi dik tutarak güçlü şekilde başlangıca dön.")},
        {QStringLiteral("Ağırlığı göğüsten uzaklaştırmak"), QStringLiteral("Alt noktada beli yuvarlamak")},
        QStringLiteral("Squat tekniğini öğrenmek için en güvenli ağırlıklı varyasyondur."),
        QStringLiteral("ex-bw-squat"), QStringLiteral("Bodyweight Squat (Ekipmansız)"));

    add(QStringLiteral("ex-barbell-squat"), QStringLiteral("Barbell Back Squat"), QStringLiteral("Anaerobik"), QStringLiteral("Salon"), QStringLiteral("Bar/Makine"), QStringLiteral("Orta"),
        QStringLiteral("Quadriceps, gluteal kaslar"), QStringLiteral("Hamstring, erector spinae, core"), QStringLiteral("Kuvvet"),
        {QStringLiteral("Barı üst sırt/trapez üzerine güvenli şekilde yerleştir, karın içi basınç (bracing) oluştur."), QStringLiteral("Kalça ve dizleri eşzamanlı kırarak paralel veya altına in."), QStringLiteral("Orta ayak dengesini koruyarak dikey çizgide yüksel.")},
        {QStringLiteral("Barı boyun omurlarına koymak"), QStringLiteral("Kontrolsüz hızlı iniş")},
        QStringLiteral("Mutlaka güvenlik barları (safety pins) ayarlı rack içinde çalış."),
        QStringLiteral("ex-goblet-squat"), QStringLiteral("Goblet Squat (Ev / Dambıl)"));

    add(QStringLiteral("ex-leg-press"), QStringLiteral("Leg Press"), QStringLiteral("Anaerobik"), QStringLiteral("Salon"), QStringLiteral("Bar/Makine"), QStringLiteral("Başlangıç"),
        QStringLiteral("Quadriceps, gluteal kaslar"), QStringLiteral("Hamstring"), QStringLiteral("Hipertrofi"),
        {QStringLiteral("Sırtı ve kalçayı mindere tam yapıştır."), QStringLiteral("Ayakları platforma omuz genişliğinde yerleştir, kilitleri aç."), QStringLiteral("Dizleri göğse kontrollü indir (kalça minderden kalkmadan) ve dizleri kilitlemeden it.")},
        {QStringLiteral("Tepede dizleri tam kilitlemek"), QStringLiteral("Alt noktada belin minderden kalkması")},
        QStringLiteral("Güvenlik durdurucularını her zaman ayarla."),
        QStringLiteral("ex-bulgarian-split"), QStringLiteral("Bulgarian Split Squat (Ev)"));

    add(QStringLiteral("ex-pushup"), QStringLiteral("Şınav (Push-up)"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Göğüs (pectoralis), triceps"), QStringLiteral("Ön omuz, core"), QStringLiteral("İtiş / Kuvvet"),
        {QStringLiteral("Eller omuz genişliğinden biraz açık, vücut baştan topuğa düz çizgide."), QStringLiteral("Dirsekleri gövdeyle ~45° açıda tutarak göğsü yere yaklaştır."), QStringLiteral("Karın ve kalçayı sıkı tutarak güçlüce it.")},
        {QStringLiteral("Belin aşağı sarkması"), QStringLiteral("Dirseklerin 90° dışa açılması")},
        QStringLiteral("Zorlanıyorsan yükseltilmiş eğimli (Incline Push-up) varyasyonla başla."),
        QStringLiteral("ex-bench-press"), QStringLiteral("Barbell Bench Press (Salon)"));

    add(QStringLiteral("ex-bench-press"), QStringLiteral("Barbell Bench Press"), QStringLiteral("Anaerobik"), QStringLiteral("Salon"), QStringLiteral("Bar/Makine"), QStringLiteral("Orta"),
        QStringLiteral("Göğüs, ön omuz, triceps"), QStringLiteral("Üst sırt stabilizatörleri"), QStringLiteral("İtiş / Kuvvet"),
        {QStringLiteral("Kürek kemiklerini geriye ve aşağıya sabitle, ayakları yere sağlam bas."), QStringLiteral("Barı alt göğüs hizasına kontrollü indir (dirsekler ~45°)."), QStringLiteral("Hafif çapraz bir yay çizerek omuz hizasına it.")},
        {QStringLiteral("Barı göğüsten sektirmek"), QStringLiteral("Kalçayı sehpadan kaldırmak")},
        QStringLiteral("Ağır setlerde gözcü (spotter) veya güvenlik barı kullan."),
        QStringLiteral("ex-db-floor-press"), QStringLiteral("Dumbbell Floor Press (Ev)"));

    add(QStringLiteral("ex-db-floor-press"), QStringLiteral("Dumbbell Chest / Floor Press"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Başlangıç"),
        QStringLiteral("Göğüs, triceps"), QStringLiteral("Ön omuz"), QStringLiteral("İtiş / Kuvvet"),
        {QStringLiteral("Yerde veya sehpada sırtüstü uzan, dambılları göğüs hizasına al."), QStringLiteral("Dirsekler yere/sehpa hizasına nazikçe değene kadar indir."), QStringLiteral("Kontrollü nefes vererek yukarı it.")},
        {QStringLiteral("Dirsekleri yere sert çarpmak"), QStringLiteral("Bilekleri geriye bükmek")},
        QStringLiteral("Omuz dostu hareket açıklığı sunar; evde sehpaya gerek kalmadan uygulanır."),
        QStringLiteral("ex-pushup"), QStringLiteral("Şınav (Ekipmansız)"));

    add(QStringLiteral("ex-deadlift"), QStringLiteral("Conventional Deadlift"), QStringLiteral("Anaerobik"), QStringLiteral("Salon"), QStringLiteral("Bar/Makine"), QStringLiteral("İleri"),
        QStringLiteral("Posterior zincir (hamstring, glute, sırt)"), QStringLiteral("Quadriceps, ön kol, core"), QStringLiteral("Kuvvet"),
        {QStringLiteral("Bar orta ayağın üzerinde, kaval kemiği bara yakın dursun."), QStringLiteral("Sırtı düzleştir, lat kaslarını sık, barın boşluğunu al."), QStringLiteral("Yeri ayaklarla iterek kalçayı öne getir ve dik duruşta kilitle.")},
        {QStringLiteral("Sırtı kamburlaştırarak çekmek"), QStringLiteral("Barı bacaklardan uzaklaştırmak")},
        QStringLiteral("Form bozulduğu anda seti sonlandır; aşırı ağırlık ego yüklemesinden kaçın."),
        QStringLiteral("ex-rdl-db"), QStringLiteral("Dumbbell Romanian Deadlift (Ev)"));

    add(QStringLiteral("ex-rdl-db"), QStringLiteral("Dumbbell Romanian Deadlift (RDL)"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Orta"),
        QStringLiteral("Hamstring, gluteal kaslar"), QStringLiteral("Alt sırt, ön kol"), QStringLiteral("Kalça Menteşesi"),
        {QStringLiteral("Dizleri hafif bükülü kilitle, dambılları uyluk önünde yakın tut."), QStringLiteral("Sırt düz kalarak kalçayı geriye it (hamstring gerginliği hissedilene kadar)."), QStringLiteral("Kalçayı sıkarak başlangıca yüksel.")},
        {QStringLiteral("Dizleri fazla büküp squat'a çevirmek"), QStringLiteral("Omuzları öne düşürmek")},
        QStringLiteral("Bel değil arka bacak (hamstring) gerilimine odaklan."),
        QStringLiteral("ex-glute-bridge"), QStringLiteral("Glute Bridge (Ekipmansız)"));

    add(QStringLiteral("ex-glute-bridge"), QStringLiteral("Glute Bridge / Hip Thrust"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Gluteal kaslar"), QStringLiteral("Hamstring, core"), QStringLiteral("Kalça Kuvveti"),
        {QStringLiteral("Sırtüstü uzan, dizler bükülü ve topuklar kalçaya yakın."), QStringLiteral("Topuklardan iterek kalçayı omuz-diz düz çizgisine kadar kaldır."), QStringLiteral("Tepede 1 saniye kalçayı sık, kontrollü indir.")},
        {QStringLiteral("Beli aşırı geriye bükmek"), QStringLiteral("Parmak uçlarından itmek")},
        QStringLiteral("Zorluk artırmak için tek bacak (Single-Leg) veya ağırlıklı Hip Thrust yap."),
        QStringLiteral("ex-rdl-db"), QStringLiteral("Dumbbell RDL (Dambıl)"));

    add(QStringLiteral("ex-pullup"), QStringLiteral("Barfiks (Pull-up)"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Ekipmansız"), QStringLiteral("İleri"),
        QStringLiteral("Latissimus dorsi, üst sırt"), QStringLiteral("Biceps, ön kol, core"), QStringLiteral("Çekiş / Kuvvet"),
        {QStringLiteral("Barı omuz genişliğinden biraz açık kavra, kürek kemiklerini aşağı çek."), QStringLiteral("Göğsü bara doğru çek, çene bar hizasını geçsin."), QStringLiteral("Kontrollü ve tam uzanışa in.")},
        {QStringLiteral("Vücudu sallayarak ivme almak"), QStringLiteral("Yarım hareket açıklığı")},
        QStringLiteral("Başlangıçta direnç bandı desteği veya negatif iniş çalış."),
        QStringLiteral("ex-lat-pulldown"), QStringLiteral("Lat Pulldown (Salon)"));

    add(QStringLiteral("ex-lat-pulldown"), QStringLiteral("Lat Pulldown"), QStringLiteral("Anaerobik"), QStringLiteral("Salon"), QStringLiteral("Bar/Makine"), QStringLiteral("Başlangıç"),
        QStringLiteral("Latissimus dorsi, üst sırt"), QStringLiteral("Biceps, arka omuz"), QStringLiteral("Çekiş / Hipertrofi"),
        {QStringLiteral("Diz pedini sabitle, barı genişçe kavra."), QStringLiteral("Gövdeyi hafif geriye al, dirsekleri aşağı ve yanlara çekerek barı üst göğse indir."), QStringLiteral("Kontrollü şekilde kolları yukarı uzat.")},
        {QStringLiteral("Barı enseye çekmek (omuz riski)"), QStringLiteral("Aşırı geriye yatmak")},
        QStringLiteral("Barı daima göğüs önüne çek; omuz sağlığını koru."),
        QStringLiteral("ex-band-row"), QStringLiteral("Direnç Bandı Çekiş (Ev)"));

    add(QStringLiteral("ex-band-row"), QStringLiteral("Direnç Bandı / Dumbbell Row"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Direnç Bandı"), QStringLiteral("Başlangıç"),
        QStringLiteral("Orta sırt, rhomboid, latissimus"), QStringLiteral("Biceps, arka omuz"), QStringLiteral("Çekiş / Kuvvet"),
        {QStringLiteral("Bandı ayağına veya kapı aparatına sabitle, sırtını düz tut."), QStringLiteral("Dirsekleri gövdeye yakın geriye çekerek kürek kemiklerini sıkıştır."), QStringLiteral("2 saniyede kontrollü bırak.")},
        {QStringLiteral("Omuzları yukarı kaldırmak"), QStringLiteral("Sırtı yuvarlamak")},
        QStringLiteral("Evde sırt gelişimi ve duruş düzeltme için temel harekettir."),
        QStringLiteral("ex-lat-pulldown"), QStringLiteral("Lat Pulldown (Salon)"));

    add(QStringLiteral("ex-overhead-press"), QStringLiteral("Shoulder Press (Dambıl / Bar)"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Orta"),
        QStringLiteral("Ön ve yan omuz (deltoid)"), QStringLiteral("Triceps, üst göğüs, core"), QStringLiteral("Dikey İtiş"),
        {QStringLiteral("Karın ve kalçayı sıkı tut, ağırlıkları omuz hizasında kavra."), QStringLiteral("Dirsekler hafif önde kalacak şekilde baş üstüne kontrollü it."), QStringLiteral("Beli geriye bükmeden başlangıca indir.")},
        {QStringLiteral("Aşırı bel çukuru oluşturmak"), QStringLiteral("Boynu öne itmek")},
        QStringLiteral("Omuz sıkışması varsa nötr tutuş (avuç içleri birbirine bakar) kullan."),
        QStringLiteral("ex-pike-pushup"), QStringLiteral("Pike Push-up (Ekipmansız)"));

    add(QStringLiteral("ex-pike-pushup"), QStringLiteral("Pike Push-up"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Orta"),
        QStringLiteral("Omuz, triceps"), QStringLiteral("Üst göğüs, core"), QStringLiteral("Dikey İtiş"),
        {QStringLiteral("Eller ve ayaklar yerde ters V (kalça yüksek) pozisyonu al."), QStringLiteral("Başın üstünü ellerin biraz önüne doğru kontrollü indir."), QStringLiteral("Omuzlardan güçlü iterek başlangıca dön.")},
        {QStringLiteral("Dirsekleri aşırı dışa açmak"), QStringLiteral("Kalçayı düşürmek")},
        QStringLiteral("Ekipmansız omuz kuvveti için en etkili harekettir."),
        QStringLiteral("ex-overhead-press"), QStringLiteral("Shoulder Press (Dambıl/Salon)"));

    add(QStringLiteral("ex-lunge"), QStringLiteral("Lunge (İleri / Geri Adım)"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Quadriceps, gluteal kaslar"), QStringLiteral("Hamstring, denge, core"), QStringLiteral("Tek Bacak Kuvvet"),
        {QStringLiteral("Gövde dik, geriye kontrollü bir adım at."), QStringLiteral("Her iki diz ~90° olana kadar in, arka diz yere hafif yaklaşsın."), QStringLiteral("Ön topuktan iterek başlangıca dön.")},
        {QStringLiteral("Ön dizin içe kayması"), QStringLiteral("Gövdeyi aşırı öne eğmek")},
        QStringLiteral("Geriye adım (Reverse Lunge) diz eklemi için daha konforludur."),
        QStringLiteral("ex-bulgarian-split"), QStringLiteral("Bulgarian Split Squat"));

    add(QStringLiteral("ex-bulgarian-split"), QStringLiteral("Bulgarian Split Squat"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Orta"),
        QStringLiteral("Quadriceps, gluteal kaslar"), QStringLiteral("Core, denge"), QStringLiteral("Tek Bacak Kuvvet"),
        {QStringLiteral("Arka ayağın üstünü diz hizasındaki sehpaya/koltuğa yerleştir."), QStringLiteral("Ön bacakla dikey ve hafif öne eğimli şekilde kontrollü in."), QStringLiteral("Ön ayak ortasından iterek yüksel.")},
        {QStringLiteral("Sehpaya çok yakın veya çok uzak durmak"), QStringLiteral("Arka bacakla aşırı yük taşımak")},
        QStringLiteral("Önce ekipmansız dengeyi oturt, sonra dambıl ekle."),
        QStringLiteral("ex-leg-press"), QStringLiteral("Leg Press (Salon)"));

    add(QStringLiteral("ex-biceps-curl"), QStringLiteral("Dumbbell Biceps Curl"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Başlangıç"),
        QStringLiteral("Biceps brachii"), QStringLiteral("Ön kol"), QStringLiteral("İzolasyon"),
        {QStringLiteral("Dirsekleri gövde yanında sabitle."), QStringLiteral("Avuç içleri yukarı bakacak şekilde kontrollü bük."), QStringLiteral("2–3 saniyede yavaşça başlangıca indir.")},
        {QStringLiteral("Beli sallayarak ağırlığı kaldırmak"), QStringLiteral("Dirsekleri öne savurmak")},
        QStringLiteral("Dambıl yoksa direnç bandı ile aynı hareket uygulanabilir."),
        QStringLiteral("ex-band-row"), QStringLiteral("Direnç Bandı Çekiş (Ev)"));

    add(QStringLiteral("ex-triceps-ext"), QStringLiteral("Triceps Extension / Bench Dip"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Başlangıç"),
        QStringLiteral("Triceps"), QStringLiteral("Ön omuz"), QStringLiteral("İzolasyon"),
        {QStringLiteral("Dambılı baş üstünde iki elle kavra, dirsekleri kulaklara yakın tut."), QStringLiteral("Ön kolu baş arkasına kontrollü indir ve tamamen uzat."), QStringLiteral("Kaburgaları dışa açmadan core'u sıkı tut.")},
        {QStringLiteral("Dirseklerin yanlara açılması"), QStringLiteral("Aşırı ağırlıkla dirsek zorlamak")},
        QStringLiteral("Dirsek hassasiyetinde daha hafif ağırlık ve yüksek tekrar seç."),
        QStringLiteral("ex-pushup"), QStringLiteral("Dar Tutuş Şınav (Ev)"));

    add(QStringLiteral("ex-plank"), QStringLiteral("Plank (Ön & Yan)"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Transverse abdominis, rectus abdominis"), QStringLiteral("Omuz, glute, sırt"), QStringLiteral("Core Stabilizasyon"),
        {QStringLiteral("Dirsekleri omuz altına koy, vücudu düz bir çizgide sabitle."), QStringLiteral("Kalça ve karın kaslarını sık, düzenli nefes al."), QStringLiteral("Form bozulmadan 20–60 saniye tut.")},
        {QStringLiteral("Belin çukurlaşması"), QStringLiteral("Nefesi tutmak")},
        QStringLiteral("Belde ağrı hissedersen dizler yerde (Modified Plank) uygula."),
        QStringLiteral("ex-deadbug"), QStringLiteral("Dead Bug (Bel Dostu Core)"));

    add(QStringLiteral("ex-deadbug"), QStringLiteral("Dead Bug & Bird Dog"), QStringLiteral("Anaerobik"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Derin core kasları, bel stabilizatörleri"), QStringLiteral("Kalça, omuz"), QStringLiteral("Core Stabilizasyon"),
        {QStringLiteral("Sırtüstü bel boşluğunu yere bastır, kollar tavana, dizler 90°."), QStringLiteral("Ters kol ve ters bacağı yere yaklaştırırken belin kalkmasına izin verme."), QStringLiteral("Nefes vererek merkeze dön ve taraf değiştir.")},
        {QStringLiteral("Beli yerden kaldırmak"), QStringLiteral("Çok hızlı yapmak")},
        QStringLiteral("Bel dostu en etkili core stabilizasyon egzersizidir."),
        QStringLiteral("ex-plank"), QStringLiteral("Plank"));

    add(QStringLiteral("ex-box-jump"), QStringLiteral("Box Jump / Sprint / Burpee"), QStringLiteral("Anaerobik"), QStringLiteral("İkisi"), QStringLiteral("Ekipmansız"), QStringLiteral("İleri"),
        QStringLiteral("Patlayıcı alt vücut, tüm vücut"), QStringLiteral("Core, kardiyovasküler sistem"), QStringLiteral("Patlayıcı Güç"),
        {QStringLiteral("İyi ısınmadan başlama; kollarla ivme alarak yumuşakça kutuya sıçra."), QStringLiteral("Yumuşak dizlerle in, kutudan adım atarak aşağı in."), QStringLiteral("Kısa setler (3–5 tekrar) ve tam dinlenme uygula.")},
        {QStringLiteral("Yorgunken yüksek kutuya atlamak"), QStringLiteral("Geriye sert atlayarak inmek")},
        QStringLiteral("Aşil tendonu güvenliği için her tekrardan sonra adım atarak in."),
        QStringLiteral("ex-kb-swing"), QStringLiteral("Kettlebell Swing"));

    // --- KARMA / MOBİLİTE / FONKSİYONEL (6 Hareket) ---
    add(QStringLiteral("ex-kb-swing"), QStringLiteral("Kettlebell Swing"), QStringLiteral("Karma"), QStringLiteral("İkisi"), QStringLiteral("Dambıl"), QStringLiteral("Orta"),
        QStringLiteral("Gluteal kaslar, hamstring, kardiyo"), QStringLiteral("Core, üst sırt, kavrama"), QStringLiteral("Güç & Kondisyon"),
        {QStringLiteral("Kalça menteşesiyle ağırlığı bacak arasına sal."), QStringLiteral("Kalçayı patlayıcı şekilde ileri iterek ağırlığı göğüs hizasına savur (kollarla kaldırma)."), QStringLiteral("Ağırlık inerken son anda kalçayı kır.")},
        {QStringLiteral("Squat gibi dizleri fazla bükmek"), QStringLiteral("Ağırlığı omuz gücüyle kaldırmak")},
        QStringLiteral("Anaerobik güç ile aerobik kondisyonu tek harekette birleştirir."),
        QStringLiteral("ex-glute-bridge"), QStringLiteral("Glute Bridge (Başlangıç)"));

    add(QStringLiteral("ex-burpee"), QStringLiteral("Burpee (Tam / Modifiye)"), QStringLiteral("Karma"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Orta"),
        QStringLiteral("Tüm vücut, kalp-akciğer"), QStringLiteral("Göğüs, bacak, core"), QStringLiteral("HIIT / Kondisyon"),
        {QStringLiteral("Çömel, elleri yere koy, ayakları plank'a uzat."), QStringLiteral("İsteğe bağlı şınav çek, ayakları topla ve dikey sıçra."), QStringLiteral("Başlangıç için sıçramadan adım atarak (Step Burpee) uygula.")},
        {QStringLiteral("Plank pozisyonunda beli düşürmek"), QStringLiteral("Nefes ritmini kaybetmek")},
        QStringLiteral("Yüksek yoğunlukludur; nabzı kontrollü aralıklarla yönet."),
        QStringLiteral("ex-jumping-jacks"), QStringLiteral("Jumping Jacks (Başlangıç)"));

    add(QStringLiteral("ex-battle-rope"), QStringLiteral("Battle Rope"), QStringLiteral("Karma"), QStringLiteral("Salon"), QStringLiteral("Kardiyo"), QStringLiteral("Orta"),
        QStringLiteral("Omuz, kol, core, kardiyovasküler sistem"), QStringLiteral("Alt vücut stabilizasyonu"), QStringLiteral("HIIT / Kondisyon"),
        {QStringLiteral("Yarım squat duruşunda halatları kavra."), QStringLiteral("20–30 sn boyunca kesintisiz dalgalar oluştur, 40 sn dinlen."), QStringLiteral("Gövdeyi sabit tut, nefesini akıcı sürdür.")},
        {QStringLiteral("Beli öne yuvarlamak"), QStringLiteral("Sadece bilekten sallamak")},
        QStringLiteral("Düşük alt vücut darbesiyle yüksek metabolik kondisyon sağlar."),
        QStringLiteral("ex-shadow-boxing"), QStringLiteral("Gölge Boksu (Ev)"));

    add(QStringLiteral("ex-mobility-flow"), QStringLiteral("Dinamik Mobilite & Esneme Akışı"), QStringLiteral("Karma"), QStringLiteral("Ev"), QStringLiteral("Ekipmansız"), QStringLiteral("Başlangıç"),
        QStringLiteral("Kalça, torasik omurga, omuz, hamstring"), QStringLiteral("Ayak bileği"), QStringLiteral("Mobilite & Toparlanma"),
        {QStringLiteral("Kedi-İnek (Cat-Cow) ile omurgayı 10 tekrar ısıt."), QStringLiteral("Dünyanın En İyi Esnemesi (World's Greatest Stretch) her taraf 6 tekrar."), QStringLiteral("90/90 kalça geçişi ve omuz çemberleriyle bitir.")},
        {QStringLiteral("Ağrı sınırını zorlayarak esnemek"), QStringLiteral("Nefesi tutmak")},
        QStringLiteral("Dinlenme günlerinde ve antrenman öncesi/sonrası sakatlık riskini azaltır."),
        QStringLiteral("ex-brisk-walk"), QStringLiteral("Hafif Yürüyüş (Aktif Dinlenme)"));
}

void FitLabEngine::seedPrograms()
{
    m_programs.clear();

    m_programs.append(Program{
        QStringLiteral("prog-home-general"),
        QStringLiteral("Evde Genel Fitness (Başlangıç — Dengeli)"),
        QStringLiteral("Genel Fitness"),
        QStringLiteral("Başlangıç"),
        QStringLiteral("Ev"),
        QStringLiteral("Haftada 3 kuvvet + 2 aerobik + 2 toparlanma günüyle temel kondisyon ve kuvvet oluşturur."),
        {
            {QStringLiteral("Pazartesi"), QStringLiteral("Tüm Vücut Kuvvet"), {QStringLiteral("ex-bw-squat"), QStringLiteral("ex-pushup"), QStringLiteral("ex-glute-bridge"), QStringLiteral("ex-plank")}, QStringLiteral("3 set x 10–12 tekrar, set arası 75 sn dinlenme")},
            {QStringLiteral("Salı"), QStringLiteral("Aerobik Kondisyon"), {QStringLiteral("ex-brisk-walk"), QStringLiteral("ex-jumping-jacks")}, QStringLiteral("30 dk Zone 2 tempo")},
            {QStringLiteral("Çarşamba"), QStringLiteral("Dinlenme / Mobilite"), {QStringLiteral("ex-mobility-flow")}, QStringLiteral("15 dk hafif esneme")},
            {QStringLiteral("Perşembe"), QStringLiteral("Tüm Vücut Kuvvet"), {QStringLiteral("ex-lunge"), QStringLiteral("ex-band-row"), QStringLiteral("ex-deadbug")}, QStringLiteral("3 set x 10–12 tekrar")},
            {QStringLiteral("Cuma"), QStringLiteral("Aerobik & Core"), {QStringLiteral("ex-shadow-boxing"), QStringLiteral("ex-mountain-climber")}, QStringLiteral("25 dk orta yoğunluk")}
        }
    });

    m_programs.append(Program{
        QStringLiteral("prog-hypertrophy"),
        QStringLiteral("Kas Geliştirme (Upper / Lower — 4 Gün)"),
        QStringLiteral("Kas Geliştirme"),
        QStringLiteral("Orta"),
        QStringLiteral("Salon"),
        QStringLiteral("Üst ve alt vücut günlerini ayırarak her kas grubunu haftada 2 kez dengeli hipertrofi hacmiyle çalıştırır."),
        {
            {QStringLiteral("Pazartesi"), QStringLiteral("Üst Vücut A"), {QStringLiteral("ex-bench-press"), QStringLiteral("ex-lat-pulldown"), QStringLiteral("ex-overhead-press"), QStringLiteral("ex-biceps-curl")}, QStringLiteral("3–4 set x 8–12 tekrar, RPE 7–8")},
            {QStringLiteral("Salı"), QStringLiteral("Alt Vücut A"), {QStringLiteral("ex-barbell-squat"), QStringLiteral("ex-rdl-db"), QStringLiteral("ex-leg-press"), QStringLiteral("ex-plank")}, QStringLiteral("3–4 set x 8–12 tekrar")},
            {QStringLiteral("Perşembe"), QStringLiteral("Üst Vücut B"), {QStringLiteral("ex-db-floor-press"), QStringLiteral("ex-band-row"), QStringLiteral("ex-triceps-ext"), QStringLiteral("ex-pullup")}, QStringLiteral("3 set x 10–12 tekrar")},
            {QStringLiteral("Cuma"), QStringLiteral("Alt Vücut B & Kardiyo"), {QStringLiteral("ex-bulgarian-split"), QStringLiteral("ex-glute-bridge"), QStringLiteral("ex-cycling")}, QStringLiteral("Kuvvet + 20 dk düşük darbeli kardiyo")}
        }
    });

    m_programs.append(Program{
        QStringLiteral("prog-strength"),
        QStringLiteral("Kuvvet Temelleri (Full Body — 3 Gün)"),
        QStringLiteral("Kuvvet"),
        QStringLiteral("Orta"),
        QStringLiteral("Salon"),
        QStringLiteral("Temel bileşik hareketlerle (Squat, Press, Hinge, Pull) kademeli yüklenme odaklı kuvvet planı."),
        {
            {QStringLiteral("Pazartesi"), QStringLiteral("Kuvvet A"), {QStringLiteral("ex-barbell-squat"), QStringLiteral("ex-bench-press"), QStringLiteral("ex-band-row")}, QStringLiteral("4 set x 5–6 tekrar, set arası 120–180 sn")},
            {QStringLiteral("Çarşamba"), QStringLiteral("Kuvvet B"), {QStringLiteral("ex-deadlift"), QStringLiteral("ex-overhead-press"), QStringLiteral("ex-pullup")}, QStringLiteral("4 set x 5 tekrar, kontrollü teknik")},
            {QStringLiteral("Cuma"), QStringLiteral("Kuvvet C & Core"), {QStringLiteral("ex-goblet-squat"), QStringLiteral("ex-db-floor-press"), QStringLiteral("ex-deadbug")}, QStringLiteral("3 set x 8 tekrar")}
        }
    });

    m_programs.append(Program{
        QStringLiteral("prog-endurance"),
        QStringLiteral("Aerobik Kondisyon & Dayanıklılık (4 Gün)"),
        QStringLiteral("Dayanıklılık"),
        QStringLiteral("Başlangıç"),
        QStringLiteral("Açık Alan"),
        QStringLiteral("Zone 2 aerobik temelini geliştirip haftada 1 interval ve 1 koruyucu kuvvet günüyle dayanıklılığı artırır."),
        {
            {QStringLiteral("Pazartesi"), QStringLiteral("Zone 2 Temel Kardiyo"), {QStringLiteral("ex-running"), QStringLiteral("ex-brisk-walk")}, QStringLiteral("35–45 dk sohbet temposu")},
            {QStringLiteral("Çarşamba"), QStringLiteral("Kuvvet & Sakatlık Önleme"), {QStringLiteral("ex-goblet-squat"), QStringLiteral("ex-lunge"), QStringLiteral("ex-plank")}, QStringLiteral("3 set x 12 tekrar")},
            {QStringLiteral("Cuma"), QStringLiteral("İnterval / Kondisyon"), {QStringLiteral("ex-jump-rope"), QStringLiteral("ex-rowing")}, QStringLiteral("HIIT zamanlayıcı ile 8 tur")},
            {QStringLiteral("Pazar"), QStringLiteral("Uzun Düşük Yoğunluk"), {QStringLiteral("ex-hiking"), QStringLiteral("ex-cycling")}, QStringLiteral("45–60 dk keyifli tempo")}
        }
    });

    m_programs.append(Program{
        QStringLiteral("prog-weight"),
        QStringLiteral("Kilo Yönetimi — Karma Kuvvet & Kardiyo (4 Gün)"),
        QStringLiteral("Kilo Yönetimi"),
        QStringLiteral("Başlangıç"),
        QStringLiteral("İkisi"),
        QStringLiteral("Kas kütlesini koruyan direnç antrenmanlarını sürdürülebilir aerobik harcamayla birleştirir."),
        {
            {QStringLiteral("Pazartesi"), QStringLiteral("Tüm Vücut Direnç"), {QStringLiteral("ex-goblet-squat"), QStringLiteral("ex-pushup"), QStringLiteral("ex-band-row"), QStringLiteral("ex-plank")}, QStringLiteral("3 set x 12 tekrar")},
            {QStringLiteral("Salı"), QStringLiteral("Aerobik Harcama"), {QStringLiteral("ex-treadmill"), QStringLiteral("ex-elliptical")}, QStringLiteral("35 dk orta tempo")},
            {QStringLiteral("Perşembe"), QStringLiteral("Metabolik Devre"), {QStringLiteral("ex-kb-swing"), QStringLiteral("ex-lunge"), QStringLiteral("ex-mountain-climber")}, QStringLiteral("40 sn çalış / 20 sn dinlen")},
            {QStringLiteral("Cumartesi"), QStringLiteral("Aktif Yürüyüş & Mobilite"), {QStringLiteral("ex-brisk-walk"), QStringLiteral("ex-mobility-flow")}, QStringLiteral("45 dk tempolu yürüyüş")}
        }
    });

    m_programs.append(Program{
        QStringLiteral("prog-mobility"),
        QStringLiteral("Mobilite, Duruş & Aktif Toparlanma (3 Gün)"),
        QStringLiteral("Esneklik"),
        QStringLiteral("Başlangıç"),
        QStringLiteral("Ev"),
        QStringLiteral("Masa başı çalışanlar ve yoğun antrenman dönemlerinde eklem açıklığı + core stabilitesi için."),
        {
            {QStringLiteral("Pazartesi"), QStringLiteral("Omurga & Kalça Akışı"), {QStringLiteral("ex-mobility-flow"), QStringLiteral("ex-deadbug")}, QStringLiteral("20 dk kontrollü nefesle")},
            {QStringLiteral("Çarşamba"), QStringLiteral("Duruş & Çekiş"), {QStringLiteral("ex-band-row"), QStringLiteral("ex-glute-bridge"), QStringLiteral("ex-plank")}, QStringLiteral("3 set x 12 tekrar")},
            {QStringLiteral("Cuma"), QStringLiteral("Hafif Kardiyo & Esneme"), {QStringLiteral("ex-brisk-walk"), QStringLiteral("ex-mobility-flow")}, QStringLiteral("30 dk düşük yoğunluk")}
        }
    });
}

void FitLabEngine::seedSupplements()
{
    m_supplements.clear();
    auto add = [&](const QString &id, const QString &name, const QString &cat, const QString &grade,
                   const QString &scope, const QString &bestFor, const QString &mech, const QString &res,
                   const QString &usage, const QString &cautions, const QString &quality, const QString &myths,
                   const QString &sources) {
        m_supplements.append(Supplement{id, name, cat, grade, scope, bestFor, mech, res, usage, cautions, quality, myths, sources});
    };

    add(QStringLiteral("sup-creatine"), QStringLiteral("Kreatin Monohidrat"), QStringLiteral("Performans"), QStringLiteral("A"),
        QStringLiteral("Kısa süreli yüksek yoğunluklu kuvvet, güç ve tekrarlı sprint performansı"), QStringLiteral("Anaerobik"),
        QStringLiteral("Kas içi fosfokreatin depolarını artırarak ATP yenilenmesini hızlandırır."),
        QStringLiteral("Spor beslenmesinde en çok araştırılmış ve tutarlı sonuç veren bileşiktir; kuvvet artışı ve yağsız kütle kazanımını destekler."),
        QStringLiteral("Literatürde yaygın referans: günlük 3–5 g (yükleme fazı zorunlu değildir; zamanlamadan çok günlük tutarlılık önemlidir)."),
        QStringLiteral("Kas içi su tutulumuna bağlı 0.5–1.5 kg artış normaldir. Böbrek hastalığı veya kronik sağlık sorunu olanlar hekimle değerlendirmelidir."),
        QStringLiteral("Ekstra katkı içermeyen saf Kreatin Monohidrat ve bağımsız laboratuvar (Creapure / NSF / Informed-Sport) sertifikası arayın."),
        QStringLiteral("Mit: 'Kreatin steroiddir veya böbreği bozar.' Gerçek: Doğal bir amino asit türevidir; sağlıklı bireylerde uzun süreli çalışmalarda güvenli bulunmuştur."),
        QStringLiteral("ISSN Position Stand (2017/2021), NIH ODS, Cochrane"));

    add(QStringLiteral("sup-whey"), QStringLiteral("Whey Protein (Peynir Altı Suyu)"), QStringLiteral("Protein"), QStringLiteral("A"),
        QStringLiteral("Günlük protein hedefini pratik şekilde tamamlama ve kas protein sentezi"), QStringLiteral("Genel"),
        QStringLiteral("Yüksek lösin içeriği ve hızlı sindirimiyle antrenman sonrası kas onarımını destekler."),
        QStringLiteral("Yeterli toplam günlük protein (1.4–2.0 g/kg) alındığında kas kütlesi ve toparlanmayı destekler; tam gıdanın alternatifi değil pratik tamamlayıcısıdır."),
        QStringLiteral("Yiyeceklerle protein hedefi karşılanamıyorsa öğün tamamlayıcısı olarak kullanılır."),
        QStringLiteral("Laktoz intoleransı olanlarda konsantre whey şişkinlik yapabilir (izole whey veya bitkisel alternatif düşünülebilir)."),
        QStringLiteral("Ağır metal ve protein içeriği bağımsız testlerden geçmiş, şeker/dolgu oranı düşük ürünleri tercih edin."),
        QStringLiteral("Mit: 'Antrenmandan hemen 30 dk içinde içilmezse kas erir.' Gerçek: Günlük toplam protein alımı dar zaman penceresinden çok daha önemlidir."),
        QStringLiteral("ISSN Protein Position Stand, ACSM"));

    add(QStringLiteral("sup-plant-protein"), QStringLiteral("Bitkisel Protein (Bezelye + Pirinç Karışımı)"), QStringLiteral("Protein"), QStringLiteral("A"),
        QStringLiteral("Vegan/laktozsuz beslenmede günlük protein hedefini tamamlama"), QStringLiteral("Genel"),
        QStringLiteral("Bezelye ve pirinç proteini birleştirildiğinde tam esansiyel amino asit profili sağlar."),
        QStringLiteral("Toplam protein ve lösin eşitlendiğinde direnç antrenmanında whey ile benzer kas adaptasyonu sağladığı gösterilmiştir."),
        QStringLiteral("Günlük protein açığını kapatmak için öğünlere veya smoothie'lere eklenebilir."),
        QStringLiteral("Bazı kişilerde baklagil kaynaklı hafif sindirim gazı yapabilir."),
        QStringLiteral("Bitkisel kaynaklarda ağır metal test sertifikalarına (3. parti analiz) özellikle dikkat edin."),
        QStringLiteral("Mit: 'Bitkisel proteinle kas yapılmaz.' Gerçek: Yeterli toplam gramaj ve karışım profiliyle etkilidir."),
        QStringLiteral("ISSN, PubMed sistematik derlemeler"));

    add(QStringLiteral("sup-caffeine"), QStringLiteral("Kafein"), QStringLiteral("Performans"), QStringLiteral("A"),
        QStringLiteral("Aerobik dayanıklılık, odaklanma ve algılanan yorgunluğun azalması"), QStringLiteral("Aerobik"),
        QStringLiteral("Beyindeki adenozin reseptörlerini bloke ederek uyanıklık artırır ve efor algısını düşürür."),
        QStringLiteral("Hem dayanıklılık koşusu/bisiklet hem de kuvvet/sprint performansında tutarlı fayda gösteren A sınıfı ergojenik yardımcıdır."),
        QStringLiteral("Araştırmalarda antrenmandan 30–60 dk önce 3–6 mg/kg aralığı incelenir; uyku kalitesi için yatmadan 6–8 saat önce kesilmelidir."),
        QStringLiteral("Çarpıntı, anksiyete, tansiyon yükselmesi ve uykusuzluk yapabilir. Yüksek doz pre-workout karışımlarından kaçının."),
        QStringLiteral("Etiketteki toplam kafein miktarını (kahve + çay + takviye toplamı) mutlaka hesaplayın."),
        QStringLiteral("Mit: 'Ne kadar çok kafein o kadar yüksek performans.' Gerçek: 6 mg/kg üstü performansı artırmaz, yan etkileri ciddi biçimde artırır."),
        QStringLiteral("ISSN Caffeine Position Stand (2021), ACSM"));

    add(QStringLiteral("sup-electrolytes"), QStringLiteral("Elektrolitler (Sodyum, Potasyum, Magnezyum)"), QStringLiteral("Elektrolitler"), QStringLiteral("A"),
        QStringLiteral("60+ dk yoğun terlemeli aerobik egzersizde sıvı-mineral dengesi"), QStringLiteral("Aerobik"),
        QStringLiteral("Terle kaybedilen sodyum ve mineralleri yerine koyarak sinir-kas iletimini ve hidrasyonu korur."),
        QStringLiteral("Sıcak havada uzun koşu, bisiklet ve yoğun terlemede performans düşüşünü ve kramp/hiponatremi riskini azaltır."),
        QStringLiteral("Kısa (<45 dk) salon antrenmanlarında normal su ve beslenme çoğu zaman yeterlidir."),
        QStringLiteral("Hipertansiyon veya böbrek hastalığı olanlar yüksek sodyum/potasyum takviyelerini hekimle değerlendirmelidir."),
        QStringLiteral("Aşırı şeker içeren ticari spor içecekleri yerine şeffaf mineral gramajlı ürünleri inceleyin."),
        QStringLiteral("Mit: 'Her antrenmanda mutlaka izotonik içecek şarttır.' Gerçek: Esas olarak uzun ve yoğun terlemeli seanslarda gereklidir."),
        QStringLiteral("ACSM Fluid Replacement Guidelines, WHO"));

    add(QStringLiteral("sup-beta-alanine"), QStringLiteral("Beta-Alanin"), QStringLiteral("Amino Asitler"), QStringLiteral("B"),
        QStringLiteral("1–4 dakika süren yüksek yoğunluklu eforlar (kürek, HIIT, 400–800m)"), QStringLiteral("Anaerobik"),
        QStringLiteral("Kas içi karnozin düzeyini artırarak yüksek yoğunlukta oluşan asit birikimini tamponlar."),
        QStringLiteral("1–4 dakikalık yoğun eforlarda orta düzeyde anlamlı fayda sağlar; çok kısa (<30 sn) tek tekrarlı kaldırışlarda etkisi sınırlıdır."),
        QStringLiteral("Etki için günlük düzenli alım (4–6 hafta birikim) gerekir; tek seferlik akut etki göstermez."),
        QStringLiteral("Zararsız fakat yaygın geçici cilt karıncalanması (parestezi) yapar; bölünmüş dozlarla azalır."),
        QStringLiteral("Üçüncü parti testli, yapay boyasız saf toz/kapsül tercih edin."),
        QStringLiteral("Mit: 'Karıncalanma ne kadar fazlaysa antrenman o kadar verimlidir.' Gerçek: Karıncalanma yalnızca duyusal bir yan etkidir, güç artışı göstergesi değildir."),
        QStringLiteral("ISSN Beta-Alanine Position Stand"));

    add(QStringLiteral("sup-citrulline"), QStringLiteral("L-Sitrülin / Sitrülin Malat"), QStringLiteral("Performans"), QStringLiteral("B"),
        QStringLiteral("Kan akışı, yüksek tekrarlı direnç setleri ve kas yorgunluğunu hafifletme"), QStringLiteral("Anaerobik"),
        QStringLiteral("Nitrik oksit (NO) üretimini destekleyerek damar genişlemesini (vazodilatasyon) artırır."),
        QStringLiteral("Bazı çalışmalarda yüksek tekrarlı kuvvet setlerinde hafif tekrar artışı ve kas ağrısında azalma gözlenmiştir; sonuçlar orta düzeyde tutarlıdır."),
        QStringLiteral("Araştırmalarda antrenmandan ~45–60 dk önce kullanımı incelenir."),
        QStringLiteral("Tansiyon ilacı veya nitrat kullananlar hekim onayı olmadan kullanmamalıdır."),
        QStringLiteral("Etikette saf L-Sitrülin miktarının (malat oranıyla birlikte) açık yazılmasına dikkat edin."),
        QStringLiteral("Mit: 'L-Arjinin daha etkilidir.' Gerçek: L-Sitrülin karaciğerde parçalanmadan emildiği için plazma arjinin düzeyini daha iyi yükseltir."),
        QStringLiteral("PubMed meta-analizleri, ISSN"));

    add(QStringLiteral("sup-omega3"), QStringLiteral("Omega-3 (EPA / DHA)"), QStringLiteral("Yağ Asitleri"), QStringLiteral("B"),
        QStringLiteral("Kardiyovasküler sağlık, inflamasyon dengesi ve genel toparlanma"), QStringLiteral("Genel"),
        QStringLiteral("Hücre zarı yapısına katılarak düşük düzeyli inflamasyonu düzenler ve kalp sağlığını destekler."),
        QStringLiteral("Haftada 2 kez yağlı balık tüketmeyen bireylerde genel sağlık ve egzersiz sonrası toparlanma için orta-güçlü destek sunar."),
        QStringLiteral("Yağ içeren bir öğünle birlikte alınması emilimi artırır."),
        QStringLiteral("Kan sulandırıcı ilaç kullananlar yüksek doz Omega-3 öncesi hekime danışmalıdır."),
        QStringLiteral("IFOS sertifikası, oksidasyon (TOTOX) değeri ve toplam balık yağı yerine net EPA+DHA miktarını kontrol edin."),
        QStringLiteral("Mit: '1000 mg balık yağı = 1000 mg Omega-3.' Gerçek: Önemli olan etiketteki net EPA + DHA toplamıdır."),
        QStringLiteral("NIH ODS Omega-3 Fact Sheet, Cochrane"));

    add(QStringLiteral("sup-vitd"), QStringLiteral("D Vitamini (D3)"), QStringLiteral("Vitaminler"), QStringLiteral("A"),
        QStringLiteral("Eksiklik durumunda kemik sağlığı, bağışıklık ve kas fonksiyonu"), QStringLiteral("Genel"),
        QStringLiteral("Kalsiyum emilimini, kemik mineralizasyonunu ve bağışıklık hücresi fonksiyonlarını düzenler."),
        QStringLiteral("Kan tahlilinde eksiklik (<20–30 ng/mL) varsa takviye güçlü biçimde faydalıdır; düzeyi zaten normal olanlarda ekstra performans artışı göstermez."),
        QStringLiteral("Kan testi (25-OH Vitamin D) sonucuna göre hekim rehberliğinde, yağlı öğünle alınmalıdır."),
        QStringLiteral("Yağda çözünen vitamin olduğu için kontrolsüz yüksek dozlarda toksisite (hiperkalsemi) riski vardır."),
        QStringLiteral("Güvenilir eczane veya bağımsız testli D3 formlarını tercih edin."),
        QStringLiteral("Mit: 'Herkes her gün yüksek doz D vitamini almalıdır.' Gerçek: Doz mutlaka kan tahliline göre belirlenmelidir."),
        QStringLiteral("NIH ODS Vitamin D, WHO"));

    add(QStringLiteral("sup-magnesium"), QStringLiteral("Magnezyum (Glisinat / Sitrat / Malat)"), QStringLiteral("Mineraller"), QStringLiteral("B"),
        QStringLiteral("Eksiklik durumunda kas gevşemesi, uyku kalitesi ve enerji metabolizması"), QStringLiteral("Genel"),
        QStringLiteral("300'den fazla enzimatik reaksiyonda ve sinir-kas iletiminde görev alır."),
        QStringLiteral("Diyetle alımı yetersiz olan sporcularda uyku ve kas fonksiyonunu destekler; eksikliği olmayanlarda ergojenik etkisi sınırlıdır."),
        QStringLiteral("Form farkı önemlidir: Magnezyum oksit emilimi düşüktür; glisinat (uyku), sitrat/malat daha iyi emilir."),
        QStringLiteral("Yüksek dozda (özellikle sitrat/oksit) ishal yapabilir; böbrek yetmezliğinde hekim kontrolü şarttır."),
        QStringLiteral("Etikette bileşik ağırlığı değil, net 'elementel magnezyum' miktarına bakın."),
        QStringLiteral("Mit: 'Magnezyum her kas krampını anında çözer.' Gerçek: Egzersiz kramplarının ana nedeni çoğunlukla nöromüsküler yorgunluktur."),
        QStringLiteral("NIH ODS Magnesium, Cochrane"));

    add(QStringLiteral("sup-b12"), QStringLiteral("B12 Vitamini"), QStringLiteral("Vitaminler"), QStringLiteral("A"),
        QStringLiteral("Eksiklikte (özellikle vegan/vejetaryenlerde) sinir sistemi ve kan yapımı"), QStringLiteral("Genel"),
        QStringLiteral("Kırmızı kan hücresi üretimi ve sinir kılıfı (miyelin) sağlığı için zorunludur."),
        QStringLiteral("Eksiklik giderildiğinde yorgunluk ve dayanıklılık belirgin düzelir; düzeyi normal kişilerde ekstra enerji artışı yapmaz."),
        QStringLiteral("Kan tahliliyle takip edilmesi ve eksiklikte hekim önerisiyle kullanılması uygundur."),
        QStringLiteral("Suda çözünür ve genelde güvenlidir; ancak gereksiz mega dozlardan kaçının."),
        QStringLiteral("Metilkobalamin veya siyanokobalamin formları yaygın ve stabildir."),
        QStringLiteral("Mit: 'B12 iğnesi/hapı herkese anında enerji verir.' Gerçek: Yalnızca eksikliği olanlarda enerji düzeyini normale döndürür."),
        QStringLiteral("NIH ODS Vitamin B12"));

    add(QStringLiteral("sup-iron"), QStringLiteral("Demir"), QStringLiteral("Mineraller"), QStringLiteral("A"),
        QStringLiteral("Yalnızca kan tahliliyle doğrulanmış demir/ferritin eksikliğinde aerobik performans"), QStringLiteral("Aerobik"),
        QStringLiteral("Hemoglobin içinde oksijen taşınmasını sağlar; eksikliğinde VO2 Max ve dayanıklılık ciddi düşer."),
        QStringLiteral("Eksikliği olan dayanıklılık sporcularında performans artışı güçlüdür; eksikliği OLMAYANLARDA kesinlikle alınmamalıdır."),
        QStringLiteral("Asla rastgele kullanılmamalı; ferritin ve hemogram testi sonrası hekim gözetiminde alınmalıdır."),
        QStringLiteral("Fazla demir vücutta birikerek organ toksisitesine ve ciddi mide rahatsızlığına yol açabilir."),
        QStringLiteral("C vitamini emilimi artırır; çay/kahve ve kalsiyum emilimi azaltır."),
        QStringLiteral("Mit: 'Yorgun hissediyorsam demir alayım.' Gerçek: Test yapmadan demir kullanmak zararlı olabilir."),
        QStringLiteral("WHO, NIH ODS Iron, ACSM"));

    add(QStringLiteral("sup-zinc"), QStringLiteral("Çinko"), QStringLiteral("Mineraller"), QStringLiteral("B"),
        QStringLiteral("Eksiklikte bağışıklık fonksiyonu ve hücresel onarım"), QStringLiteral("Genel"),
        QStringLiteral("Bağışıklık hücreleri, protein sentezi ve hormon metabolizmasında kofaktördür."),
        QStringLiteral("Eksiklik durumunda bağışıklık desteği sağlar; normal düzeylerde ekstra testosteron veya kas artışı kanıtlanmamıştır."),
        QStringLiteral("Yüksek doz uzun süreli kullanım bakır eksikliğine yol açabilir."),
        QStringLiteral("Aç karnına bulantı yapabilir; uzun süre yüksek doz alımından kaçının."),
        QStringLiteral("Pikolinat, glisinat veya glukonat formları daha iyi tolere edilir."),
        QStringLiteral("Mit: 'Çinko sağlıklı erkeklerde testosteronu doğal sınırın üzerine çıkarır.' Gerçek: Yalnızca çinko eksikliği varsa normal seviyeye dönüşü destekler."),
        QStringLiteral("NIH ODS Zinc"));

    add(QStringLiteral("sup-vitc"), QStringLiteral("C Vitamini"), QStringLiteral("Vitaminler"), QStringLiteral("B"),
        QStringLiteral("Kolajen sentezi, demir emilimi ve ağır dayanıklılık dönemlerinde bağışıklık"), QStringLiteral("Genel"),
        QStringLiteral("Antioksidan savunma ve bağ dokusu (kolajen) sentezinde temel rol oynar."),
        QStringLiteral("Taze meyve-sebzeyle kolayca karşılanır; çok yüksek doz antioksidan takviyelerin antrenman sonrası adaptasyon sinyallerini hafifçe köreltebileceği tartışılmaktadır."),
        QStringLiteral("Öncelikli kaynak daima renkli sebze ve meyvelerdir."),
        QStringLiteral("Aşırı dozlarda (>2000 mg/gün) mide rahatsızlığı ve yatkın kişilerde böbrek taşı riski artabilir."),
        QStringLiteral("Basit askorbik asit yeterlidir; pahalı özel formların ek faydası sınırlıdır."),
        QStringLiteral("Mit: 'Antrenman öncesi 2000 mg C vitamini kas gelişimini hızlandırır.' Gerçek: Aşırı antioksidan yükü hipertrofi/dayanıklılık adaptasyonunu zayıflatabilir."),
        QStringLiteral("NIH ODS Vitamin C, Cochrane"));

    add(QStringLiteral("sup-bcaa"), QStringLiteral("BCAA (Dallı Zincirli Amino Asitler)"), QStringLiteral("Amino Asitler"), QStringLiteral("C"),
        QStringLiteral("Yeterli günlük protein alan bireylerde ek kas geliştirme iddiası"), QStringLiteral("Anaerobik"),
        QStringLiteral("Lösin, izolösin ve valin içerir; ancak tam kas protein sentezi için tüm 9 esansiyel amino asit (EAA) gerekir."),
        QStringLiteral("Günlük protein alımı yeterliyse (et, yumurta, süt, whey, baklagil) ek BCAA kullanımının anlamlı ekstra kas artışı sağladığına dair kanıt sınırlı/zayıftır."),
        QStringLiteral("Çoğu sporcu için tam protein kaynakları (veya gerekirse EAA) çok daha etkilidir."),
        QStringLiteral("Genelde güvenli olmakla birlikte bütçe açısından düşük verimlidir."),
        QStringLiteral("Yüksek yapay tatlandırıcı/boya içeren karışımlara dikkat edin."),
        QStringLiteral("Mit: 'Antrenman sırasında BCAA içmeden kaslar erir.' Gerçek: Yeterli günlük protein alımı kas yıkımını zaten önler."),
        QStringLiteral("ISSN Position Stand, PubMed derlemeleri"));
}

void FitLabEngine::seedScienceAndGlossary()
{
    m_scienceArticles = {
        QVariantMap{
            {QStringLiteral("title"), QStringLiteral("Aerobik ve Anaerobik Enerji Sistemleri Birlikte Çalışır")},
            {QStringLiteral("source"), QStringLiteral("ACSM / Egzersiz Fizyolojisi")},
            {QStringLiteral("body"), QStringLiteral("Vücut tek bir anahtarla aerobikten anaerobiğe geçmez. ATP-PCr (0–10 sn patlayıcı güç), anaerobik glikoliz (15–120 sn yoğun efor) ve aerobik oksidatif sistem (uzun süreli efor) daima eşzamanlı çalışır; değişen şey yalnızca baskın katkı oranıdır.")}
        },
        QVariantMap{
            {QStringLiteral("title"), QStringLiteral("Progresif Aşırı Yüklenme (Progressive Overload)")},
            {QStringLiteral("source"), QStringLiteral("NSCA / ACSM")},
            {QStringLiteral("body"), QStringLiteral("Gelişim için kaslara ve kalp-akciğer sistemine zamanla kontrollü olarak daha fazla uyaran gerekir. Bu yalnızca ağırlık artırmak değildir: aynı ağırlıkla +1 tekrar, daha temiz form, daha kontrollü tempo veya ekstra 1 set de kademeli ilerlemedir.")}
        },
        QVariantMap{
            {QStringLiteral("title"), QStringLiteral("Toparlanma ve Uyku: Gelişim Dinlenirken Olur")},
            {QStringLiteral("source"), QStringLiteral("WHO / Spor Bilimi Derlemeleri")},
            {QStringLiteral("body"), QStringLiteral("Antrenman uyaranı verir; kas onarımı ve sinir sistemi adaptasyonu uyku ve dinlenme günlerinde gerçekleşir. 7–9 saat kaliteli uyku, yeterli protein/hidrasyon ve haftada en az 1–2 dinlenme günü sakatlık riskini dramatik biçimde azaltır.")}
        },
        QVariantMap{
            {QStringLiteral("title"), QStringLiteral("Beslenme ve Hidrasyon Önceliği (Takviyeden Önce Temel)")},
            {QStringLiteral("source"), QStringLiteral("ISSN / WHO")},
            {QStringLiteral("body"), QStringLiteral("Hiçbir takviye yetersiz uykunun, düzensiz antrenmanın veya dengesiz beslenmenin yerini tutamaz. Önce yeterli toplam kalori/protein, renkli sebze-meyve ve gün içi su tüketimi oturtulmalı; takviyeler yalnızca kanıtlı ve ihtiyaç duyulan alanlarda destek olarak düşünülmelidir.")}
        },
        QVariantMap{
            {QStringLiteral("title"), QStringLiteral("Isınma, Soğuma ve Sakatlık Önleme")},
            {QStringLiteral("source"), QStringLiteral("ACSM")},
            {QStringLiteral("body"), QStringLiteral("Antrenman öncesi 5–8 dk hafif kardiyo + dinamik mobilite eklem sıvısını ve kas ısısını artırır. Keskin eklem ağrısı ile normal kas yanmasını ayırt edin: keskin, batıcı veya tek taraflı eklem ağrısında hareketi durdurun.")}
        }
    };

    m_glossaryTerms = {
        QVariantMap{{QStringLiteral("term"), QStringLiteral("RPE (Algılanan Efor Ölçeği)")}, {QStringLiteral("def"), QStringLiteral("1–10 arası zorluk puanı. RPE 8 = set bittiğinde teknik bozulmadan yaklaşık 2 tekrar daha yapabilecek güç kalması.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("RIR (Yedekte Kalan Tekrar)")}, {QStringLiteral("def"), QStringLiteral("Reps in Reserve. Seti tükenişe kaç tekrar kala bıraktığını gösterir (RIR 2 ≈ RPE 8).")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("Hipertrofi")}, {QStringLiteral("def"), QStringLiteral("Direnç antrenmanı, yeterli protein ve toparlanma sonucu kas liflerinin enine kesitinin büyümesi.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("Zone 2 Kardiyo")}, {QStringLiteral("def"), QStringLiteral("Maksimum nabzın ~%60–70'inde, kısa cümlelerle konuşulabilen sürdürülebilir aerobik temel bölgesi.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("HIIT (Yüksek Yoğunluklu İnterval)")}, {QStringLiteral("def"), QStringLiteral("Kısa yüksek efor (örn. 30–40 sn) ve kısa dinlenme (20–30 sn) döngülerinden oluşan yoğun kondisyon yöntemi.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("LISS")}, {QStringLiteral("def"), QStringLiteral("Low-Intensity Steady State — uzun süreli, düşük yoğunluklu sabit tempolu yürüyüş veya bisiklet.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("VO2 Max")}, {QStringLiteral("def"), QStringLiteral("Maksimal efor sırasında vücudun kullanabildiği en yüksek oksijen miktarı; aerobik kapasitenin temel ölçütü.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("1RM (Tek Tekrar Maksimum)")}, {QStringLiteral("def"), QStringLiteral("Doğru formla yalnızca 1 kez kaldırılabilen maksimum ağırlık.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("DOMS")}, {QStringLiteral("def"), QStringLiteral("Antrenmandan 24–48 saat sonra hissedilen gecikmiş kas ağrısı; yeni hareketlerde normaldir, tek başına gelişim şartı değildir.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("Deload (Yük Azaltma Haftası)")}, {QStringLiteral("def"), QStringLiteral("Her 4–8 haftada bir hacim veya ağırlığı %30–40 azaltarak sinir sistemi ve eklemlere tam toparlanma fırsatı tanıma.")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("Bileşik Hareket (Compound)")}, {QStringLiteral("def"), QStringLiteral("Birden fazla eklem ve büyük kas grubunu aynı anda çalıştıran temel hareketler (Squat, Deadlift, Push-up, Row).")}},
        QVariantMap{{QStringLiteral("term"), QStringLiteral("İzolasyon Hareketi")}, {QStringLiteral("def"), QStringLiteral("Tek bir eklem ve hedef kas grubuna odaklanan tamamlayıcı hareketler (Biceps Curl, Triceps Extension).")}}
    };
}

void FitLabEngine::loadState()
{
    QFile f(m_dataFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    m_goal = root.value(QStringLiteral("goal")).toString(m_goal);
    m_environment = root.value(QStringLiteral("environment")).toString(m_environment);
    m_level = root.value(QStringLiteral("level")).toString(m_level);
    m_equipment = root.value(QStringLiteral("equipment")).toString(m_equipment);
    m_weeklyDays = qBound(2, root.value(QStringLiteral("weeklyDays")).toInt(3), 6);
    m_sessionMinutes = qBound(15, root.value(QStringLiteral("sessionMinutes")).toInt(45), 120);
    m_activeProgramId = root.value(QStringLiteral("activeProgramId")).toString(m_activeProgramId);
    m_desktopNotificationsEnabled = root.value(QStringLiteral("desktopNotificationsEnabled")).toBool(true);

    m_favoriteIds.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("favorites")).toArray()) {
        m_favoriteIds.insert(v.toString());
    }

    m_logs.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("logs")).toArray()) {
        const QJsonObject o = v.toObject();
        WorkoutLog l;
        l.id = o.value(QStringLiteral("id")).toString();
        l.timestampMs = static_cast<qint64>(o.value(QStringLiteral("timestampMs")).toDouble());
        l.kind = o.value(QStringLiteral("kind")).toString(QStringLiteral("strength"));
        l.title = o.value(QStringLiteral("title")).toString();
        l.sets = o.value(QStringLiteral("sets")).toInt(0);
        l.reps = o.value(QStringLiteral("reps")).toInt(0);
        l.weightKg = o.value(QStringLiteral("weightKg")).toDouble(0.0);
        l.durationMin = o.value(QStringLiteral("durationMin")).toInt(0);
        l.distanceKm = o.value(QStringLiteral("distanceKm")).toDouble(0.0);
        l.rpe = o.value(QStringLiteral("rpe")).toInt(7);
        l.recoveryScore = o.value(QStringLiteral("recoveryScore")).toInt(4);
        l.notes = o.value(QStringLiteral("notes")).toString();
        if (!l.id.isEmpty()) m_logs.append(l);
    }

    m_bodyMeasurements.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("bodyMeasurements")).toArray()) {
        const QJsonObject o = v.toObject();
        BodyMeasurement bm;
        bm.id = o.value(QStringLiteral("id")).toString();
        bm.dateText = o.value(QStringLiteral("dateText")).toString();
        bm.weightKg = o.value(QStringLiteral("weightKg")).toDouble(0.0);
        bm.heightCm = o.value(QStringLiteral("heightCm")).toDouble(0.0);
        bm.bmi = o.value(QStringLiteral("bmi")).toDouble(0.0);
        bm.bodyFatPct = o.value(QStringLiteral("bodyFatPct")).toDouble(0.0);
        bm.muscleMassPct = o.value(QStringLiteral("muscleMassPct")).toDouble(0.0);
        bm.muscleMassKg = o.value(QStringLiteral("muscleMassKg")).toDouble(0.0);
        bm.bodyWaterPct = o.value(QStringLiteral("bodyWaterPct")).toDouble(0.0);
        bm.boneMassKg = o.value(QStringLiteral("boneMassKg")).toDouble(0.0);
        bm.visceralFat = o.value(QStringLiteral("visceralFat")).toDouble(0.0);
        bm.bmrKcal = o.value(QStringLiteral("bmrKcal")).toInt(0);
        bm.metabolicAge = o.value(QStringLiteral("metabolicAge")).toInt(0);
        bm.notes = o.value(QStringLiteral("notes")).toString();
        bm.attachmentPath = o.value(QStringLiteral("attachmentPath")).toString();
        if (!bm.id.isEmpty()) m_bodyMeasurements.append(bm);
    }

    m_customPrograms.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("customPrograms")).toArray()) {
        const QJsonObject o = v.toObject();
        Program p;
        p.id = o.value(QStringLiteral("id")).toString();
        p.title = o.value(QStringLiteral("title")).toString();
        p.goal = o.value(QStringLiteral("goal")).toString();
        p.level = o.value(QStringLiteral("level")).toString();
        p.defaultEnv = o.value(QStringLiteral("defaultEnv")).toString();
        p.summary = o.value(QStringLiteral("summary")).toString();
        for (const QJsonValue &dv : o.value(QStringLiteral("days")).toArray()) {
            const QJsonObject doObj = dv.toObject();
            ProgramDay d;
            d.dayName = doObj.value(QStringLiteral("dayName")).toString();
            d.focus = doObj.value(QStringLiteral("focus")).toString();
            d.note = doObj.value(QStringLiteral("note")).toString();
            for (const QJsonValue &ev : doObj.value(QStringLiteral("exerciseIds")).toArray()) {
                d.exerciseIds.append(ev.toString());
            }
            p.days.append(d);
        }
        if (!p.id.isEmpty() && !p.days.isEmpty()) m_customPrograms.append(p);
    }
}

void FitLabEngine::saveState() const
{
    QJsonObject root;
    root.insert(QStringLiteral("goal"), m_goal);
    root.insert(QStringLiteral("environment"), m_environment);
    root.insert(QStringLiteral("level"), m_level);
    root.insert(QStringLiteral("equipment"), m_equipment);
    root.insert(QStringLiteral("weeklyDays"), m_weeklyDays);
    root.insert(QStringLiteral("sessionMinutes"), m_sessionMinutes);
    root.insert(QStringLiteral("activeProgramId"), m_activeProgramId);
    root.insert(QStringLiteral("desktopNotificationsEnabled"), m_desktopNotificationsEnabled);

    QJsonArray favArr;
    for (const QString &id : m_favoriteIds) favArr.append(id);
    root.insert(QStringLiteral("favorites"), favArr);

    QJsonArray logsArr;
    for (const WorkoutLog &l : m_logs) {
        logsArr.append(QJsonObject{
            {QStringLiteral("id"), l.id},
            {QStringLiteral("timestampMs"), static_cast<double>(l.timestampMs)},
            {QStringLiteral("kind"), l.kind},
            {QStringLiteral("title"), l.title},
            {QStringLiteral("sets"), l.sets},
            {QStringLiteral("reps"), l.reps},
            {QStringLiteral("weightKg"), l.weightKg},
            {QStringLiteral("durationMin"), l.durationMin},
            {QStringLiteral("distanceKm"), l.distanceKm},
            {QStringLiteral("rpe"), l.rpe},
            {QStringLiteral("recoveryScore"), l.recoveryScore},
            {QStringLiteral("notes"), l.notes}
        });
    }
    root.insert(QStringLiteral("logs"), logsArr);

    QJsonArray bodyArr;
    for (const BodyMeasurement &bm : m_bodyMeasurements) {
        bodyArr.append(QJsonObject{
            {QStringLiteral("id"), bm.id},
            {QStringLiteral("dateText"), bm.dateText},
            {QStringLiteral("weightKg"), bm.weightKg},
            {QStringLiteral("heightCm"), bm.heightCm},
            {QStringLiteral("bmi"), bm.bmi},
            {QStringLiteral("bodyFatPct"), bm.bodyFatPct},
            {QStringLiteral("muscleMassPct"), bm.muscleMassPct},
            {QStringLiteral("muscleMassKg"), bm.muscleMassKg},
            {QStringLiteral("bodyWaterPct"), bm.bodyWaterPct},
            {QStringLiteral("boneMassKg"), bm.boneMassKg},
            {QStringLiteral("visceralFat"), bm.visceralFat},
            {QStringLiteral("bmrKcal"), bm.bmrKcal},
            {QStringLiteral("metabolicAge"), bm.metabolicAge},
            {QStringLiteral("notes"), bm.notes},
            {QStringLiteral("attachmentPath"), bm.attachmentPath}
        });
    }
    root.insert(QStringLiteral("bodyMeasurements"), bodyArr);

    QJsonArray customProgArr;
    for (const Program &p : m_customPrograms) {
        QJsonArray daysArr;
        for (const ProgramDay &d : p.days) {
            QJsonArray exArr;
            for (const QString &eid : d.exerciseIds) exArr.append(eid);
            daysArr.append(QJsonObject{
                {QStringLiteral("dayName"), d.dayName},
                {QStringLiteral("focus"), d.focus},
                {QStringLiteral("note"), d.note},
                {QStringLiteral("exerciseIds"), exArr}
            });
        }
        customProgArr.append(QJsonObject{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("title"), p.title},
            {QStringLiteral("goal"), p.goal},
            {QStringLiteral("level"), p.level},
            {QStringLiteral("defaultEnv"), p.defaultEnv},
            {QStringLiteral("summary"), p.summary},
            {QStringLiteral("days"), daysArr}
        });
    }
    root.insert(QStringLiteral("customPrograms"), customProgArr);

    QFile f(m_dataFilePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

void FitLabEngine::setStatus(const QString &msg)
{
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    emit statusChanged();
}

void FitLabEngine::dispatchNotification(const QString &title, const QString &body) const
{
    if (!m_desktopNotificationsEnabled) return;
    const QString bin = QStandardPaths::findExecutable(QStringLiteral("notify-send"));
    if (bin.isEmpty()) return;
    QProcess::startDetached(bin, {
        QStringLiteral("-a"), QStringLiteral("Zethropol FitLab"),
        QStringLiteral("-i"), QStringLiteral("zethropol-fit-lab"),
        QStringLiteral("-u"), QStringLiteral("normal"),
        title,
        body
    });
}

void FitLabEngine::setDesktopNotificationsEnabled(bool enabled)
{
    if (m_desktopNotificationsEnabled == enabled) return;
    m_desktopNotificationsEnabled = enabled;
    saveState();
    emit settingsChanged();
}

void FitLabEngine::setEnergyFilter(const QString &v) { if (m_energyFilter != v) { m_energyFilter = v; emit exerciseFilterChanged(); } }
void FitLabEngine::setEnvFilter(const QString &v) { if (m_envFilter != v) { m_envFilter = v; emit exerciseFilterChanged(); } }
void FitLabEngine::setEquipFilter(const QString &v) { if (m_equipFilter != v) { m_equipFilter = v; emit exerciseFilterChanged(); } }
void FitLabEngine::setExerciseSearch(const QString &v) { if (m_exerciseSearch != v) { m_exerciseSearch = v; emit exerciseFilterChanged(); } }
void FitLabEngine::setFavoritesOnly(bool v) { if (m_favoritesOnly != v) { m_favoritesOnly = v; emit exerciseFilterChanged(); } }
void FitLabEngine::setSupplementCategoryFilter(const QString &v) { if (m_supplementCategoryFilter != v) { m_supplementCategoryFilter = v; emit supplementFilterChanged(); } }
void FitLabEngine::setSupplementEvidenceFilter(const QString &v) { if (m_supplementEvidenceFilter != v) { m_supplementEvidenceFilter = v; emit supplementFilterChanged(); } }
void FitLabEngine::setSupplementSearch(const QString &v) { if (m_supplementSearch != v) { m_supplementSearch = v; emit supplementFilterChanged(); } }
void FitLabEngine::setGlossarySearch(const QString &v) { if (m_glossarySearch != v) { m_glossarySearch = v; emit glossaryFilterChanged(); } }

QString FitLabEngine::timerDisplay() const
{
    const int mins = m_timerRemainingSeconds / 60;
    const int secs = m_timerRemainingSeconds % 60;
    return QStringLiteral("%1:%2").arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));
}

QVariantMap FitLabEngine::exerciseToVariant(const Exercise &e) const
{
    return QVariantMap{
        {QStringLiteral("id"), e.id},
        {QStringLiteral("name"), e.name},
        {QStringLiteral("energySystem"), e.energySystem},
        {QStringLiteral("environment"), e.environment},
        {QStringLiteral("equipment"), e.equipment},
        {QStringLiteral("difficulty"), e.difficulty},
        {QStringLiteral("primaryMuscles"), e.primaryMuscles},
        {QStringLiteral("secondaryMuscles"), e.secondaryMuscles},
        {QStringLiteral("movementType"), e.movementType},
        {QStringLiteral("formSteps"), e.formSteps},
        {QStringLiteral("commonMistakes"), e.commonMistakes},
        {QStringLiteral("safetyNote"), e.safetyNote},
        {QStringLiteral("alternativeId"), e.alternativeId},
        {QStringLiteral("alternativeLabel"), e.alternativeLabel},
        {QStringLiteral("favorite"), m_favoriteIds.contains(e.id)}
    };
}

QVariantList FitLabEngine::exercises() const
{
    QVariantList out;
    const QString needle = m_exerciseSearch.trimmed().toLower();
    for (const Exercise &e : m_exercises) {
        if (m_favoritesOnly && !m_favoriteIds.contains(e.id)) continue;
        if (m_energyFilter != QStringLiteral("Tümü") && e.energySystem != m_energyFilter) continue;
        if (m_envFilter != QStringLiteral("Tümü")) {
            if (e.environment != m_envFilter && e.environment != QStringLiteral("İkisi")) continue;
        }
        if (m_equipFilter != QStringLiteral("Tümü") && e.equipment != m_equipFilter) continue;
        if (!needle.isEmpty()) {
            const bool match = e.name.toLower().contains(needle)
                || e.primaryMuscles.toLower().contains(needle)
                || e.secondaryMuscles.toLower().contains(needle)
                || e.equipment.toLower().contains(needle)
                || e.movementType.toLower().contains(needle);
            if (!match) continue;
        }
        out.append(exerciseToVariant(e));
    }
    return out;
}

QVariantMap FitLabEngine::exerciseById(const QString &exerciseId) const
{
    for (const Exercise &e : m_exercises) {
        if (e.id == exerciseId) return exerciseToVariant(e);
    }
    return {};
}

QString FitLabEngine::adaptExerciseForProfile(const QString &exerciseId) const
{
    const Exercise *ex = nullptr;
    for (const Exercise &e : m_exercises) {
        if (e.id == exerciseId) { ex = &e; break; }
    }
    if (!ex) return exerciseId;

    const bool homeOnly = (m_environment == QStringLiteral("Ev"));
    const bool noEquip = (m_equipment == QStringLiteral("Ekipmansız"));
    const bool needsAlt = (homeOnly && ex->environment == QStringLiteral("Salon"))
        || (noEquip && ex->equipment != QStringLiteral("Ekipmansız"));

    if (needsAlt && !ex->alternativeId.isEmpty()) {
        // Check if alternative fits better (up to 2 hops)
        const QString alt1 = ex->alternativeId;
        for (const Exercise &a : m_exercises) {
            if (a.id == alt1) {
                if (noEquip && a.equipment != QStringLiteral("Ekipmansız") && !a.alternativeId.isEmpty()) {
                    return a.alternativeId;
                }
                return alt1;
            }
        }
    }
    return exerciseId;
}

QVariantList FitLabEngine::programs() const
{
    QVariantList out;
    auto appendList = [&](const QList<Program> &list, bool isCustom) {
        for (const Program &p : list) {
            QVariantList daysList;
            for (const ProgramDay &d : p.days) {
                QStringList adaptedNames;
                for (const QString &eid : d.exerciseIds) {
                    const QString adaptedId = adaptExerciseForProfile(eid);
                    const QVariantMap em = exerciseById(adaptedId);
                    const QString nm = em.value(QStringLiteral("name")).toString();
                    if (!nm.isEmpty()) {
                        adaptedNames << (adaptedId != eid ? (nm + QStringLiteral(" (Uyarlandı)")) : nm);
                    }
                }
                daysList.append(QVariantMap{
                    {QStringLiteral("dayName"), d.dayName},
                    {QStringLiteral("focus"), d.focus},
                    {QStringLiteral("exercisesText"), adaptedNames.join(QStringLiteral(" • "))},
                    {QStringLiteral("note"), d.note}
                });
            }
            out.append(QVariantMap{
                {QStringLiteral("id"), p.id},
                {QStringLiteral("title"), p.title},
                {QStringLiteral("goal"), p.goal},
                {QStringLiteral("level"), p.level},
                {QStringLiteral("defaultEnv"), p.defaultEnv},
                {QStringLiteral("summary"), p.summary},
                {QStringLiteral("active"), p.id == m_activeProgramId},
                {QStringLiteral("custom"), isCustom},
                {QStringLiteral("days"), daysList}
            });
        }
    };
    appendList(m_customPrograms, true);
    appendList(m_programs, false);
    return out;
}

QVariantMap FitLabEngine::activeProgramPlan() const
{
    for (const QVariant &v : programs()) {
        const QVariantMap pm = v.toMap();
        if (pm.value(QStringLiteral("id")).toString() == m_activeProgramId) {
            return pm;
        }
    }
    return programs().isEmpty() ? QVariantMap{} : programs().first().toMap();
}

QVariantList FitLabEngine::supplements() const
{
    QVariantList out;
    const QString needle = m_supplementSearch.trimmed().toLower();
    for (const Supplement &s : m_supplements) {
        if (m_supplementCategoryFilter != QStringLiteral("Tümü") && s.category != m_supplementCategoryFilter) continue;
        if (m_supplementEvidenceFilter != QStringLiteral("Tümü") && s.evidenceGrade != m_supplementEvidenceFilter) continue;
        if (!needle.isEmpty()) {
            const bool match = s.name.toLower().contains(needle)
                || s.category.toLower().contains(needle)
                || s.evidenceScope.toLower().contains(needle)
                || s.mechanism.toLower().contains(needle);
            if (!match) continue;
        }
        out.append(QVariantMap{
            {QStringLiteral("id"), s.id},
            {QStringLiteral("name"), s.name},
            {QStringLiteral("category"), s.category},
            {QStringLiteral("evidenceGrade"), s.evidenceGrade},
            {QStringLiteral("evidenceLabel"), evidenceLabelTr(s.evidenceGrade)},
            {QStringLiteral("evidenceScope"), s.evidenceScope},
            {QStringLiteral("bestFor"), s.bestFor},
            {QStringLiteral("mechanism"), s.mechanism},
            {QStringLiteral("researchSummary"), s.researchSummary},
            {QStringLiteral("usageContext"), s.usageContext},
            {QStringLiteral("cautions"), s.cautions},
            {QStringLiteral("qualityNote"), s.qualityNote},
            {QStringLiteral("myths"), s.myths},
            {QStringLiteral("sources"), s.sources}
        });
    }
    return out;
}

QVariantList FitLabEngine::scienceArticles() const { return m_scienceArticles; }

QVariantList FitLabEngine::glossaryTerms() const
{
    const QString needle = m_glossarySearch.trimmed().toLower();
    if (needle.isEmpty()) return m_glossaryTerms;
    QVariantList out;
    for (const QVariant &v : m_glossaryTerms) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("term")).toString().toLower().contains(needle)
            || m.value(QStringLiteral("def")).toString().toLower().contains(needle)) {
            out.append(m);
        }
    }
    return out;
}

QVariantMap FitLabEngine::profile() const
{
    return QVariantMap{
        {QStringLiteral("goal"), m_goal},
        {QStringLiteral("environment"), m_environment},
        {QStringLiteral("level"), m_level},
        {QStringLiteral("equipment"), m_equipment},
        {QStringLiteral("weeklyDays"), m_weeklyDays},
        {QStringLiteral("sessionMinutes"), m_sessionMinutes},
        {QStringLiteral("activeProgramId"), m_activeProgramId}
    };
}

void FitLabEngine::updateProfile(const QString &goal,
                                 const QString &environment,
                                 const QString &level,
                                 const QString &equipment,
                                 int weeklyDays,
                                 int sessionMinutes)
{
    m_goal = goal.trimmed().isEmpty() ? m_goal : goal.trimmed();
    m_environment = environment.trimmed().isEmpty() ? m_environment : environment.trimmed();
    m_level = level.trimmed().isEmpty() ? m_level : level.trimmed();
    m_equipment = equipment.trimmed().isEmpty() ? m_equipment : equipment.trimmed();
    m_weeklyDays = qBound(2, weeklyDays, 6);
    m_sessionMinutes = qBound(15, sessionMinutes, 120);
    saveState();
    setStatus(QStringLiteral("Profil güncellendi (%1 • %2 • %3) — programlar otomatik uyarlandı.").arg(m_goal, m_environment, m_equipment));
    emit profileChanged();
}

bool FitLabEngine::selectActiveProgram(const QString &programId)
{
    auto trySelect = [&](const QList<Program> &list) -> bool {
        for (const Program &p : list) {
            if (p.id == programId) {
                m_activeProgramId = programId;
                saveState();
                setStatus(QStringLiteral("Aktif program seçildi: %1").arg(p.title));
                emit profileChanged();
                return true;
            }
        }
        return false;
    };
    return trySelect(m_customPrograms) || trySelect(m_programs);
}

QString FitLabEngine::generateCustomProgram(const QString &title,
                                            const QString &goal,
                                            const QString &environment,
                                            const QString &equipment,
                                            int weeklyDays,
                                            bool useBodyMeasurements)
{
    const int daysCount = qBound(2, weeklyDays, 6);
    QString effectiveGoal = goal.trimmed();
    QString basisNote;

    const QVariantMap sum = bodySummary();
    if (useBodyMeasurements && sum.value(QStringLiteral("hasData")).toBool()) {
        const double bmi = sum.value(QStringLiteral("latestBmi")).toDouble();
        const double fat = sum.value(QStringLiteral("latestBodyFatPct")).toDouble();
        const double muscle = sum.value(QStringLiteral("latestMuscleMassPct")).toDouble();
        const double visc = sum.value(QStringLiteral("latestVisceralFat")).toDouble();

        if (effectiveGoal.isEmpty() || effectiveGoal == QStringLiteral("Ölçümlerime Göre Otomatik")) {
            if (fat >= 24.0 || bmi >= 27.0 || visc >= 10.0) {
                effectiveGoal = QStringLiteral("Yağ Yakımı");
            } else if ((bmi > 0.0 && bmi < 20.0) || (muscle > 0.0 && muscle < 36.0)) {
                effectiveGoal = QStringLiteral("Kas & Hipertrofi");
            } else {
                effectiveGoal = QStringLiteral("Genel Fitness");
            }
        }
        basisNote = QStringLiteral("Son ölçüm baz alındı (%1: VKİ %2, Yağ %%%3, Kas %%%4).")
                        .arg(sum.value(QStringLiteral("latestDate")).toString())
                        .arg(bmi, 0, 'f', 1)
                        .arg(fat, 0, 'f', 1)
                        .arg(muscle, 0, 'f', 1);
    } else {
        if (effectiveGoal.isEmpty() || effectiveGoal == QStringLiteral("Ölçümlerime Göre Otomatik")) {
            effectiveGoal = m_goal;
        }
        basisNote = QStringLiteral("Kullanıcı tercihlerine göre oluşturuldu (%1 • %2).").arg(environment, equipment);
    }

    m_environment = environment.isEmpty() ? m_environment : environment;
    m_equipment = equipment.isEmpty() ? m_equipment : equipment;
    m_weeklyDays = daysCount;

    Program p;
    p.id = QStringLiteral("custom-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    p.title = title.trimmed().isEmpty()
        ? QStringLiteral("Kişisel %1 Programı (%2 Gün)").arg(effectiveGoal).arg(daysCount)
        : title.trimmed();
    p.goal = effectiveGoal;
    p.level = m_level;
    p.defaultEnv = m_environment;
    p.summary = basisNote;

    const QList<QPair<QString, QStringList>> templatesFatLoss = {
        {QStringLiteral("Metabolik Tüm Vücut + Zone 2"), {QStringLiteral("ex-bw-squat"), QStringLiteral("ex-pushup"), QStringLiteral("ex-band-row"), QStringLiteral("ex-plank"), QStringLiteral("ex-brisk-walk")}},
        {QStringLiteral("Aerobik Yağ Yakımı & Core"), {QStringLiteral("ex-running"), QStringLiteral("ex-mountain-climber"), QStringLiteral("ex-deadbug"), QStringLiteral("ex-mobility-flow")}},
        {QStringLiteral("Alt Vücut & HIIT Bitiriş"), {QStringLiteral("ex-lunge"), QStringLiteral("ex-glute-bridge"), QStringLiteral("ex-kb-swing"), QStringLiteral("ex-jumping-jacks")}},
        {QStringLiteral("Üst Vücut Direnç & Kardiyo"), {QStringLiteral("ex-db-floor-press"), QStringLiteral("ex-lat-pulldown"), QStringLiteral("ex-overhead-press"), QStringLiteral("ex-cycling")}},
        {QStringLiteral("Aktif Dayanıklılık"), {QStringLiteral("ex-rowing"), QStringLiteral("ex-high-knees"), QStringLiteral("ex-plank"), QStringLiteral("ex-mobility-flow")}},
        {QStringLiteral("Düşük Darbeli Toparlanma"), {QStringLiteral("ex-brisk-walk"), QStringLiteral("ex-glute-bridge"), QStringLiteral("ex-mobility-flow")}}
    };

    const QList<QPair<QString, QStringList>> templatesHypertrophy = {
        {QStringLiteral("Üst Vücut İtiş (Göğüs/Omuz/Triceps)"), {QStringLiteral("ex-bench-press"), QStringLiteral("ex-overhead-press"), QStringLiteral("ex-pushup"), QStringLiteral("ex-triceps-ext")}},
        {QStringLiteral("Alt Vücut (Quadriceps/Kalça)"), {QStringLiteral("ex-barbell-squat"), QStringLiteral("ex-bulgarian-split"), QStringLiteral("ex-leg-press"), QStringLiteral("ex-glute-bridge")}},
        {QStringLiteral("Üst Vücut Çekiş (Sırt/Biceps)"), {QStringLiteral("ex-pullup"), QStringLiteral("ex-band-row"), QStringLiteral("ex-lat-pulldown"), QStringLiteral("ex-biceps-curl")}},
        {QStringLiteral("Arka Zincir & Core"), {QStringLiteral("ex-deadlift"), QStringLiteral("ex-rdl-db"), QStringLiteral("ex-plank"), QStringLiteral("ex-deadbug")}},
        {QStringLiteral("Tam Vücut Hacim"), {QStringLiteral("ex-goblet-squat"), QStringLiteral("ex-db-floor-press"), QStringLiteral("ex-band-row"), QStringLiteral("ex-lunge")}},
        {QStringLiteral("Mobilite & Zone 2 Toparlanma"), {QStringLiteral("ex-cycling"), QStringLiteral("ex-mobility-flow")}}
    };

    const QList<QPair<QString, QStringList>> templatesBalanced = {
        {QStringLiteral("Tüm Vücut Kuvvet A"), {QStringLiteral("ex-goblet-squat"), QStringLiteral("ex-pushup"), QStringLiteral("ex-band-row"), QStringLiteral("ex-plank")}},
        {QStringLiteral("Zone 2 Aerobik Kondisyon"), {QStringLiteral("ex-running"), QStringLiteral("ex-cycling"), QStringLiteral("ex-mobility-flow")}},
        {QStringLiteral("Tüm Vücut Kuvvet B"), {QStringLiteral("ex-rdl-db"), QStringLiteral("ex-overhead-press"), QStringLiteral("ex-lunge"), QStringLiteral("ex-deadbug")}},
        {QStringLiteral("Karma Kondisyon & Core"), {QStringLiteral("ex-kb-swing"), QStringLiteral("ex-mountain-climber"), QStringLiteral("ex-jump-rope"), QStringLiteral("ex-plank")}},
        {QStringLiteral("Üst Vücut & Sırt Odak"), {QStringLiteral("ex-pullup"), QStringLiteral("ex-db-floor-press"), QStringLiteral("ex-biceps-curl"), QStringLiteral("ex-triceps-ext")}},
        {QStringLiteral("Aktif Toparlanma & Esneme"), {QStringLiteral("ex-brisk-walk"), QStringLiteral("ex-mobility-flow")}}
    };

    const auto &pool = (effectiveGoal == QStringLiteral("Yağ Yakımı") || effectiveGoal == QStringLiteral("Dayanıklılık"))
        ? templatesFatLoss
        : ((effectiveGoal == QStringLiteral("Kas & Hipertrofi") || effectiveGoal == QStringLiteral("Kuvvet"))
               ? templatesHypertrophy
               : templatesBalanced);

    for (int i = 0; i < daysCount; ++i) {
        const auto &tpl = pool[i % pool.size()];
        ProgramDay d;
        d.dayName = QStringLiteral("Gün %1").arg(i + 1);
        d.focus = tpl.first;
        d.exerciseIds = tpl.second;
        d.note = (effectiveGoal == QStringLiteral("Yağ Yakımı"))
            ? QStringLiteral("3–4 set • 12–15 tekrar • 45–60 sn dinlenme + Zone 2 bitiriş")
            : ((effectiveGoal == QStringLiteral("Kas & Hipertrofi") || effectiveGoal == QStringLiteral("Kuvvet"))
                   ? QStringLiteral("4 set • 6–10 tekrar • 90–120 sn dinlenme • RPE 7–8.5")
                   : QStringLiteral("3 set • 10–12 tekrar • 60–90 sn dinlenme • Kontrollü tempo"));
        p.days.append(d);
    }

    m_customPrograms.prepend(p);
    m_activeProgramId = p.id;
    saveState();
    emit profileChanged();
    setStatus(QStringLiteral("Kişisel program oluşturuldu: %1").arg(p.title));
    return p.id;
}

bool FitLabEngine::deleteCustomProgram(const QString &programId)
{
    for (int i = 0; i < m_customPrograms.size(); ++i) {
        if (m_customPrograms[i].id == programId) {
            m_customPrograms.removeAt(i);
            if (m_activeProgramId == programId && !m_programs.isEmpty()) {
                m_activeProgramId = m_programs.first().id;
            }
            saveState();
            emit profileChanged();
            setStatus(QStringLiteral("Özel program silindi."));
            return true;
        }
    }
    return false;
}

bool FitLabEngine::toggleFavoriteExercise(const QString &exerciseId)
{
    if (m_favoriteIds.contains(exerciseId)) m_favoriteIds.remove(exerciseId);
    else m_favoriteIds.insert(exerciseId);
    saveState();
    emit exerciseFilterChanged();
    return true;
}

QString FitLabEngine::logStrengthWorkout(const QString &exerciseName,
                                         int sets,
                                         int reps,
                                         double weightKg,
                                         int durationMin,
                                         int rpe,
                                         int recoveryScore,
                                         const QString &notes)
{
    const QString title = exerciseName.trimmed();
    if (title.isEmpty()) {
        setStatus(QStringLiteral("Hareket adı boş olamaz."));
        return {};
    }
    WorkoutLog l;
    l.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    l.timestampMs = QDateTime::currentMSecsSinceEpoch();
    l.kind = QStringLiteral("strength");
    l.title = title;
    l.sets = qBound(1, sets, 30);
    l.reps = qBound(1, reps, 200);
    l.weightKg = std::clamp(weightKg, 0.0, 600.0);
    l.durationMin = qBound(1, durationMin, 300);
    l.rpe = qBound(1, rpe, 10);
    l.recoveryScore = qBound(1, recoveryScore, 5);
    l.notes = notes.trimmed();
    m_logs.prepend(l);
    saveState();
    setStatus(QStringLiteral("Kuvvet kaydı eklendi: %1 (%2x%3 @ %4 kg)").arg(l.title).arg(l.sets).arg(l.reps).arg(l.weightKg, 0, 'f', 1));
    emit dataChanged();
    return l.id;
}

QString FitLabEngine::logCardioWorkout(const QString &activityName,
                                       int durationMin,
                                       double distanceKm,
                                       int rpe,
                                       int recoveryScore,
                                       const QString &notes)
{
    const QString title = activityName.trimmed();
    if (title.isEmpty()) {
        setStatus(QStringLiteral("Aktivite adı boş olamaz."));
        return {};
    }
    WorkoutLog l;
    l.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    l.timestampMs = QDateTime::currentMSecsSinceEpoch();
    l.kind = QStringLiteral("cardio");
    l.title = title;
    l.durationMin = qBound(1, durationMin, 600);
    l.distanceKm = std::clamp(distanceKm, 0.0, 300.0);
    l.rpe = qBound(1, rpe, 10);
    l.recoveryScore = qBound(1, recoveryScore, 5);
    l.notes = notes.trimmed();
    m_logs.prepend(l);
    saveState();
    setStatus(QStringLiteral("Kardiyo kaydı eklendi: %1 (%2 dk)").arg(l.title).arg(l.durationMin));
    emit dataChanged();
    return l.id;
}

bool FitLabEngine::deleteWorkoutLog(const QString &logId)
{
    for (int i = 0; i < m_logs.size(); ++i) {
        if (m_logs.at(i).id == logId) {
            m_logs.removeAt(i);
            saveState();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QVariantList FitLabEngine::workoutLogs() const
{
    QVariantList out;
    for (const WorkoutLog &l : m_logs) {
        const double volumeKg = l.sets * l.reps * l.weightKg;
        out.append(QVariantMap{
            {QStringLiteral("id"), l.id},
            {QStringLiteral("dateText"), QDateTime::fromMSecsSinceEpoch(l.timestampMs).toString(QStringLiteral("dd.MM.yyyy HH:mm"))},
            {QStringLiteral("kind"), l.kind},
            {QStringLiteral("kindLabel"), l.kind == QStringLiteral("cardio") ? QStringLiteral("Aerobik / Kardiyo") : QStringLiteral("Kuvvet / Anaerobik")},
            {QStringLiteral("title"), l.title},
            {QStringLiteral("sets"), l.sets},
            {QStringLiteral("reps"), l.reps},
            {QStringLiteral("weightKg"), l.weightKg},
            {QStringLiteral("volumeKg"), std::round(volumeKg)},
            {QStringLiteral("durationMin"), l.durationMin},
            {QStringLiteral("distanceKm"), l.distanceKm},
            {QStringLiteral("rpe"), l.rpe},
            {QStringLiteral("recoveryScore"), l.recoveryScore},
            {QStringLiteral("notes"), l.notes}
        });
    }
    return out;
}

QVariantList FitLabEngine::personalRecords() const
{
    QMap<QString, WorkoutLog> best;
    for (const WorkoutLog &l : m_logs) {
        if (l.kind != QStringLiteral("strength") || l.weightKg <= 0.0) continue;
        const QString key = l.title.trimmed();
        if (!best.contains(key) || l.weightKg > best[key].weightKg) {
            best[key] = l;
        }
    }
    QVariantList out;
    for (auto it = best.begin(); it != best.end(); ++it) {
        const WorkoutLog &l = it.value();
        // Epley estimated 1RM
        const double est1Rm = l.reps > 1 ? l.weightKg * (1.0 + l.reps / 30.0) : l.weightKg;
        out.append(QVariantMap{
            {QStringLiteral("exercise"), it.key()},
            {QStringLiteral("bestWeightKg"), l.weightKg},
            {QStringLiteral("reps"), l.reps},
            {QStringLiteral("estimated1Rm"), std::round(est1Rm * 10.0) / 10.0},
            {QStringLiteral("dateText"), QDateTime::fromMSecsSinceEpoch(l.timestampMs).toString(QStringLiteral("dd.MM.yyyy"))}
        });
    }
    return out;
}

int FitLabEngine::computeStreakDays() const
{
    QSet<QString> days;
    for (const WorkoutLog &l : m_logs) {
        days.insert(QDateTime::fromMSecsSinceEpoch(l.timestampMs).date().toString(Qt::ISODate));
    }
    int streak = 0;
    QDate d = QDate::currentDate();
    if (!days.contains(d.toString(Qt::ISODate))) d = d.addDays(-1);
    while (days.contains(d.toString(Qt::ISODate))) {
        ++streak;
        d = d.addDays(-1);
    }
    return streak;
}

QVariantMap FitLabEngine::stats() const
{
    int totalMin = 0;
    int strengthCount = 0;
    int cardioCount = 0;
    double totalVolumeKg = 0.0;
    double totalDistKm = 0.0;
    int recentHighRpe = 0;
    const qint64 sevenDaysAgo = QDateTime::currentMSecsSinceEpoch() - 7LL * 86400000LL;
    int weeklySessions = 0;

    for (const WorkoutLog &l : m_logs) {
        totalMin += l.durationMin;
        if (l.kind == QStringLiteral("cardio")) {
            ++cardioCount;
            totalDistKm += l.distanceKm;
        } else {
            ++strengthCount;
            totalVolumeKg += l.sets * l.reps * l.weightKg;
        }
        if (l.timestampMs >= sevenDaysAgo) {
            ++weeklySessions;
            if (l.rpe >= 9 && l.recoveryScore <= 2) ++recentHighRpe;
        }
    }

    const int total = qMax(1, strengthCount + cardioCount);
    QString recoveryNotice = QStringLiteral("Antrenman yükün dengeli görünüyor.");
    if (recentHighRpe >= 2) {
        recoveryNotice = QStringLiteral("Toparlanma Uyarısı: Son 7 günde üst üste yüksek zorluk ve düşük toparlanma kaydettin; hafif mobilite veya dinlenme günü ekle.");
    }

    return QVariantMap{
        {QStringLiteral("totalWorkouts"), m_logs.size()},
        {QStringLiteral("weeklySessions"), weeklySessions},
        {QStringLiteral("totalMinutes"), totalMin},
        {QStringLiteral("strengthCount"), strengthCount},
        {QStringLiteral("cardioCount"), cardioCount},
        {QStringLiteral("strengthRatio"), static_cast<double>(strengthCount) / total},
        {QStringLiteral("cardioRatio"), static_cast<double>(cardioCount) / total},
        {QStringLiteral("totalVolumeKg"), std::round(totalVolumeKg)},
        {QStringLiteral("totalDistanceKm"), std::round(totalDistKm * 10.0) / 10.0},
        {QStringLiteral("streakDays"), computeStreakDays()},
        {QStringLiteral("recoveryNotice"), recoveryNotice},
        {QStringLiteral("recoveryAlert"), recentHighRpe >= 2}
    };
}

void FitLabEngine::startRestTimer(int seconds)
{
    m_timerMode = QStringLiteral("rest");
    m_timerPhase = QStringLiteral("Dinlenme");
    m_timerRemainingSeconds = qBound(5, seconds, 600);
    m_timerCurrentRound = 1;
    m_timerTotalRounds = 1;
    m_timerRunning = true;
    m_timer.start();
    emit timerChanged();
}

void FitLabEngine::startHiitTimer(int workSeconds, int restSeconds, int rounds)
{
    m_timerMode = QStringLiteral("hiit");
    m_hiitWorkSec = qBound(10, workSeconds, 180);
    m_hiitRestSec = qBound(5, restSeconds, 120);
    m_timerTotalRounds = qBound(1, rounds, 20);
    m_timerCurrentRound = 1;
    m_timerPhase = QStringLiteral("Çalışma");
    m_timerRemainingSeconds = m_hiitWorkSec;
    m_timerRunning = true;
    m_timer.start();
    emit timerChanged();
}

void FitLabEngine::toggleTimerPause()
{
    if (m_timerRemainingSeconds <= 0) return;
    m_timerRunning = !m_timerRunning;
    if (m_timerRunning) m_timer.start();
    else m_timer.stop();
    emit timerChanged();
}

void FitLabEngine::stopTimer()
{
    m_timer.stop();
    m_timerRunning = false;
    m_timerRemainingSeconds = 0;
    m_timerPhase = QStringLiteral("Hazır");
    m_timerCurrentRound = 0;
    m_timerTotalRounds = 0;
    emit timerChanged();
}

void FitLabEngine::sendTestNotification()
{
    dispatchNotification(QStringLiteral("Zethropol FitLab"),
                         QStringLiteral("Masaüstü bildirimleri aktif! Set dinlenme ve HIIT tur uyarıları buradan bildirilecek."));
    setStatus(QStringLiteral("Test bildirimi gönderildi."));
}

QVariantList FitLabEngine::bodyMeasurements() const
{
    QList<BodyMeasurement> sorted = m_bodyMeasurements;
    std::sort(sorted.begin(), sorted.end(), [](const BodyMeasurement &a, const BodyMeasurement &b) {
        return a.dateText > b.dateText;
    });

    QVariantList out;
    for (const BodyMeasurement &bm : sorted) {
        const QFileInfo fi(bm.attachmentPath);
        const QString ext = fi.suffix().toLower();
        const bool isImg = (ext == QStringLiteral("png") || ext == QStringLiteral("jpg")
                            || ext == QStringLiteral("jpeg") || ext == QStringLiteral("webp"));
        const bool isPdf = (ext == QStringLiteral("pdf"));
        out.append(QVariantMap{
            {QStringLiteral("id"), bm.id},
            {QStringLiteral("dateText"), bm.dateText},
            {QStringLiteral("weightKg"), bm.weightKg},
            {QStringLiteral("heightCm"), bm.heightCm},
            {QStringLiteral("bmi"), bm.bmi},
            {QStringLiteral("bodyFatPct"), bm.bodyFatPct},
            {QStringLiteral("muscleMassPct"), bm.muscleMassPct},
            {QStringLiteral("muscleMassKg"), bm.muscleMassKg},
            {QStringLiteral("bodyWaterPct"), bm.bodyWaterPct},
            {QStringLiteral("boneMassKg"), bm.boneMassKg},
            {QStringLiteral("visceralFat"), bm.visceralFat},
            {QStringLiteral("bmrKcal"), bm.bmrKcal},
            {QStringLiteral("metabolicAge"), bm.metabolicAge},
            {QStringLiteral("notes"), bm.notes},
            {QStringLiteral("attachmentPath"), bm.attachmentPath},
            {QStringLiteral("attachmentName"), bm.attachmentPath.isEmpty() ? QString() : fi.fileName()},
            {QStringLiteral("attachmentIsImage"), isImg && fi.exists()},
            {QStringLiteral("attachmentIsPdf"), isPdf && fi.exists()}
        });
    }
    return out;
}

QVariantMap FitLabEngine::bodySummary() const
{
    QList<BodyMeasurement> sorted = m_bodyMeasurements;
    std::sort(sorted.begin(), sorted.end(), [](const BodyMeasurement &a, const BodyMeasurement &b) {
        return a.dateText < b.dateText; // chronological for trend & latest
    });

    if (sorted.isEmpty()) {
        return QVariantMap{
            {QStringLiteral("hasData"), false},
            {QStringLiteral("count"), 0},
            {QStringLiteral("bmiCategory"), QStringLiteral("Ölçüm yok")}
        };
    }

    const BodyMeasurement &latest = sorted.last();
    const bool hasPrev = sorted.size() >= 2;
    const BodyMeasurement &prev = hasPrev ? sorted[sorted.size() - 2] : latest;

    QString bmiCat = QStringLiteral("—");
    if (latest.bmi > 0.0) {
        if (latest.bmi < 18.5) bmiCat = QStringLiteral("Zayıf");
        else if (latest.bmi < 25.0) bmiCat = QStringLiteral("Normal");
        else if (latest.bmi < 30.0) bmiCat = QStringLiteral("Fazla Kilolu");
        else bmiCat = QStringLiteral("Obez");
    }

    auto r1 = [](double v) { return std::round(v * 10.0) / 10.0; };
    return QVariantMap{
        {QStringLiteral("hasData"), true},
        {QStringLiteral("count"), static_cast<int>(sorted.size())},
        {QStringLiteral("latestDate"), latest.dateText},
        {QStringLiteral("latestWeightKg"), r1(latest.weightKg)},
        {QStringLiteral("latestHeightCm"), r1(latest.heightCm)},
        {QStringLiteral("latestBmi"), r1(latest.bmi)},
        {QStringLiteral("bmiCategory"), bmiCat},
        {QStringLiteral("latestBodyFatPct"), r1(latest.bodyFatPct)},
        {QStringLiteral("latestMuscleMassPct"), r1(latest.muscleMassPct)},
        {QStringLiteral("latestMuscleMassKg"), r1(latest.muscleMassKg)},
        {QStringLiteral("latestBodyWaterPct"), r1(latest.bodyWaterPct)},
        {QStringLiteral("latestBoneMassKg"), r1(latest.boneMassKg)},
        {QStringLiteral("latestVisceralFat"), r1(latest.visceralFat)},
        {QStringLiteral("latestBmrKcal"), latest.bmrKcal},
        {QStringLiteral("latestMetabolicAge"), latest.metabolicAge},
        {QStringLiteral("hasPrev"), hasPrev},
        {QStringLiteral("weightDelta"), hasPrev ? r1(latest.weightKg - prev.weightKg) : 0.0},
        {QStringLiteral("bmiDelta"), hasPrev ? r1(latest.bmi - prev.bmi) : 0.0},
        {QStringLiteral("bodyFatDelta"), hasPrev ? r1(latest.bodyFatPct - prev.bodyFatPct) : 0.0},
        {QStringLiteral("muscleDelta"), hasPrev ? r1(latest.muscleMassPct - prev.muscleMassPct) : 0.0}
    };
}

QString FitLabEngine::addBodyMeasurement(const QString &dateText,
                                         double weightKg,
                                         double heightCm,
                                         double bodyFatPct,
                                         double muscleMassPct,
                                         double visceralFat,
                                         const QString &notes,
                                         const QString &attachmentPath,
                                         double muscleMassKg,
                                         double bodyWaterPct,
                                         double boneMassKg,
                                         int bmrKcal,
                                         int metabolicAge)
{
    if (weightKg <= 0.0 && bodyFatPct <= 0.0 && muscleMassPct <= 0.0 && muscleMassKg <= 0.0 && attachmentPath.trimmed().isEmpty()) {
        return QString();
    }

    BodyMeasurement bm;
    bm.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString cleanedDate = dateText.trimmed();
    bm.dateText = cleanedDate.isEmpty()
        ? QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))
        : cleanedDate;
    bm.weightKg = qBound(0.0, weightKg, 400.0);
    bm.heightCm = qBound(0.0, heightCm, 260.0);
    if (bm.weightKg > 0.0 && bm.heightCm > 50.0) {
        const double hm = bm.heightCm / 100.0;
        bm.bmi = std::round((bm.weightKg / (hm * hm)) * 10.0) / 10.0;
    }
    bm.bodyFatPct = qBound(0.0, bodyFatPct, 80.0);
    bm.muscleMassKg = qBound(0.0, muscleMassKg, 200.0);
    bm.muscleMassPct = qBound(0.0, muscleMassPct, 90.0);
    if (bm.muscleMassPct <= 0.0 && bm.muscleMassKg > 0.0 && bm.weightKg > 0.0) {
        bm.muscleMassPct = std::round((bm.muscleMassKg / bm.weightKg) * 1000.0) / 10.0;
    }
    bm.bodyWaterPct = qBound(0.0, bodyWaterPct, 90.0);
    bm.boneMassKg = qBound(0.0, boneMassKg, 15.0);
    bm.visceralFat = qBound(0.0, visceralFat, 59.0);
    bm.bmrKcal = qBound(0, bmrKcal, 10000);
    bm.metabolicAge = qBound(0, metabolicAge, 120);
    bm.notes = notes.trimmed();

    QString ap = attachmentPath.trimmed();
    if (ap.startsWith(QStringLiteral("file://"))) {
        ap = QUrl(ap).toLocalFile();
    }
    bm.attachmentPath = ap;

    m_bodyMeasurements.append(bm);
    saveState();
    emit dataChanged();
    setStatus(QStringLiteral("Vücut ölçümü kaydedildi: %1").arg(bm.dateText));
    return bm.id;
}

bool FitLabEngine::deleteBodyMeasurement(const QString &measurementId)
{
    for (int i = 0; i < m_bodyMeasurements.size(); ++i) {
        if (m_bodyMeasurements[i].id == measurementId) {
            m_bodyMeasurements.removeAt(i);
            saveState();
            emit dataChanged();
            setStatus(QStringLiteral("Vücut ölçümü silindi."));
            return true;
        }
    }
    return false;
}

bool FitLabEngine::openAttachment(const QString &path) const
{
    QString localPath = path.trimmed();
    if (localPath.startsWith(QStringLiteral("file://"))) {
        localPath = QUrl(localPath).toLocalFile();
    }
    if (localPath.isEmpty() || !QFileInfo::exists(localPath)) {
        return false;
    }
    return QProcess::startDetached(QStringLiteral("xdg-open"), {localPath});
}
