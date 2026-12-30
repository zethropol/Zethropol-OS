#include "ReadSpaceEngine.h"

#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

QString statusLabelTr(const QString &status)
{
    if (status == QStringLiteral("reading")) return QStringLiteral("Okunuyor");
    if (status == QStringLiteral("finished")) return QStringLiteral("Tamamlandı");
    if (status == QStringLiteral("abandoned")) return QStringLiteral("Yarım Bırakıldı");
    return QStringLiteral("Okunacak");
}

QString normalizeKey(const QString &s)
{
    return s.trimmed().toLower();
}

} // namespace

ReadSpaceEngine::ReadSpaceEngine(const QString &dataDirOverride, QObject *parent)
    : QObject(parent)
{
    QString baseDir = dataDirOverride.trimmed();
    if (baseDir.isEmpty()) {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (baseDir.isEmpty()) {
            baseDir = QDir::homePath() + QStringLiteral("/.local/share/zethropol-read-space");
        }
    }
    QDir().mkpath(baseDir);
    m_dataFilePath = QDir(baseDir).filePath(QStringLiteral("read_space_data.json"));

    seedDiscoveryCatalog();
    loadState();

    m_sessionTimer.setInterval(1000);
    connect(&m_sessionTimer, &QTimer::timeout, this, [this]() {
        if (m_sessionRunning) {
            ++m_sessionElapsedSeconds;
            emit sessionChanged();
        }
    });
}

void ReadSpaceEngine::seedDiscoveryCatalog()
{
    m_catalog.clear();
    auto add = [&](const QString &id, const QString &title, const QString &author, const QString &genre,
                   int pages, int year, const QString &series, int order, const QStringList &themes, const QString &pitch) {
        m_catalog.append(CatalogBook{id, title, author, genre, pages, year, series, order, themes, pitch});
    };

    // Bilim Kurgu & Distopya
    add(QStringLiteral("cat-dune-1"), QStringLiteral("Dune"), QStringLiteral("Frank Herbert"), QStringLiteral("Bilim Kurgu"), 712, 1965, QStringLiteral("Dune"), 1, {QStringLiteral("ekoloji"), QStringLiteral("siyaset"), QStringLiteral("destan"), QStringLiteral("uzay")}, QStringLiteral("Çöl gezegeni Arrakis üzerinde güç, ekoloji ve kader ekseninde bilim kurgu başyapıtı."));
    add(QStringLiteral("cat-dune-2"), QStringLiteral("Dune Mesihi"), QStringLiteral("Frank Herbert"), QStringLiteral("Bilim Kurgu"), 352, 1969, QStringLiteral("Dune"), 2, {QStringLiteral("siyaset"), QStringLiteral("felsefe"), QStringLiteral("uzay")}, QStringLiteral("Paul Muad'Dib'in imparatorluk sonrası iktidar ve kehanet yüküyle yüzleşmesi."));
    add(QStringLiteral("cat-foundation-1"), QStringLiteral("Vakıf"), QStringLiteral("Isaac Asimov"), QStringLiteral("Bilim Kurgu"), 296, 1951, QStringLiteral("Vakıf"), 1, {QStringLiteral("imparatorluk"), QStringLiteral("bilim"), QStringLiteral("strateji"), QStringLiteral("uzay")}, QStringLiteral("Psikotarih bilimiyle çöken Galaktik İmparatorluğun karanlık çağını kısaltma mücadelesi."));
    add(QStringLiteral("cat-foundation-2"), QStringLiteral("Vakıf ve İmparatorluk"), QStringLiteral("Isaac Asimov"), QStringLiteral("Bilim Kurgu"), 312, 1952, QStringLiteral("Vakıf"), 2, {QStringLiteral("imparatorluk"), QStringLiteral("strateji"), QStringLiteral("uzay")}, QStringLiteral("Vakıf'ın Katır gibi öngörülemez bir mutanta karşı ayakta kalma sınavı."));
    add(QStringLiteral("cat-dispossessed"), QStringLiteral("Mülksüzler"), QStringLiteral("Ursula K. Le Guin"), QStringLiteral("Bilim Kurgu"), 344, 1974, QStringLiteral("Hainish"), 1, {QStringLiteral("felsefe"), QStringLiteral("toplum"), QStringLiteral("ütopya"), QStringLiteral("bilim")}, QStringLiteral("İki zıt gezegen arasında özgürlük, mülkiyet ve zaman kavramlarını sorgulayan derin roman."));
    add(QStringLiteral("cat-lefthand"), QStringLiteral("Karanlığın Sol Eli"), QStringLiteral("Ursula K. Le Guin"), QStringLiteral("Bilim Kurgu"), 304, 1969, QStringLiteral("Hainish"), 2, {QStringLiteral("toplum"), QStringLiteral("felsefe"), QStringLiteral("keşif")}, QStringLiteral("Kış gezegeni Gethen'de önyargı, dostluk ve diplomasi üzerine unutulmaz bir yolculuk."));
    add(QStringLiteral("cat-3body"), QStringLiteral("Üç Cisim Problemi"), QStringLiteral("Cixin Liu"), QStringLiteral("Bilim Kurgu"), 416, 2008, QStringLiteral("Dünya'nın Geçmişi"), 1, {QStringLiteral("fizik"), QStringLiteral("uzay"), QStringLiteral("gizem"), QStringLiteral("bilim")}, QStringLiteral("Astrofizik, gizli sinyaller ve yaklaşan yıldızlararası temas üzerine sert bilim kurgu."));
    add(QStringLiteral("cat-hailmary"), QStringLiteral("Kurtuluş Projesi"), QStringLiteral("Andy Weir"), QStringLiteral("Bilim Kurgu"), 496, 2021, QString(), 0, {QStringLiteral("bilim"), QStringLiteral("uzay"), QStringLiteral("hayatta kalma"), QStringLiteral("dostluk")}, QStringLiteral("Güneş'i kurtarmak için tek başına uyanan bir bilim insanının akıl dolu uzay macerası."));
    add(QStringLiteral("cat-1984"), QStringLiteral("1984"), QStringLiteral("George Orwell"), QStringLiteral("Distopya"), 352, 1949, QString(), 0, {QStringLiteral("gözetim"), QStringLiteral("siyaset"), QStringLiteral("özgürlük"), QStringLiteral("toplum")}, QStringLiteral("Büyük Birader gölgesinde hakikat, dil ve bireysel özgürlük mücadelesi."));
    add(QStringLiteral("cat-bnw"), QStringLiteral("Cesur Yeni Dünya"), QStringLiteral("Aldous Huxley"), QStringLiteral("Distopya"), 312, 1932, QString(), 0, {QStringLiteral("toplum"), QStringLiteral("teknoloji"), QStringLiteral("özgürlük"), QStringLiteral("felsefe")}, QStringLiteral("Koşullandırılmış mutluluk ve tüketim toplumunda birey olmanın bedeli."));
    add(QStringLiteral("cat-f451"), QStringLiteral("Fahrenheit 451"), QStringLiteral("Ray Bradbury"), QStringLiteral("Distopya"), 208, 1953, QString(), 0, {QStringLiteral("kitaplar"), QStringLiteral("sansür"), QStringLiteral("özgürlük"), QStringLiteral("toplum")}, QStringLiteral("Kitapların yakıldığı bir dünyada hafıza ve düşüncenin direnişi."));
    add(QStringLiteral("cat-solaris"), QStringLiteral("Solaris"), QStringLiteral("Stanislaw Lem"), QStringLiteral("Bilim Kurgu"), 248, 1961, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("uzay"), QStringLiteral("felsefe"), QStringLiteral("gizem")}, QStringLiteral("Düşünen bir okyanus gezegeninde insan bilincinin sınırlarıyla yüzleşme."));

    // Fantastik
    add(QStringLiteral("cat-lotr-1"), QStringLiteral("Yüzük Kardeşliği"), QStringLiteral("J.R.R. Tolkien"), QStringLiteral("Fantastik"), 496, 1954, QStringLiteral("Yüzüklerin Efendisi"), 1, {QStringLiteral("destan"), QStringLiteral("dostluk"), QStringLiteral("yolculuk")}, QStringLiteral("Orta Dünya'nın kaderini belirleyen Tek Yüzük yolculuğunun başlangıcı."));
    add(QStringLiteral("cat-earthsea-1"), QStringLiteral("Yerdeniz Büyücüsü"), QStringLiteral("Ursula K. Le Guin"), QStringLiteral("Fantastik"), 224, 1968, QStringLiteral("Yerdeniz"), 1, {QStringLiteral("denge"), QStringLiteral("büyüme"), QStringLiteral("felsefe")}, QStringLiteral("Genç büyücü Ged'in kendi gölgesiyle yüzleştiği derinlikli klasik."));
    add(QStringLiteral("cat-witcher-1"), QStringLiteral("Son Dilek"), QStringLiteral("Andrzej Sapkowski"), QStringLiteral("Fantastik"), 400, 1993, QStringLiteral("The Witcher"), 1, {QStringLiteral("mitoloji"), QStringLiteral("macera"), QStringLiteral("ahlak")}, QStringLiteral("Rivyalı Geralt'ın gri ahlak seçimleri ve masalsı canavar avları."));
    add(QStringLiteral("cat-namewind"), QStringLiteral("Rüzgarın Adı"), QStringLiteral("Patrick Rothfuss"), QStringLiteral("Fantastik"), 720, 2007, QStringLiteral("Kralkatili Güncesi"), 1, {QStringLiteral("müzik"), QStringLiteral("büyü"), QStringLiteral("hikaye")}, QStringLiteral("Efsanevi Kvothe'un kendi ağzından büyü, müzik ve trajedi dolu geçmişi."));

    // Türk Edebiyatı
    add(QStringLiteral("cat-incememed-1"), QStringLiteral("İnce Memed 1"), QStringLiteral("Yaşar Kemal"), QStringLiteral("Türk Edebiyatı"), 436, 1955, QStringLiteral("İnce Memed"), 1, {QStringLiteral("anadolu"), QStringLiteral("adalet"), QStringLiteral("destan"), QStringLiteral("toplum")}, QStringLiteral("Çukurova'da zulme karşı başkaldıran bir halk kahramanının destanı."));
    add(QStringLiteral("cat-saatleri"), QStringLiteral("Saatleri Ayarlama Enstitüsü"), QStringLiteral("Ahmet Hamdi Tanpınar"), QStringLiteral("Türk Edebiyatı"), 382, 1961, QString(), 0, {QStringLiteral("hiciv"), QStringLiteral("zaman"), QStringLiteral("toplum"), QStringLiteral("modernleşme")}, QStringLiteral("Doğu-Batı arasında kalan toplumun keskin mizah ve derin zaman felsefesiyle portresi."));
    add(QStringLiteral("cat-tutunamayanlar"), QStringLiteral("Tutunamayanlar"), QStringLiteral("Oğuz Atay"), QStringLiteral("Türk Edebiyatı"), 724, 1972, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("ironi"), QStringLiteral("birey")}, QStringLiteral("Türk edebiyatının modernist zirvesi; yabancılaşma, dostluk ve iç hesaplaşma."));
    add(QStringLiteral("cat-kurkmantolu"), QStringLiteral("Kürk Mantolu Madonna"), QStringLiteral("Sabahattin Ali"), QStringLiteral("Türk Edebiyatı"), 160, 1943, QString(), 0, {QStringLiteral("aşk"), QStringLiteral("yalnızlık"), QStringLiteral("psikoloji")}, QStringLiteral("Raif Efendi'nin Berlin'deki unutulmaz hatırası ve insan ruhunun kırılganlığı."));
    add(QStringLiteral("cat-puslukitalar"), QStringLiteral("Puslu Kıtalar Atlası"), QStringLiteral("İhsan Oktay Anar"), QStringLiteral("Türk Edebiyatı"), 238, 1995, QString(), 0, {QStringLiteral("tarih"), QStringLiteral("felsefe"), QStringLiteral("gizem"), QStringLiteral("hayal")}, QStringLiteral("17. yüzyıl İstanbul'unda düş, gerçek ve haritalar arasında büyüleyici bir serüven."));
    add(QStringLiteral("cat-anayurt"), QStringLiteral("Anayurt Oteli"), QStringLiteral("Yusuf Atılgan"), QStringLiteral("Türk Edebiyatı"), 152, 1973, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("yalnızlık"), QStringLiteral("modern")}, QStringLiteral("Zebercet'in tekdüze dünyası ve bekleyiş üzerinden ustaca psikolojik çözümleme."));

    // Dünya Klasikleri
    add(QStringLiteral("cat-sucveceza"), QStringLiteral("Suç ve Ceza"), QStringLiteral("Fyodor Dostoyevski"), QStringLiteral("Klasik"), 688, 1866, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("vicdan"), QStringLiteral("ahlak"), QStringLiteral("felsefe")}, QStringLiteral("Raskolnikov'un zihninde suç, vicdan azabı ve insan doğasının derinlikleri."));
    add(QStringLiteral("cat-karamazov"), QStringLiteral("Karamazov Kardeşler"), QStringLiteral("Fyodor Dostoyevski"), QStringLiteral("Klasik"), 840, 1880, QString(), 0, {QStringLiteral("felsefe"), QStringLiteral("aile"), QStringLiteral("ahlak"), QStringLiteral("psikoloji")}, QStringLiteral("İnanç, özgür irade ve aile çatışmaları üzerine anıtsal roman."));
    add(QStringLiteral("cat-donusum"), QStringLiteral("Dönüşüm"), QStringLiteral("Franz Kafka"), QStringLiteral("Klasik"), 104, 1915, QString(), 0, {QStringLiteral("yabancılaşma"), QStringLiteral("absürt"), QStringLiteral("psikoloji")}, QStringLiteral("Gregor Samsa'nın bir sabah dev bir böceğe dönüşmesiyle modern yabancılaşmanın simgesi."));
    add(QStringLiteral("cat-yabanci"), QStringLiteral("Yabancı"), QStringLiteral("Albert Camus"), QStringLiteral("Klasik"), 128, 1942, QString(), 0, {QStringLiteral("felsefe"), QStringLiteral("absürt"), QStringLiteral("varoluş")}, QStringLiteral("Meursault'nun kayıtsızlığı üzerinden absürt ve varoluş felsefesi."));
    add(QStringLiteral("cat-monte"), QStringLiteral("Monte Cristo Kontu"), QStringLiteral("Alexandre Dumas"), QStringLiteral("Klasik"), 1120, 1844, QString(), 0, {QStringLiteral("macera"), QStringLiteral("adalet"), QStringLiteral("tarih")}, QStringLiteral("İhanet, sabır ve kusursuz planlanmış bir adalet öyküsü."));

    // Felsefe, Psikoloji, Bilim & Tarih
    add(QStringLiteral("cat-kendime"), QStringLiteral("Kendime Düşünceler"), QStringLiteral("Marcus Aurelius"), QStringLiteral("Felsefe"), 192, 180, QString(), 0, {QStringLiteral("stoacılık"), QStringLiteral("bilgelik"), QStringLiteral("disiplin"), QStringLiteral("felsefe")}, QStringLiteral("Roma İmparatoru'nun sükûnet, erdem ve içsel dayanıklılık üzerine özel notları."));
    add(QStringLiteral("cat-anlam"), QStringLiteral("İnsanın Anlam Arayışı"), QStringLiteral("Viktor E. Frankl"), QStringLiteral("Psikoloji"), 168, 1946, QString(), 0, {QStringLiteral("anlam"), QStringLiteral("psikoloji"), QStringLiteral("dayanıklılık")}, QStringLiteral("En karanlık koşullarda bile yaşam anlamını bulma gücü üzerine logoterapi klasiği."));
    add(QStringLiteral("cat-sapiens"), QStringLiteral("Sapiens: İnsan Türünün Kısa Bir Tarihi"), QStringLiteral("Yuval Noah Harari"), QStringLiteral("Tarih"), 412, 2011, QString(), 0, {QStringLiteral("tarih"), QStringLiteral("toplum"), QStringLiteral("bilim"), QStringLiteral("evrim")}, QStringLiteral("Bilişsel devrimden modern çağa insanlığın büyük hikâyesi."));
    add(QStringLiteral("cat-cosmos"), QStringLiteral("Kozmos"), QStringLiteral("Carl Sagan"), QStringLiteral("Bilim"), 396, 1980, QString(), 0, {QStringLiteral("uzay"), QStringLiteral("bilim"), QStringLiteral("felsefe"), QStringLiteral("keşif")}, QStringLiteral("Evrenin tarihini, bilimi ve merak duygusunu şiirsel bir dille anlatan başyapıt."));
    add(QStringLiteral("cat-atomik"), QStringLiteral("Atomik Alışkanlıklar"), QStringLiteral("James Clear"), QStringLiteral("Kişisel Gelişim"), 320, 2018, QString(), 0, {QStringLiteral("disiplin"), QStringLiteral("verimlilik"), QStringLiteral("psikoloji")}, QStringLiteral("Küçük günlük alışkanlıkların bileşik etkisiyle kalıcı değişim rehberi."));
    add(QStringLiteral("cat-hizli"), QStringLiteral("Hızlı ve Yavaş Düşünme"), QStringLiteral("Daniel Kahneman"), QStringLiteral("Psikoloji"), 544, 2011, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("karar"), QStringLiteral("bilim")}, QStringLiteral("İnsan zihninin iki sistemi, bilişsel önyargılar ve karar alma mekanizmaları."));
    add(QStringLiteral("cat-gulunadi"), QStringLiteral("Gülün Adı"), QStringLiteral("Umberto Eco"), QStringLiteral("Polisiye"), 592, 1980, QString(), 0, {QStringLiteral("gizem"), QStringLiteral("tarih"), QStringLiteral("kitaplar"), QStringLiteral("felsefe")}, QStringLiteral("Ortaçağ manastır kütüphanesinde geçen entelektüel bir cinayet soruşturması."));
    add(QStringLiteral("cat-orient"), QStringLiteral("Doğu Ekspresinde Cinayet"), QStringLiteral("Agatha Christie"), QStringLiteral("Polisiye"), 256, 1934, QStringLiteral("Hercule Poirot"), 1, {QStringLiteral("gizem"), QStringLiteral("dedektif"), QStringLiteral("zeka")}, QStringLiteral("Karlar altında kalan trende Hercule Poirot'nun en ünlü zekâ sınavı."));
    add(QStringLiteral("cat-tufek"), QStringLiteral("Tüfek, Mikrop ve Çelik"), QStringLiteral("Jared Diamond"), QStringLiteral("Tarih"), 624, 1997, QString(), 0, {QStringLiteral("tarih"), QStringLiteral("coğrafya"), QStringLiteral("bilim")}, QStringLiteral("Medeniyetlerin farklı gelişim yollarını coğrafya ve biyoloji üzerinden açıklayan başyapıt."));
}

void ReadSpaceEngine::loadState()
{
    QFile f(m_dataFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    m_yearlyGoal = qBound(1, root.value(QStringLiteral("yearlyGoal")).toInt(24), 500);
    m_dailyPageGoal = qBound(5, root.value(QStringLiteral("dailyPageGoal")).toInt(30), 500);

    m_books.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("books")).toArray()) {
        const QJsonObject o = v.toObject();
        Book b;
        b.id = o.value(QStringLiteral("id")).toString();
        b.title = o.value(QStringLiteral("title")).toString();
        b.author = o.value(QStringLiteral("author")).toString();
        b.genre = o.value(QStringLiteral("genre")).toString(QStringLiteral("Genel"));
        b.totalPages = qMax(1, o.value(QStringLiteral("totalPages")).toInt(250));
        b.currentPage = qBound(0, o.value(QStringLiteral("currentPage")).toInt(0), b.totalPages);
        b.status = o.value(QStringLiteral("status")).toString(QStringLiteral("want"));
        b.favorite = o.value(QStringLiteral("favorite")).toBool(false);
        b.seriesName = o.value(QStringLiteral("seriesName")).toString();
        b.seriesOrder = o.value(QStringLiteral("seriesOrder")).toInt(0);
        b.publishYear = o.value(QStringLiteral("publishYear")).toInt(0);
        b.tags = o.value(QStringLiteral("tags")).toString();
        b.shelfName = o.value(QStringLiteral("shelfName")).toString();
        b.rating = o.value(QStringLiteral("rating")).toInt(0);
        b.pacingScore = o.value(QStringLiteral("pacingScore")).toInt(0);
        b.depthScore = o.value(QStringLiteral("depthScore")).toInt(0);
        b.styleScore = o.value(QStringLiteral("styleScore")).toInt(0);
        b.reviewText = o.value(QStringLiteral("reviewText")).toString();
        b.addedAtMs = static_cast<qint64>(o.value(QStringLiteral("addedAtMs")).toDouble());
        b.finishedAtMs = static_cast<qint64>(o.value(QStringLiteral("finishedAtMs")).toDouble());
        b.loaned = o.value(QStringLiteral("loaned")).toBool(false);
        b.loanedTo = o.value(QStringLiteral("loanedTo")).toString();
        b.loanedAtMs = static_cast<qint64>(o.value(QStringLiteral("loanedAtMs")).toDouble());
        b.loanNote = o.value(QStringLiteral("loanNote")).toString();
        if (!b.id.isEmpty() && !b.title.isEmpty()) m_books.append(b);
    }

    m_quotes.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("quotes")).toArray()) {
        const QJsonObject o = v.toObject();
        Quote q;
        q.id = o.value(QStringLiteral("id")).toString();
        q.bookId = o.value(QStringLiteral("bookId")).toString();
        q.bookTitle = o.value(QStringLiteral("bookTitle")).toString();
        q.bookAuthor = o.value(QStringLiteral("bookAuthor")).toString();
        q.pageNumber = o.value(QStringLiteral("pageNumber")).toInt(0);
        q.text = o.value(QStringLiteral("text")).toString();
        q.tags = o.value(QStringLiteral("tags")).toString();
        q.createdAtMs = static_cast<qint64>(o.value(QStringLiteral("createdAtMs")).toDouble());
        if (!q.id.isEmpty() && !q.text.isEmpty()) m_quotes.append(q);
    }

    m_logs.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("logs")).toArray()) {
        const QJsonObject o = v.toObject();
        ReadingLog l;
        l.dateIso = o.value(QStringLiteral("dateIso")).toString();
        l.pagesRead = o.value(QStringLiteral("pagesRead")).toInt(0);
        l.minutesSpent = o.value(QStringLiteral("minutesSpent")).toInt(0);
        if (!l.dateIso.isEmpty()) m_logs.append(l);
    }
}

void ReadSpaceEngine::saveState() const
{
    QJsonObject root;
    root.insert(QStringLiteral("yearlyGoal"), m_yearlyGoal);
    root.insert(QStringLiteral("dailyPageGoal"), m_dailyPageGoal);

    QJsonArray booksArr;
    for (const Book &b : m_books) {
        booksArr.append(QJsonObject{
            {QStringLiteral("id"), b.id},
            {QStringLiteral("title"), b.title},
            {QStringLiteral("author"), b.author},
            {QStringLiteral("genre"), b.genre},
            {QStringLiteral("totalPages"), b.totalPages},
            {QStringLiteral("currentPage"), b.currentPage},
            {QStringLiteral("status"), b.status},
            {QStringLiteral("favorite"), b.favorite},
            {QStringLiteral("seriesName"), b.seriesName},
            {QStringLiteral("seriesOrder"), b.seriesOrder},
            {QStringLiteral("publishYear"), b.publishYear},
            {QStringLiteral("tags"), b.tags},
            {QStringLiteral("shelfName"), b.shelfName},
            {QStringLiteral("rating"), b.rating},
            {QStringLiteral("pacingScore"), b.pacingScore},
            {QStringLiteral("depthScore"), b.depthScore},
            {QStringLiteral("styleScore"), b.styleScore},
            {QStringLiteral("reviewText"), b.reviewText},
            {QStringLiteral("addedAtMs"), static_cast<double>(b.addedAtMs)},
            {QStringLiteral("finishedAtMs"), static_cast<double>(b.finishedAtMs)},
            {QStringLiteral("loaned"), b.loaned},
            {QStringLiteral("loanedTo"), b.loanedTo},
            {QStringLiteral("loanedAtMs"), static_cast<double>(b.loanedAtMs)},
            {QStringLiteral("loanNote"), b.loanNote}
        });
    }
    root.insert(QStringLiteral("books"), booksArr);

    QJsonArray quotesArr;
    for (const Quote &q : m_quotes) {
        quotesArr.append(QJsonObject{
            {QStringLiteral("id"), q.id},
            {QStringLiteral("bookId"), q.bookId},
            {QStringLiteral("bookTitle"), q.bookTitle},
            {QStringLiteral("bookAuthor"), q.bookAuthor},
            {QStringLiteral("pageNumber"), q.pageNumber},
            {QStringLiteral("text"), q.text},
            {QStringLiteral("tags"), q.tags},
            {QStringLiteral("createdAtMs"), static_cast<double>(q.createdAtMs)}
        });
    }
    root.insert(QStringLiteral("quotes"), quotesArr);

    QJsonArray logsArr;
    for (const ReadingLog &l : m_logs) {
        logsArr.append(QJsonObject{
            {QStringLiteral("dateIso"), l.dateIso},
            {QStringLiteral("pagesRead"), l.pagesRead},
            {QStringLiteral("minutesSpent"), l.minutesSpent}
        });
    }
    root.insert(QStringLiteral("logs"), logsArr);

    QFile f(m_dataFilePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

void ReadSpaceEngine::recordReadingActivity(int pagesDelta, int minutesDelta)
{
    if (pagesDelta <= 0 && minutesDelta <= 0) return;
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    for (ReadingLog &l : m_logs) {
        if (l.dateIso == today) {
            l.pagesRead += qMax(0, pagesDelta);
            l.minutesSpent += qMax(0, minutesDelta);
            return;
        }
    }
    m_logs.append(ReadingLog{today, qMax(0, pagesDelta), qMax(0, minutesDelta)});
}

int ReadSpaceEngine::computeCurrentStreak() const
{
    QSet<QString> activeDays;
    for (const ReadingLog &l : m_logs) {
        if (l.pagesRead > 0 || l.minutesSpent > 0) {
            activeDays.insert(l.dateIso);
        }
    }
    int streak = 0;
    QDate d = QDate::currentDate();
    if (!activeDays.contains(d.toString(Qt::ISODate))) {
        d = d.addDays(-1);
    }
    while (activeDays.contains(d.toString(Qt::ISODate))) {
        ++streak;
        d = d.addDays(-1);
    }
    return streak;
}

void ReadSpaceEngine::setStatus(const QString &msg)
{
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    emit statusChanged();
}

void ReadSpaceEngine::setYearlyGoal(int books)
{
    const int clamped = qBound(1, books, 500);
    if (m_yearlyGoal == clamped) return;
    m_yearlyGoal = clamped;
    saveState();
    emit dataChanged();
}

void ReadSpaceEngine::setDailyPageGoal(int pages)
{
    const int clamped = qBound(5, pages, 500);
    if (m_dailyPageGoal == clamped) return;
    m_dailyPageGoal = clamped;
    saveState();
    emit dataChanged();
}

void ReadSpaceEngine::setLibraryStatusFilter(const QString &status)
{
    if (m_libraryStatusFilter == status) return;
    m_libraryStatusFilter = status;
    emit libraryFilterChanged();
}

void ReadSpaceEngine::setLibrarySearchQuery(const QString &q)
{
    if (m_librarySearchQuery == q) return;
    m_librarySearchQuery = q;
    emit libraryFilterChanged();
}

void ReadSpaceEngine::setQuoteSearchQuery(const QString &q)
{
    if (m_quoteSearchQuery == q) return;
    m_quoteSearchQuery = q;
    emit quotesFilterChanged();
}

QString ReadSpaceEngine::sessionElapsedText() const
{
    const int hrs = m_sessionElapsedSeconds / 3600;
    const int mins = (m_sessionElapsedSeconds % 3600) / 60;
    const int secs = m_sessionElapsedSeconds % 60;
    if (hrs > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hrs, 2, 10, QLatin1Char('0'))
            .arg(mins, 2, 10, QLatin1Char('0'))
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(mins, 2, 10, QLatin1Char('0'))
        .arg(secs, 2, 10, QLatin1Char('0'));
}

QVariantMap ReadSpaceEngine::bookToVariant(const Book &b) const
{
    const double progress = b.totalPages > 0 ? std::clamp(static_cast<double>(b.currentPage) / b.totalPages, 0.0, 1.0) : 0.0;
    const int pct = static_cast<int>(std::round(progress * 100.0));
    const int remainingPages = qMax(0, b.totalPages - b.currentPage);
    int loanedDays = 0;
    if (b.loaned && b.loanedAtMs > 0) {
        loanedDays = static_cast<int>(qMax<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - b.loanedAtMs) / 86400000LL));
    }

    return QVariantMap{
        {QStringLiteral("id"), b.id},
        {QStringLiteral("title"), b.title},
        {QStringLiteral("author"), b.author},
        {QStringLiteral("genre"), b.genre},
        {QStringLiteral("totalPages"), b.totalPages},
        {QStringLiteral("currentPage"), b.currentPage},
        {QStringLiteral("remainingPages"), remainingPages},
        {QStringLiteral("progress"), progress},
        {QStringLiteral("progressPct"), pct},
        {QStringLiteral("status"), b.status},
        {QStringLiteral("statusLabel"), statusLabelTr(b.status)},
        {QStringLiteral("favorite"), b.favorite},
        {QStringLiteral("seriesName"), b.seriesName},
        {QStringLiteral("seriesOrder"), b.seriesOrder},
        {QStringLiteral("publishYear"), b.publishYear},
        {QStringLiteral("tags"), b.tags},
        {QStringLiteral("shelfName"), b.shelfName},
        {QStringLiteral("rating"), b.rating},
        {QStringLiteral("pacingScore"), b.pacingScore},
        {QStringLiteral("depthScore"), b.depthScore},
        {QStringLiteral("styleScore"), b.styleScore},
        {QStringLiteral("reviewText"), b.reviewText},
        {QStringLiteral("loaned"), b.loaned},
        {QStringLiteral("loanedTo"), b.loanedTo},
        {QStringLiteral("loanedDays"), loanedDays},
        {QStringLiteral("loanedAtText"), b.loanedAtMs > 0 ? QDateTime::fromMSecsSinceEpoch(b.loanedAtMs).toString(QStringLiteral("dd.MM.yyyy")) : QString()},
        {QStringLiteral("loanNote"), b.loanNote}
    };
}

QVariantList ReadSpaceEngine::readingBooks() const
{
    QVariantList out;
    for (const Book &b : m_books) {
        if (b.status == QStringLiteral("reading")) {
            out.append(bookToVariant(b));
        }
    }
    return out;
}

QVariantList ReadSpaceEngine::libraryBooks() const
{
    QVariantList out;
    const QString needle = m_librarySearchQuery.trimmed().toLower();
    for (const Book &b : m_books) {
        if (m_libraryStatusFilter == QStringLiteral("Okunuyor") && b.status != QStringLiteral("reading")) continue;
        if (m_libraryStatusFilter == QStringLiteral("Okunacak") && b.status != QStringLiteral("want")) continue;
        if (m_libraryStatusFilter == QStringLiteral("Tamamlandı") && b.status != QStringLiteral("finished")) continue;
        if (m_libraryStatusFilter == QStringLiteral("Yarım Bırakıldı") && b.status != QStringLiteral("abandoned")) continue;
        if (m_libraryStatusFilter == QStringLiteral("Favoriler") && !b.favorite) continue;
        if (m_libraryStatusFilter == QStringLiteral("Ödünç Verilenler") && !b.loaned) continue;

        if (!needle.isEmpty()) {
            const bool match = b.title.toLower().contains(needle)
                || b.author.toLower().contains(needle)
                || b.genre.toLower().contains(needle)
                || b.seriesName.toLower().contains(needle)
                || b.shelfName.toLower().contains(needle)
                || b.tags.toLower().contains(needle);
            if (!match) continue;
        }
        out.append(bookToVariant(b));
    }
    return out;
}

QVariantList ReadSpaceEngine::seriesGroups() const
{
    QMap<QString, QList<Book>> groups;
    for (const Book &b : m_books) {
        if (!b.seriesName.trimmed().isEmpty()) {
            groups[b.seriesName.trimmed()].append(b);
        }
    }
    QVariantList out;
    for (auto it = groups.begin(); it != groups.end(); ++it) {
        QList<Book> list = it.value();
        std::sort(list.begin(), list.end(), [](const Book &a, const Book &b) {
            return a.seriesOrder < b.seriesOrder;
        });
        int finishedCount = 0;
        QString nextBookTitle;
        QStringList bookLabels;
        for (const Book &b : list) {
            if (b.status == QStringLiteral("finished")) {
                ++finishedCount;
            } else if (nextBookTitle.isEmpty()) {
                nextBookTitle = b.title;
            }
            bookLabels << QStringLiteral("#%1 %2 (%3)").arg(b.seriesOrder > 0 ? b.seriesOrder : 1).arg(b.title, statusLabelTr(b.status));
        }
        out.append(QVariantMap{
            {QStringLiteral("seriesName"), it.key()},
            {QStringLiteral("totalCount"), list.size()},
            {QStringLiteral("finishedCount"), finishedCount},
            {QStringLiteral("progress"), list.isEmpty() ? 0.0 : static_cast<double>(finishedCount) / list.size()},
            {QStringLiteral("nextBook"), nextBookTitle.isEmpty() ? QStringLiteral("Seri tamamlandı!") : nextBookTitle},
            {QStringLiteral("booksSummary"), bookLabels.join(QStringLiteral(" • "))}
        });
    }
    return out;
}

QVariantList ReadSpaceEngine::loanedBooks() const
{
    QVariantList out;
    for (const Book &b : m_books) {
        if (b.loaned) {
            out.append(bookToVariant(b));
        }
    }
    return out;
}

QVariantList ReadSpaceEngine::quotes() const
{
    QVariantList out;
    const QString needle = m_quoteSearchQuery.trimmed().toLower();
    for (const Quote &q : m_quotes) {
        if (!needle.isEmpty()) {
            const bool match = q.text.toLower().contains(needle)
                || q.bookTitle.toLower().contains(needle)
                || q.bookAuthor.toLower().contains(needle)
                || q.tags.toLower().contains(needle);
            if (!match) continue;
        }
        out.append(QVariantMap{
            {QStringLiteral("id"), q.id},
            {QStringLiteral("bookId"), q.bookId},
            {QStringLiteral("bookTitle"), q.bookTitle},
            {QStringLiteral("bookAuthor"), q.bookAuthor},
            {QStringLiteral("pageNumber"), q.pageNumber},
            {QStringLiteral("text"), q.text},
            {QStringLiteral("tags"), q.tags},
            {QStringLiteral("dateText"), QDateTime::fromMSecsSinceEpoch(q.createdAtMs).toString(QStringLiteral("dd.MM.yyyy"))}
        });
    }
    return out;
}

QVariantMap ReadSpaceEngine::readingDna() const
{
    QMap<QString, int> genreScore;
    QMap<QString, int> authorScore;
    int totalPagesSum = 0;
    int countedBooks = 0;

    for (const Book &b : m_books) {
        if (b.status == QStringLiteral("abandoned")) continue;
        const int weight = (b.rating >= 4 ? b.rating * 2 : (b.status == QStringLiteral("finished") ? 4 : 2))
            + (b.favorite ? 4 : 0);
        if (!b.genre.trimmed().isEmpty()) {
            genreScore[b.genre.trimmed()] += weight;
        }
        if (!b.author.trimmed().isEmpty()) {
            authorScore[b.author.trimmed()] += weight;
        }
        totalPagesSum += b.totalPages;
        ++countedBooks;
    }

    auto topKeys = [](const QMap<QString, int> &m, int limit) -> QStringList {
        QList<QPair<QString, int>> items;
        for (auto it = m.begin(); it != m.end(); ++it) items.append({it.key(), it.value()});
        std::sort(items.begin(), items.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
        QStringList res;
        for (int i = 0; i < qMin(limit, items.size()); ++i) res << items.at(i).first;
        return res;
    };

    const QStringList topGenres = topKeys(genreScore, 3);
    const QStringList topAuthors = topKeys(authorScore, 3);
    const int avgPages = countedBooks > 0 ? (totalPagesSum / countedBooks) : 320;
    QString paceProfile = QStringLiteral("Dengeli Okur (250–450 sayfa)");
    if (avgPages < 250) paceProfile = QStringLiteral("Kısa & Yoğun Eserler (<250 sayfa)");
    else if (avgPages > 450) paceProfile = QStringLiteral("Epik & Uzun Soluklu Okur (450+ sayfa)");

    return QVariantMap{
        {QStringLiteral("topGenres"), topGenres.isEmpty() ? QStringLiteral("Henüz veri yok — kitap ekleyip puanla") : topGenres.join(QStringLiteral(", "))},
        {QStringLiteral("topAuthors"), topAuthors.isEmpty() ? QStringLiteral("Henüz favori yazar oluşmadı") : topAuthors.join(QStringLiteral(", "))},
        {QStringLiteral("avgPages"), avgPages},
        {QStringLiteral("paceProfile"), paceProfile},
        {QStringLiteral("hasProfile"), countedBooks > 0}
    };
}

QVariantList ReadSpaceEngine::recommendations() const
{
    QSet<QString> ownedTitles;
    QMap<QString, int> genreWeights;
    QMap<QString, int> authorWeights;
    QMap<QString, int> themeWeights;
    QSet<QString> activeSeries;
    int totalPages = 0;
    int bookCount = 0;

    for (const Book &b : m_books) {
        ownedTitles.insert(normalizeKey(b.title));
        if (b.status == QStringLiteral("abandoned")) continue;
        const int w = (b.rating >= 4 ? b.rating * 3 : (b.status == QStringLiteral("finished") ? 5 : 2))
            + (b.favorite ? 5 : 0);
        genreWeights[normalizeKey(b.genre)] += w;
        authorWeights[normalizeKey(b.author)] += w;
        if (!b.seriesName.trimmed().isEmpty()) {
            activeSeries.insert(normalizeKey(b.seriesName));
        }
        for (const QString &t : b.tags.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            themeWeights[normalizeKey(t)] += w;
        }
        totalPages += b.totalPages;
        ++bookCount;
    }

    const int avgPages = bookCount > 0 ? (totalPages / bookCount) : 340;

    struct ScoredRec {
        CatalogBook book;
        int score = 0;
        QString reason;
    };
    QList<ScoredRec> scored;

    for (const CatalogBook &cb : m_catalog) {
        if (ownedTitles.contains(normalizeKey(cb.title))) continue;

        int score = 45;
        QStringList reasons;

        if (!cb.seriesName.isEmpty() && activeSeries.contains(normalizeKey(cb.seriesName))) {
            score += 42;
            reasons << QStringLiteral("Okuduğun '%1' serisinin devamı").arg(cb.seriesName);
        }
        if (authorWeights.value(normalizeKey(cb.author), 0) > 0) {
            score += 34;
            reasons << QStringLiteral("Sevdiğin yazar %1 kaleminden").arg(cb.author);
        }
        if (genreWeights.value(normalizeKey(cb.genre), 0) > 0) {
            score += qMin(28, 12 + genreWeights.value(normalizeKey(cb.genre)));
            reasons << QStringLiteral("İlgi duyduğun '%1' türünde").arg(cb.genre);
        }
        int themeHits = 0;
        for (const QString &th : cb.themes) {
            if (themeWeights.value(normalizeKey(th), 0) > 0) {
                score += 10;
                ++themeHits;
            }
        }
        if (themeHits > 0) {
            reasons << QStringLiteral("%1 ortak tema eşleşmesi").arg(themeHits);
        }
        if (std::abs(cb.totalPages - avgPages) <= 120) {
            score += 6;
        }

        if (reasons.isEmpty()) {
            reasons << QStringLiteral("Zethropol Editör Seçkisi • %1 klasiği").arg(cb.genre);
        }
        scored.append(ScoredRec{cb, qBound(55, score, 99), reasons.join(QStringLiteral(" • "))});
    }

    std::sort(scored.begin(), scored.end(), [](const ScoredRec &a, const ScoredRec &b) {
        return a.score > b.score;
    });

    QVariantList out;
    const int limit = qMin(10, scored.size());
    for (int i = 0; i < limit; ++i) {
        const ScoredRec &sr = scored.at(i);
        out.append(QVariantMap{
            {QStringLiteral("id"), sr.book.id},
            {QStringLiteral("title"), sr.book.title},
            {QStringLiteral("author"), sr.book.author},
            {QStringLiteral("genre"), sr.book.genre},
            {QStringLiteral("totalPages"), sr.book.totalPages},
            {QStringLiteral("publishYear"), sr.book.publishYear},
            {QStringLiteral("seriesName"), sr.book.seriesName},
            {QStringLiteral("matchPct"), sr.score},
            {QStringLiteral("reason"), sr.reason},
            {QStringLiteral("pitch"), sr.book.pitch}
        });
    }
    return out;
}

QVariantMap ReadSpaceEngine::stats() const
{
    int finishedTotal = 0;
    int finishedThisYear = 0;
    int readingCount = 0;
    int wantCount = 0;
    int totalPagesRead = 0;
    int loanedCount = 0;
    const int curYear = QDate::currentDate().year();

    QMap<QString, int> genreCounts;
    for (const Book &b : m_books) {
        if (b.loaned) ++loanedCount;
        if (b.status == QStringLiteral("reading")) {
            ++readingCount;
            totalPagesRead += b.currentPage;
        } else if (b.status == QStringLiteral("want")) {
            ++wantCount;
        } else if (b.status == QStringLiteral("finished")) {
            ++finishedTotal;
            totalPagesRead += b.totalPages;
            if (b.finishedAtMs > 0 && QDateTime::fromMSecsSinceEpoch(b.finishedAtMs).date().year() == curYear) {
                ++finishedThisYear;
            }
        }
        genreCounts[b.genre.isEmpty() ? QStringLiteral("Genel") : b.genre] += 1;
    }

    int loggedPages = 0;
    int loggedMinutes = 0;
    int todayPages = 0;
    const QString todayIso = QDate::currentDate().toString(Qt::ISODate);
    for (const ReadingLog &l : m_logs) {
        loggedPages += l.pagesRead;
        loggedMinutes += l.minutesSpent;
        if (l.dateIso == todayIso) todayPages += l.pagesRead;
    }

    const double pagesPerHour = loggedMinutes >= 5 ? std::round((loggedPages * 60.0 / loggedMinutes) * 10.0) / 10.0 : 0.0;
    QVariantList genreBreakdown;
    const int totalBooks = qMax(1, m_books.size());
    for (auto it = genreCounts.begin(); it != genreCounts.end(); ++it) {
        genreBreakdown.append(QVariantMap{
            {QStringLiteral("genre"), it.key()},
            {QStringLiteral("count"), it.value()},
            {QStringLiteral("ratio"), static_cast<double>(it.value()) / totalBooks}
        });
    }

    return QVariantMap{
        {QStringLiteral("totalBooks"), m_books.size()},
        {QStringLiteral("readingCount"), readingCount},
        {QStringLiteral("wantCount"), wantCount},
        {QStringLiteral("finishedTotal"), finishedTotal},
        {QStringLiteral("finishedThisYear"), finishedThisYear},
        {QStringLiteral("yearlyGoal"), m_yearlyGoal},
        {QStringLiteral("yearlyGoalProgress"), std::clamp(static_cast<double>(finishedThisYear) / qMax(1, m_yearlyGoal), 0.0, 1.0)},
        {QStringLiteral("todayPages"), todayPages},
        {QStringLiteral("dailyPageGoal"), m_dailyPageGoal},
        {QStringLiteral("dailyGoalProgress"), std::clamp(static_cast<double>(todayPages) / qMax(1, m_dailyPageGoal), 0.0, 1.0)},
        {QStringLiteral("totalPagesRead"), totalPagesRead},
        {QStringLiteral("pagesPerHour"), pagesPerHour},
        {QStringLiteral("streakDays"), computeCurrentStreak()},
        {QStringLiteral("quoteCount"), m_quotes.size()},
        {QStringLiteral("loanedCount"), loanedCount},
        {QStringLiteral("genreBreakdown"), genreBreakdown}
    };
}

QString ReadSpaceEngine::addBook(const QString &title,
                                 const QString &author,
                                 const QString &genre,
                                 int totalPages,
                                 const QString &status,
                                 const QString &seriesName,
                                 int seriesOrder,
                                 int publishYear,
                                 const QString &tags,
                                 const QString &shelfName)
{
    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) {
        setStatus(QStringLiteral("Kitap adı boş olamaz."));
        return {};
    }

    Book b;
    b.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    b.title = cleanTitle;
    b.author = author.trimmed().isEmpty() ? QStringLiteral("Bilinmeyen Yazar") : author.trimmed();
    b.genre = genre.trimmed().isEmpty() ? QStringLiteral("Genel") : genre.trimmed();
    b.totalPages = qBound(1, totalPages, 10000);
    b.status = (status == QStringLiteral("reading") || status == QStringLiteral("finished") || status == QStringLiteral("abandoned"))
        ? status
        : QStringLiteral("want");
    b.currentPage = (b.status == QStringLiteral("finished")) ? b.totalPages : 0;
    b.seriesName = seriesName.trimmed();
    b.seriesOrder = qMax(0, seriesOrder);
    b.publishYear = qMax(0, publishYear);
    b.tags = tags.trimmed();
    b.shelfName = shelfName.trimmed();
    b.addedAtMs = QDateTime::currentMSecsSinceEpoch();
    if (b.status == QStringLiteral("finished")) {
        b.finishedAtMs = b.addedAtMs;
    }

    m_books.prepend(b);
    saveState();
    setStatus(QStringLiteral("Kitaplığa eklendi: %1").arg(b.title));
    emit dataChanged();
    emit libraryFilterChanged();
    return b.id;
}

bool ReadSpaceEngine::updateBook(const QString &bookId,
                                 const QString &title,
                                 const QString &author,
                                 const QString &genre,
                                 int totalPages,
                                 int currentPage,
                                 const QString &status,
                                 const QString &seriesName,
                                 int seriesOrder,
                                 int publishYear,
                                 const QString &tags,
                                 const QString &shelfName)
{
    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) {
        setStatus(QStringLiteral("Kitap adı boş olamaz."));
        return false;
    }

    for (Book &b : m_books) {
        if (b.id != bookId) continue;

        b.title = cleanTitle;
        b.author = author.trimmed().isEmpty() ? QStringLiteral("Bilinmeyen Yazar") : author.trimmed();
        b.genre = genre.trimmed().isEmpty() ? QStringLiteral("Genel") : genre.trimmed();
        b.totalPages = qBound(1, totalPages, 10000);
        b.status = (status == QStringLiteral("reading") || status == QStringLiteral("finished") || status == QStringLiteral("abandoned"))
            ? status
            : QStringLiteral("want");
        b.currentPage = qBound(0, currentPage, b.totalPages);
        if (b.status == QStringLiteral("finished")) {
            if (b.currentPage == 0) b.currentPage = b.totalPages;
            if (b.finishedAtMs == 0) b.finishedAtMs = QDateTime::currentMSecsSinceEpoch();
        }
        b.seriesName = seriesName.trimmed();
        b.seriesOrder = qMax(0, seriesOrder);
        if (publishYear >= 0) b.publishYear = publishYear;
        b.tags = tags.trimmed();
        b.shelfName = shelfName.trimmed();

        bool quotesUpdated = false;
        for (Quote &q : m_quotes) {
            if (q.bookId == b.id) {
                q.bookTitle = b.title;
                q.bookAuthor = b.author;
                quotesUpdated = true;
            }
        }

        saveState();
        setStatus(QStringLiteral("Kitap güncellendi: %1").arg(b.title));
        emit dataChanged();
        emit libraryFilterChanged();
        if (quotesUpdated) emit quotesFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::updateProgress(const QString &bookId, int currentPage)
{
    for (Book &b : m_books) {
        if (b.id != bookId) continue;
        const int clamped = qBound(0, currentPage, b.totalPages);
        const int delta = clamped - b.currentPage;
        b.currentPage = clamped;
        if (delta > 0) {
            recordReadingActivity(delta, 0);
        }
        if (b.currentPage >= b.totalPages) {
            b.status = QStringLiteral("finished");
            b.finishedAtMs = QDateTime::currentMSecsSinceEpoch();
            setStatus(QStringLiteral("Tebrikler! Kitap tamamlandı: %1").arg(b.title));
        } else if (b.currentPage > 0 && b.status == QStringLiteral("want")) {
            b.status = QStringLiteral("reading");
        }
        saveState();
        emit dataChanged();
        emit libraryFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::advancePages(const QString &bookId, int deltaPages)
{
    for (const Book &b : m_books) {
        if (b.id == bookId) {
            return updateProgress(bookId, b.currentPage + deltaPages);
        }
    }
    return false;
}

bool ReadSpaceEngine::setBookStatus(const QString &bookId, const QString &status)
{
    for (Book &b : m_books) {
        if (b.id != bookId) continue;
        b.status = status;
        if (status == QStringLiteral("finished")) {
            b.currentPage = b.totalPages;
            b.finishedAtMs = QDateTime::currentMSecsSinceEpoch();
        }
        saveState();
        emit dataChanged();
        emit libraryFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::toggleFavorite(const QString &bookId)
{
    for (Book &b : m_books) {
        if (b.id != bookId) continue;
        b.favorite = !b.favorite;
        saveState();
        emit dataChanged();
        emit libraryFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::reviewBook(const QString &bookId,
                                 int rating,
                                 int pacingScore,
                                 int depthScore,
                                 int styleScore,
                                 const QString &reviewText)
{
    for (Book &b : m_books) {
        if (b.id != bookId) continue;
        b.rating = qBound(1, rating, 5);
        b.pacingScore = qBound(0, pacingScore, 5);
        b.depthScore = qBound(0, depthScore, 5);
        b.styleScore = qBound(0, styleScore, 5);
        b.reviewText = reviewText.trimmed();
        saveState();
        setStatus(QStringLiteral("Değerlendirme kaydedildi (%1 • %2★).").arg(b.title).arg(b.rating));
        emit dataChanged();
        emit libraryFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::deleteBook(const QString &bookId)
{
    for (int i = 0; i < m_books.size(); ++i) {
        if (m_books.at(i).id == bookId) {
            m_books.removeAt(i);
            saveState();
            emit dataChanged();
            emit libraryFilterChanged();
            return true;
        }
    }
    return false;
}

bool ReadSpaceEngine::lendBook(const QString &bookId, const QString &borrowerName, const QString &note)
{
    const QString who = borrowerName.trimmed();
    if (who.isEmpty()) {
        setStatus(QStringLiteral("Ödünç verilen kişi adı boş olamaz."));
        return false;
    }
    for (Book &b : m_books) {
        if (b.id != bookId) continue;
        b.loaned = true;
        b.loanedTo = who;
        b.loanedAtMs = QDateTime::currentMSecsSinceEpoch();
        b.loanNote = note.trimmed();
        saveState();
        setStatus(QStringLiteral("'%1' kitabı %2 kişisine ödünç verildi.").arg(b.title, who));
        emit dataChanged();
        emit libraryFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::returnBook(const QString &bookId)
{
    for (Book &b : m_books) {
        if (b.id != bookId) continue;
        const QString who = b.loanedTo;
        b.loaned = false;
        b.loanedTo.clear();
        b.loanedAtMs = 0;
        b.loanNote.clear();
        saveState();
        setStatus(QStringLiteral("'%1' kitabı %2 kişisinden teslim alındı.").arg(b.title, who));
        emit dataChanged();
        emit libraryFilterChanged();
        return true;
    }
    return false;
}

bool ReadSpaceEngine::startSession(const QString &bookId)
{
    if (bookId.trimmed().isEmpty()) return false;
    m_sessionBookId = bookId;
    m_sessionElapsedSeconds = 0;
    m_sessionRunning = true;
    m_sessionTimer.start();
    setStatus(QStringLiteral("Okuma oturumu başlatıldı."));
    emit sessionChanged();
    return true;
}

void ReadSpaceEngine::toggleSessionPause()
{
    if (m_sessionBookId.isEmpty()) return;
    m_sessionRunning = !m_sessionRunning;
    if (m_sessionRunning) m_sessionTimer.start();
    else m_sessionTimer.stop();
    emit sessionChanged();
}

bool ReadSpaceEngine::finishSession(int pagesRead)
{
    if (m_sessionBookId.isEmpty()) return false;
    m_sessionTimer.stop();
    const int mins = qMax(1, static_cast<int>(std::round(m_sessionElapsedSeconds / 60.0)));
    const QString targetId = m_sessionBookId;
    m_sessionRunning = false;
    m_sessionBookId.clear();
    m_sessionElapsedSeconds = 0;
    emit sessionChanged();

    recordReadingActivity(0, mins);
    if (pagesRead > 0) {
        advancePages(targetId, pagesRead);
    } else {
        saveState();
        emit dataChanged();
    }
    setStatus(QStringLiteral("Okuma oturumu kaydedildi (%1 dk, %2 sayfa).").arg(mins).arg(qMax(0, pagesRead)));
    return true;
}

void ReadSpaceEngine::cancelSession()
{
    m_sessionTimer.stop();
    m_sessionRunning = false;
    m_sessionBookId.clear();
    m_sessionElapsedSeconds = 0;
    emit sessionChanged();
}

QString ReadSpaceEngine::addQuote(const QString &bookId, int pageNumber, const QString &text, const QString &tags)
{
    const QString cleanText = text.trimmed();
    if (cleanText.isEmpty()) {
        setStatus(QStringLiteral("Alıntı metni boş olamaz."));
        return {};
    }
    QString title = QStringLiteral("Genel Not");
    QString author;
    for (const Book &b : m_books) {
        if (b.id == bookId) {
            title = b.title;
            author = b.author;
            break;
        }
    }
    Quote q;
    q.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    q.bookId = bookId;
    q.bookTitle = title;
    q.bookAuthor = author;
    q.pageNumber = qMax(0, pageNumber);
    q.text = cleanText;
    q.tags = tags.trimmed();
    q.createdAtMs = QDateTime::currentMSecsSinceEpoch();
    m_quotes.prepend(q);
    saveState();
    setStatus(QStringLiteral("Alıntı kaydedildi (%1).").arg(title));
    emit dataChanged();
    emit quotesFilterChanged();
    return q.id;
}

bool ReadSpaceEngine::deleteQuote(const QString &quoteId)
{
    for (int i = 0; i < m_quotes.size(); ++i) {
        if (m_quotes.at(i).id == quoteId) {
            m_quotes.removeAt(i);
            saveState();
            emit dataChanged();
            emit quotesFilterChanged();
            return true;
        }
    }
    return false;
}

void ReadSpaceEngine::copyTextToClipboard(const QString &text)
{
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        setStatus(QStringLiteral("Alıntı panoya kopyalandı."));
    }
}

QString ReadSpaceEngine::addCatalogRecommendation(const QString &catalogId, const QString &status)
{
    for (const CatalogBook &cb : m_catalog) {
        if (cb.id == catalogId) {
            return addBook(cb.title, cb.author, cb.genre, cb.totalPages, status,
                           cb.seriesName, cb.seriesOrder, cb.publishYear,
                           cb.themes.join(QStringLiteral(", ")));
        }
    }
    return {};
}

QVariantList ReadSpaceEngine::parseOpenLibraryResponse(const QByteArray &jsonBytes)
{
    QVariantList out;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) return out;

    const QJsonArray docs = doc.object().value(QStringLiteral("docs")).toArray();
    for (const QJsonValue &v : docs) {
        const QJsonObject o = v.toObject();
        const QString title = o.value(QStringLiteral("title")).toString().trimmed();
        if (title.isEmpty()) continue;

        QString author = QStringLiteral("Bilinmeyen Yazar");
        const QJsonArray authors = o.value(QStringLiteral("author_name")).toArray();
        if (!authors.isEmpty()) author = authors.first().toString().trimmed();

        const int pages = o.value(QStringLiteral("number_of_pages_median")).toInt(300);
        const int year = o.value(QStringLiteral("first_publish_year")).toInt(0);
        QString genre = QStringLiteral("Genel");
        const QJsonArray subjects = o.value(QStringLiteral("subject")).toArray();
        if (!subjects.isEmpty()) genre = subjects.first().toString().left(28);

        out.append(QVariantMap{
            {QStringLiteral("title"), title},
            {QStringLiteral("author"), author},
            {QStringLiteral("genre"), genre},
            {QStringLiteral("totalPages"), qBound(30, pages, 3000)},
            {QStringLiteral("publishYear"), year}
        });
        if (out.size() >= 12) break;
    }
    return out;
}

void ReadSpaceEngine::searchOnlineBooks(const QString &query)
{
    const QString q = query.trimmed();
    if (q.isEmpty()) {
        setStatus(QStringLiteral("Aranacak kitap adı, yazar veya ISBN girin."));
        return;
    }
    m_onlineSearchBusy = true;
    m_onlineResults.clear();
    emit onlineSearchChanged();
    setStatus(QStringLiteral("Open Library'de aranıyor: %1").arg(q));

    QUrl url(QStringLiteral("https://openlibrary.org/search.json"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), q);
    uq.addQueryItem(QStringLiteral("limit"), QStringLiteral("12"));
    url.setQuery(uq);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolReadSpace/0.1 (+https://zethropol.org)"));

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_onlineSearchBusy = false;
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(QStringLiteral("Çevrimiçi arama başarısız: %1").arg(reply->errorString()));
            emit onlineSearchChanged();
            return;
        }
        m_onlineResults = parseOpenLibraryResponse(reply->read(2 * 1024 * 1024));
        setStatus(m_onlineResults.isEmpty()
                      ? QStringLiteral("Sonuç bulunamadı.")
                      : QStringLiteral("%1 kitap bulundu.").arg(m_onlineResults.size()));
        emit onlineSearchChanged();
    });
}

QString ReadSpaceEngine::addOnlineResultToLibrary(int index, const QString &status)
{
    if (index < 0 || index >= m_onlineResults.size()) return {};
    const QVariantMap item = m_onlineResults.at(index).toMap();
    return addBook(item.value(QStringLiteral("title")).toString(),
                   item.value(QStringLiteral("author")).toString(),
                   item.value(QStringLiteral("genre")).toString(),
                   item.value(QStringLiteral("totalPages"), 300).toInt(),
                   status,
                   QString(), 0,
                   item.value(QStringLiteral("publishYear"), 0).toInt());
}

bool ReadSpaceEngine::exportLibraryJson(const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    QFile src(m_dataFilePath);
    if (!src.open(QIODevice::ReadOnly)) return false;
    QFile dst(path);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    dst.write(src.readAll());
    return true;
}

int ReadSpaceEngine::importLibraryJson(const QString &filePathOrUrl)
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return 0;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return 0;

    int imported = 0;
    QSet<QString> existing;
    for (const Book &b : m_books) existing.insert(normalizeKey(b.title));

    for (const QJsonValue &v : doc.object().value(QStringLiteral("books")).toArray()) {
        const QJsonObject o = v.toObject();
        const QString t = o.value(QStringLiteral("title")).toString().trimmed();
        if (t.isEmpty() || existing.contains(normalizeKey(t))) continue;
        addBook(t,
                o.value(QStringLiteral("author")).toString(),
                o.value(QStringLiteral("genre")).toString(),
                o.value(QStringLiteral("totalPages")).toInt(250),
                o.value(QStringLiteral("status")).toString(QStringLiteral("want")),
                o.value(QStringLiteral("seriesName")).toString(),
                o.value(QStringLiteral("seriesOrder")).toInt(0),
                o.value(QStringLiteral("publishYear")).toInt(0),
                o.value(QStringLiteral("tags")).toString(),
                o.value(QStringLiteral("shelfName")).toString());
        existing.insert(normalizeKey(t));
        ++imported;
    }
    return imported;
}
