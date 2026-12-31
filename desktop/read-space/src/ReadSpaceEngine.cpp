#include "ReadSpaceEngine.h"

#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMap>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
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
                   int pages, int year, const QString &series, int order, const QStringList &themes,
                   const QString &pitch, const QString &blurb) {
        m_catalog.append(CatalogBook{id, title, author, genre, pages, year, series, order, themes, pitch, blurb});
    };

    // Bilim Kurgu & Distopya
    add(QStringLiteral("cat-dune-1"), QStringLiteral("Dune"), QStringLiteral("Frank Herbert"), QStringLiteral("Bilim Kurgu"), 712, 1965, QStringLiteral("Dune"), 1, {QStringLiteral("ekoloji"), QStringLiteral("siyaset"), QStringLiteral("destan"), QStringLiteral("uzay")},
        QStringLiteral("Çöl gezegeni Arrakis'te baharat uğruna yürütülen hanedan savaşları, ekoloji ve Paul Atreides'in kader yolculuğu."),
        QStringLiteral("\"Yüzüklerin Efendisi dışında hiçbir eserle kıyaslanamaz.\" — Arthur C. Clarke"));
    add(QStringLiteral("cat-dune-2"), QStringLiteral("Dune Mesihi"), QStringLiteral("Frank Herbert"), QStringLiteral("Bilim Kurgu"), 352, 1969, QStringLiteral("Dune"), 2, {QStringLiteral("siyaset"), QStringLiteral("felsefe"), QStringLiteral("uzay")},
        QStringLiteral("Paul Muad'Dib'in imparatorluk tahtına çıktıktan sonra iktidar, dinî fanatizm ve kehanet yüküyle yüzleşmesi."),
        QStringLiteral("\"İktidar mitini içeriden yıkan cesur ve sarsıcı bir devam romanı.\" — Brian Herbert"));
    add(QStringLiteral("cat-foundation-1"), QStringLiteral("Vakıf"), QStringLiteral("Isaac Asimov"), QStringLiteral("Bilim Kurgu"), 296, 1951, QStringLiteral("Vakıf"), 1, {QStringLiteral("imparatorluk"), QStringLiteral("bilim"), QStringLiteral("strateji"), QStringLiteral("uzay")},
        QStringLiteral("Matematikçi Hari Seldon'un psikotarih bilimiyle çöken Galaktik İmparatorluğun karanlık çağını kısaltma mücadelesi."),
        QStringLiteral("\"Modern bilim kurgunun entelektüel temel taşı; tüm zamanların en iyi serisi.\" — Hugo Ödülü Jürisi"));
    add(QStringLiteral("cat-foundation-2"), QStringLiteral("Vakıf ve İmparatorluk"), QStringLiteral("Isaac Asimov"), QStringLiteral("Bilim Kurgu"), 312, 1952, QStringLiteral("Vakıf"), 2, {QStringLiteral("imparatorluk"), QStringLiteral("strateji"), QStringLiteral("uzay")},
        QStringLiteral("Vakıf'ın önce İmparatorluk generalleri, ardından Seldon Planı'nı bozan gizemli mutant Katır'a karşı sınavı."),
        QStringLiteral("\"Asimov'un zekâ dolu kurgusu her sayfada okuru ters köşeye yatırıyor.\" — Carl Sagan"));
    add(QStringLiteral("cat-dispossessed"), QStringLiteral("Mülksüzler"), QStringLiteral("Ursula K. Le Guin"), QStringLiteral("Bilim Kurgu"), 344, 1974, QStringLiteral("Hainish"), 1, {QStringLiteral("felsefe"), QStringLiteral("toplum"), QStringLiteral("ütopya"), QStringLiteral("bilim")},
        QStringLiteral("Fizikçi Shevek'in mülkiyetsiz Anarres ile kapitalist Urras arasında özgürlük, duvarlar ve zamanı sorgulayan yolculuğu."),
        QStringLiteral("\"Bilim kurgunun edebiyatla en yüksek düzeyde buluştuğu anıtsal bir başyapıt.\" — Margaret Atwood"));
    add(QStringLiteral("cat-lefthand"), QStringLiteral("Karanlığın Sol Eli"), QStringLiteral("Ursula K. Le Guin"), QStringLiteral("Bilim Kurgu"), 304, 1969, QStringLiteral("Hainish"), 2, {QStringLiteral("toplum"), QStringLiteral("felsefe"), QStringLiteral("keşif")},
        QStringLiteral("Kış gezegeni Gethen'e gönderilen elçi Genly Ai'nin buzullar arasında önyargı, dostluk ve diplomasi sınavı."),
        QStringLiteral("\"Hem Hugo hem Nebula ödüllü; türünün sınırlarını sonsuza dek genişleten bir klasik.\" — Harold Bloom"));
    add(QStringLiteral("cat-3body"), QStringLiteral("Üç Cisim Problemi"), QStringLiteral("Cixin Liu"), QStringLiteral("Bilim Kurgu"), 416, 2008, QStringLiteral("Dünya'nın Geçmişi"), 1, {QStringLiteral("fizik"), QStringLiteral("uzay"), QStringLiteral("gizem"), QStringLiteral("bilim")},
        QStringLiteral("Kültür Devrimi'nden günümüze uzanan gizli bir uzay sinyali, sanal gerçeklik oyunu ve yaklaşan yıldızlararası temas."),
        QStringLiteral("\"Son derece yaratıcı, kapsamı devasa ve elden bırakılamayan bir başyapıt.\" — Barack Obama"));
    add(QStringLiteral("cat-hailmary"), QStringLiteral("Kurtuluş Projesi"), QStringLiteral("Andy Weir"), QStringLiteral("Bilim Kurgu"), 496, 2021, QString(), 0, {QStringLiteral("bilim"), QStringLiteral("uzay"), QStringLiteral("hayatta kalma"), QStringLiteral("dostluk")},
        QStringLiteral("Hafızasını kaybetmiş halde milyonlarca kilometre uzakta uyanan bir bilim insanının Güneş'i ve Dünya'yı kurtarma çabası."),
        QStringLiteral("\"Marslı kadar sürükleyici, üstelik çok daha dokunaklı ve zekice.\" — George R.R. Martin"));
    add(QStringLiteral("cat-1984"), QStringLiteral("1984"), QStringLiteral("George Orwell"), QStringLiteral("Distopya"), 352, 1949, QString(), 0, {QStringLiteral("gözetim"), QStringLiteral("siyaset"), QStringLiteral("özgürlük"), QStringLiteral("toplum")},
        QStringLiteral("Büyük Birader'in her an izlediği Okyanusya'da Winston Smith'in hakikat, hafıza ve bireysel özgürlük direnişi."),
        QStringLiteral("\"Yirminci yüzyılın en çarpıcı ve hâlâ en güncel politik uyarısı.\" — Aldous Huxley"));
    add(QStringLiteral("cat-bnw"), QStringLiteral("Cesur Yeni Dünya"), QStringLiteral("Aldous Huxley"), QStringLiteral("Distopya"), 312, 1932, QString(), 0, {QStringLiteral("toplum"), QStringLiteral("teknoloji"), QStringLiteral("özgürlük"), QStringLiteral("felsefe")},
        QStringLiteral("Genetik mühendislik, soma hapları ve koşullandırılmış hazlarla yönetilen dünyada birey kalabilmenin bedeli."),
        QStringLiteral("\"Korktuğumuzdan değil, sevdiğimiz şeylerden dolayı özgürlüğümüzü nasıl kaybedeceğimizi anlatan kehanet.\" — Neil Postman"));
    add(QStringLiteral("cat-f451"), QStringLiteral("Fahrenheit 451"), QStringLiteral("Ray Bradbury"), QStringLiteral("Distopya"), 208, 1953, QString(), 0, {QStringLiteral("kitaplar"), QStringLiteral("sansür"), QStringLiteral("özgürlük"), QStringLiteral("toplum")},
        QStringLiteral("İtfaiyecilerin yangın söndürmek yerine kitap yaktığı bir gelecekte Guy Montag'ın uyanışı ve düşüncenin direnişi."),
        QStringLiteral("\"Kitaplara ve özgür düşünceye yazılmış en tutkulu aşk mektubu.\" — Neil Gaiman"));
    add(QStringLiteral("cat-solaris"), QStringLiteral("Solaris"), QStringLiteral("Stanislaw Lem"), QStringLiteral("Bilim Kurgu"), 248, 1961, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("uzay"), QStringLiteral("felsefe"), QStringLiteral("gizem")},
        QStringLiteral("Düşünen gizemli bir okyanus gezegeninin yörüngesindeki istasyonda bilim insanlarının kendi anıları ve bilinçaltıyla yüzleşmesi."),
        QStringLiteral("\"İnsan zihninin sınırlarını sorgulayan benzersiz bir felsefi başyapıt.\" — Andrei Tarkovsky"));

    // Fantastik
    add(QStringLiteral("cat-lotr-1"), QStringLiteral("Yüzük Kardeşliği"), QStringLiteral("J.R.R. Tolkien"), QStringLiteral("Fantastik"), 496, 1954, QStringLiteral("Yüzüklerin Efendisi"), 1, {QStringLiteral("destan"), QStringLiteral("dostluk"), QStringLiteral("yolculuk")},
        QStringLiteral("Shire'dan yola çıkan Frodo ve Yüzük Kardeşliği'nin Karanlık Lord Sauron'un Tek Yüzük'ünü yok etme destanı."),
        QStringLiteral("\"İngilizce konuşan dünya ikiye ayrılır: Yüzüklerin Efendisi'ni okuyanlar ve okuyacak olanlar.\" — Sunday Times"));
    add(QStringLiteral("cat-earthsea-1"), QStringLiteral("Yerdeniz Büyücüsü"), QStringLiteral("Ursula K. Le Guin"), QStringLiteral("Fantastik"), 224, 1968, QStringLiteral("Yerdeniz"), 1, {QStringLiteral("denge"), QStringLiteral("büyüme"), QStringLiteral("felsefe")},
        QStringLiteral("Kibirle serbest bıraktığı karanlık gölgeden kaçan genç büyücü Ged'in dengeyi ve kendini tanımayı öğrendiği yolculuk."),
        QStringLiteral("\"Fantastik edebiyatın en bilge, en zarif ve en zamansız klasiklerinden biri.\" — David Mitchell"));
    add(QStringLiteral("cat-witcher-1"), QStringLiteral("Son Dilek"), QStringLiteral("Andrzej Sapkowski"), QStringLiteral("Fantastik"), 400, 1993, QStringLiteral("The Witcher"), 1, {QStringLiteral("mitoloji"), QStringLiteral("macera"), QStringLiteral("ahlak")},
        QStringLiteral("Canavar avcısı Rivyalı Geralt'ın klasik masalları tersyüz eden, gri ahlak seçimleriyle örülü unutulmaz öyküleri."),
        QStringLiteral("\"Karanlık mizahı ve keskin karakterleriyle modern fantastik edebiyatın zirvesi.\" — Joe Abercrombie"));
    add(QStringLiteral("cat-namewind"), QStringLiteral("Rüzgarın Adı"), QStringLiteral("Patrick Rothfuss"), QStringLiteral("Fantastik"), 720, 2007, QStringLiteral("Kralkatili Güncesi"), 1, {QStringLiteral("müzik"), QStringLiteral("büyü"), QStringLiteral("hikaye")},
        QStringLiteral("Bir hancı kılığında saklanan efsanevi büyücü ve müzisyen Kvothe'un kendi ağzından anlattığı trajik yükseliş hikâyesi."),
        QStringLiteral("\"Bir hikâyenin nasıl anlatılması gerektiğine dair büyüleyici bir ustalık dersi.\" — Ursula K. Le Guin"));

    // Türk Edebiyatı
    add(QStringLiteral("cat-incememed-1"), QStringLiteral("İnce Memed 1"), QStringLiteral("Yaşar Kemal"), QStringLiteral("Türk Edebiyatı"), 436, 1955, QStringLiteral("İnce Memed"), 1, {QStringLiteral("anadolu"), QStringLiteral("adalet"), QStringLiteral("destan"), QStringLiteral("toplum")},
        QStringLiteral("Toroslar ve Çukurova'da Abdi Ağa'nın zulmüne karşı dağa çıkan İnce Memed'in doğa ve özgürlük destanı."),
        QStringLiteral("\"Yaşar Kemal, yalnızca Türkiye'nin değil, dünya edebiyatının en büyük destan anlatıcısıdır.\" — John Berger"));
    add(QStringLiteral("cat-saatleri"), QStringLiteral("Saatleri Ayarlama Enstitüsü"), QStringLiteral("Ahmet Hamdi Tanpınar"), QStringLiteral("Türk Edebiyatı"), 382, 1961, QString(), 0, {QStringLiteral("hiciv"), QStringLiteral("zaman"), QStringLiteral("toplum"), QStringLiteral("modernleşme")},
        QStringLiteral("Hayri İrdal'ın gözünden Doğu-Batı arasında kalan toplumun bürokrasi, zaman ve modernleşme hicvi."),
        QStringLiteral("\"Türk edebiyatının en zekice, en ironik ve en derinlikli modern klasiği.\" — Orhan Pamuk"));
    add(QStringLiteral("cat-tutunamayanlar"), QStringLiteral("Tutunamayanlar"), QStringLiteral("Oğuz Atay"), QStringLiteral("Türk Edebiyatı"), 724, 1972, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("ironi"), QStringLiteral("birey")},
        QStringLiteral("Yakın arkadaşı Selim Işık'ın intiharının izini süren Turgut Özben'in iç hesaplaşması ve topluma yabancılaşması."),
        QStringLiteral("\"Türk romanında bir dönüm noktası; dili ve kurgusuyla benzersiz bir başyapıt.\" — Berna Moran"));
    add(QStringLiteral("cat-kurkmantolu"), QStringLiteral("Kürk Mantolu Madonna"), QStringLiteral("Sabahattin Ali"), QStringLiteral("Türk Edebiyatı"), 160, 1943, QString(), 0, {QStringLiteral("aşk"), QStringLiteral("yalnızlık"), QStringLiteral("psikoloji")},
        QStringLiteral("Sessiz ve içine kapanık Raif Efendi'nin kara kaplı defterinden çıkan Berlin'deki Maria Puder aşkı."),
        QStringLiteral("\"İnsan ruhunun kırılganlığını bu kadar yalın ve derinden anlatan çok az roman vardır.\" — Selim İleri"));
    add(QStringLiteral("cat-puslukitalar"), QStringLiteral("Puslu Kıtalar Atlası"), QStringLiteral("İhsan Oktay Anar"), QStringLiteral("Türk Edebiyatı"), 238, 1995, QString(), 0, {QStringLiteral("tarih"), QStringLiteral("felsefe"), QStringLiteral("gizem"), QStringLiteral("hayal")},
        QStringLiteral("17. yüzyıl İstanbul'unda Uzun İhsan Efendi'nin düşleri, haritaları ve oğlu Bünyamin'in gizemli serüveni."),
        QStringLiteral("\"Osmanlı İstanbul'unu felsefi bir masala dönüştüren eşsiz bir hayal gücü şöleni.\" — Murat Belge"));
    add(QStringLiteral("cat-anayurt"), QStringLiteral("Anayurt Oteli"), QStringLiteral("Yusuf Atılgan"), QStringLiteral("Türk Edebiyatı"), 152, 1973, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("yalnızlık"), QStringLiteral("modern")},
        QStringLiteral("Kasabadaki istasyon otelinin kâtibi Zebercet'in tekdüze yaşamı ve gecikmeli Ankara treniyle gelen kadını bekleyişi."),
        QStringLiteral("\"Türk edebiyatında psikolojik gerilimin ve yalnızlığın en kusursuz portresi.\" — Fethi Naci"));

    // Dünya Klasikleri
    add(QStringLiteral("cat-sucveceza"), QStringLiteral("Suç ve Ceza"), QStringLiteral("Fyodor Dostoyevski"), QStringLiteral("Klasik"), 688, 1866, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("vicdan"), QStringLiteral("ahlak"), QStringLiteral("felsefe")},
        QStringLiteral("St. Petersburg'da yoksul öğrenci Raskolnikov'un işlediği cinayet sonrası vicdan azabı ve kefaret mücadelesi."),
        QStringLiteral("\"İnsan psikolojisinin karanlık dehlizlerine inen en sarsıcı edebi başyapıt.\" — Friedrich Nietzsche"));
    add(QStringLiteral("cat-karamazov"), QStringLiteral("Karamazov Kardeşler"), QStringLiteral("Fyodor Dostoyevski"), QStringLiteral("Klasik"), 840, 1880, QString(), 0, {QStringLiteral("felsefe"), QStringLiteral("aile"), QStringLiteral("ahlak"), QStringLiteral("psikoloji")},
        QStringLiteral("Karamazov ailesinin üç kardeşi üzerinden inanç, şüphe, özgür irade ve ahlakı sorgulayan anıtsal roman."),
        QStringLiteral("\"Şimdiye kadar yazılmış en görkemli roman.\" — Sigmund Freud"));
    add(QStringLiteral("cat-donusum"), QStringLiteral("Dönüşüm"), QStringLiteral("Franz Kafka"), QStringLiteral("Klasik"), 104, 1915, QString(), 0, {QStringLiteral("yabancılaşma"), QStringLiteral("absürt"), QStringLiteral("psikoloji")},
        QStringLiteral("Gregor Samsa'nın bir sabah kendini dev bir böceğe dönüşmüş bulmasıyla ailesi ve toplumla kopuşunun öyküsü."),
        QStringLiteral("\"Modern edebiyatın en unutulmaz açılış cümlesi ve en keskin yabancılaşma alegorisi.\" — Vladimir Nabokov"));
    add(QStringLiteral("cat-yabanci"), QStringLiteral("Yabancı"), QStringLiteral("Albert Camus"), QStringLiteral("Klasik"), 128, 1942, QString(), 0, {QStringLiteral("felsefe"), QStringLiteral("absürt"), QStringLiteral("varoluş")},
        QStringLiteral("Cezayir'de yaşayan Meursault'nun toplumsal kalıplara kayıtsızlığı üzerinden absürt ve varoluş felsefesi."),
        QStringLiteral("\"Yirminci yüzyıl insanının anlamsızlık karşısındaki duruşunu özetleyen kristal berraklığında bir klasik.\" — Jean-Paul Sartre"));
    add(QStringLiteral("cat-monte"), QStringLiteral("Monte Cristo Kontu"), QStringLiteral("Alexandre Dumas"), QStringLiteral("Klasik"), 1120, 1844, QString(), 0, {QStringLiteral("macera"), QStringLiteral("adalet"), QStringLiteral("tarih")},
        QStringLiteral("Haksız yere zindana atılan genç denizci Edmond Dantès'in yıllar sonra Monte Cristo Kontu olarak dönüşü."),
        QStringLiteral("\"Edebiyat tarihinin en sürükleyici intikam, sabır ve adalet destanı.\" — Umberto Eco"));

    // Felsefe, Psikoloji, Bilim & Tarih
    add(QStringLiteral("cat-kendime"), QStringLiteral("Kendime Düşünceler"), QStringLiteral("Marcus Aurelius"), QStringLiteral("Felsefe"), 192, 180, QString(), 0, {QStringLiteral("stoacılık"), QStringLiteral("bilgelik"), QStringLiteral("disiplin"), QStringLiteral("felsefe")},
        QStringLiteral("Roma İmparatoru Marcus Aurelius'un seferler sırasında kendine yazdığı sükûnet, erdem ve içsel dayanıklılık notları."),
        QStringLiteral("\"Zor zamanlarda insanın zihnine sığınabileceği en berrak bilgelik kalesi.\" — Ryan Holiday"));
    add(QStringLiteral("cat-anlam"), QStringLiteral("İnsanın Anlam Arayışı"), QStringLiteral("Viktor E. Frankl"), QStringLiteral("Psikoloji"), 168, 1946, QString(), 0, {QStringLiteral("anlam"), QStringLiteral("psikoloji"), QStringLiteral("dayanıklılık")},
        QStringLiteral("Psikiyatrist Viktor Frankl'ın toplama kamplarındaki deneyimleri ışığında yaşamda anlam bulma gücü ve logoterapi."),
        QStringLiteral("\"İnsan ruhunun en karanlık anlarda bile nasıl ayakta kalabileceğini gösteren başyapıt.\" — Gordon Allport"));
    add(QStringLiteral("cat-sapiens"), QStringLiteral("Sapiens: İnsan Türünün Kısa Bir Tarihi"), QStringLiteral("Yuval Noah Harari"), QStringLiteral("Tarih"), 412, 2011, QString(), 0, {QStringLiteral("tarih"), QStringLiteral("toplum"), QStringLiteral("bilim"), QStringLiteral("evrim")},
        QStringLiteral("Bilişsel devrimden tarım ve bilim devrimine, Homo sapiens'in dünyayı nasıl şekillendirdiğinin büyük hikâyesi."),
        QStringLiteral("\"İnsanlık tarihine bakış açınızı kalıcı olarak değiştirecek kışkırtıcı bir eser.\" — Bill Gates"));
    add(QStringLiteral("cat-cosmos"), QStringLiteral("Kozmos"), QStringLiteral("Carl Sagan"), QStringLiteral("Bilim"), 396, 1980, QString(), 0, {QStringLiteral("uzay"), QStringLiteral("bilim"), QStringLiteral("felsefe"), QStringLiteral("keşif")},
        QStringLiteral("Yıldızların doğumundan insan bilincine kadar evrenin 14 milyar yıllık öyküsünü şiirsel bir dille anlatan bilim klasiği."),
        QStringLiteral("\"Bilimi herkes için büyüleyici kılan, merak duygusuna yazılmış bir başyapıt.\" — Neil deGrasse Tyson"));
    add(QStringLiteral("cat-atomik"), QStringLiteral("Atomik Alışkanlıklar"), QStringLiteral("James Clear"), QStringLiteral("Kişisel Gelişim"), 320, 2018, QString(), 0, {QStringLiteral("disiplin"), QStringLiteral("verimlilik"), QStringLiteral("psikoloji")},
        QStringLiteral("Her gün %1 daha iyi olmanın bileşik etkisiyle iyi alışkanlıklar kurma ve kötüleri bırakma sistemi."),
        QStringLiteral("\"Alışkanlık bilimini günlük hayata en pratik şekilde dönüştüren rehber.\" — Adam Grant"));
    add(QStringLiteral("cat-hizli"), QStringLiteral("Hızlı ve Yavaş Düşünme"), QStringLiteral("Daniel Kahneman"), QStringLiteral("Psikoloji"), 544, 2011, QString(), 0, {QStringLiteral("psikoloji"), QStringLiteral("karar"), QStringLiteral("bilim")},
        QStringLiteral("Nobel ödüllü Kahneman'dan insan zihninin hızlı sezgisel ve yavaş analitik sistemleri ile bilişsel önyargılar."),
        QStringLiteral("\"İnsan aklının nasıl çalıştığını anlamak isteyen herkesin başucu kitabı.\" — Steven Pinker"));
    add(QStringLiteral("cat-gulunadi"), QStringLiteral("Gülün Adı"), QStringLiteral("Umberto Eco"), QStringLiteral("Polisiye"), 592, 1980, QString(), 0, {QStringLiteral("gizem"), QStringLiteral("tarih"), QStringLiteral("kitaplar"), QStringLiteral("felsefe")},
        QStringLiteral("1327 yılında bir İtalyan manastırının labirent kütüphanesinde işlenen gizemli cinayetleri çözen Baskerville'li William."),
        QStringLiteral("\"Tarih, felsefe ve polisiyeyi ustalıkla harmanlayan entelektüel bir şaheser.\" — Anthony Burgess"));
    add(QStringLiteral("cat-orient"), QStringLiteral("Doğu Ekspresinde Cinayet"), QStringLiteral("Agatha Christie"), QStringLiteral("Polisiye"), 256, 1934, QStringLiteral("Hercule Poirot"), 1, {QStringLiteral("gizem"), QStringLiteral("dedektif"), QStringLiteral("zeka")},
        QStringLiteral("Kar fırtınasında mahsur kalan lüks Doğu Ekspresi'nde işlenen cinayeti çözmeye çalışan dedektif Hercule Poirot."),
        QStringLiteral("\"Polisiye edebiyatın en zekice kurgulanmış ve en şaşırtıcı finaline sahip klasiği.\" — The New York Times"));
    add(QStringLiteral("cat-tufek"), QStringLiteral("Tüfek, Mikrop ve Çelik"), QStringLiteral("Jared Diamond"), QStringLiteral("Tarih"), 624, 1997, QString(), 0, {QStringLiteral("tarih"), QStringLiteral("coğrafya"), QStringLiteral("bilim")},
        QStringLiteral("Pulitzer ödüllü eser; medeniyetlerin farklı gelişim hızlarını coğrafya, tarım ve biyoloji üzerinden açıklıyor."),
        QStringLiteral("\"İnsan toplumlarının kaderini anlamak için yazılmış en ikna edici sentez.\" — Yuval Noah Harari"));
}

QStringList ReadSpaceEngine::availableThemes() const
{
    return {
        QStringLiteral("uzay"), QStringLiteral("bilim"), QStringLiteral("felsefe"), QStringLiteral("toplum"),
        QStringLiteral("siyaset"), QStringLiteral("psikoloji"), QStringLiteral("tarih"), QStringLiteral("gizem"),
        QStringLiteral("macera"), QStringLiteral("destan"), QStringLiteral("dostluk"), QStringLiteral("aşk"),
        QStringLiteral("yalnızlık"), QStringLiteral("adalet"), QStringLiteral("özgürlük"), QStringLiteral("ekoloji"),
        QStringLiteral("teknoloji"), QStringLiteral("imparatorluk"), QStringLiteral("strateji"), QStringLiteral("keşif"),
        QStringLiteral("hayatta kalma"), QStringLiteral("mitoloji"), QStringLiteral("ahlak"), QStringLiteral("hiciv"),
        QStringLiteral("varoluş"), QStringLiteral("stoacılık"), QStringLiteral("disiplin"), QStringLiteral("kitaplar")
    };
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
        b.coverPath = o.value(QStringLiteral("coverPath")).toString();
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
            {QStringLiteral("loanNote"), b.loanNote},
            {QStringLiteral("coverPath"), b.coverPath}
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
        {QStringLiteral("loanNote"), b.loanNote},
        {QStringLiteral("coverPath"), b.coverPath},
        {QStringLiteral("coverUrl"), (!b.coverPath.isEmpty() && QFile::exists(b.coverPath)) ? QUrl::fromLocalFile(b.coverPath).toString() : QString()}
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
            {QStringLiteral("pitch"), sr.book.pitch},
            {QStringLiteral("blurb"), sr.book.blurb},
            {QStringLiteral("themes"), sr.book.themes}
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

        const int coverId = o.value(QStringLiteral("cover_i")).toInt(0);
        out.append(QVariantMap{
            {QStringLiteral("title"), title},
            {QStringLiteral("author"), author},
            {QStringLiteral("genre"), genre},
            {QStringLiteral("totalPages"), qBound(30, pages, 3000)},
            {QStringLiteral("publishYear"), year},
            {QStringLiteral("coverId"), coverId}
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
    const QString id = addBook(item.value(QStringLiteral("title")).toString(),
                               item.value(QStringLiteral("author")).toString(),
                               item.value(QStringLiteral("genre")).toString(),
                               item.value(QStringLiteral("totalPages"), 300).toInt(),
                               status,
                               QString(), 0,
                               item.value(QStringLiteral("publishYear"), 0).toInt());
    const int coverId = item.value(QStringLiteral("coverId")).toInt(0);
    if (!id.isEmpty() && coverId > 0) {
        downloadCoverById(id, coverId);
    }
    return id;
}

QString ReadSpaceEngine::coversDirPath() const
{
    const QFileInfo fi(m_dataFilePath);
    const QString dirPath = fi.dir().filePath(QStringLiteral("covers"));
    QDir().mkpath(dirPath);
    return dirPath;
}

bool ReadSpaceEngine::setBookCoverFromFile(const QString &bookId, const QString &filePathOrUrl)
{
    QString srcPath = filePathOrUrl.trimmed();
    if (srcPath.startsWith(QStringLiteral("file://"))) srcPath = QUrl(srcPath).toLocalFile();
    if (srcPath.isEmpty() || !QFile::exists(srcPath)) return false;

    const QFileInfo fi(srcPath);
    const QString ext = fi.suffix().isEmpty() ? QStringLiteral("png") : fi.suffix().toLower();
    const QString dstPath = QDir(coversDirPath()).filePath(bookId + QLatin1Char('.') + ext);
    QFile::remove(dstPath);
    if (!QFile::copy(srcPath, dstPath)) return false;

    for (Book &b : m_books) {
        if (b.id == bookId) {
            b.coverPath = dstPath;
            saveState();
            emit dataChanged();
            setStatus(QStringLiteral("Kapak görseli güncellendi: %1").arg(b.title));
            return true;
        }
    }
    return false;
}

void ReadSpaceEngine::downloadCoverById(const QString &bookId, int coverId)
{
    if (bookId.isEmpty() || coverId <= 0) return;
    downloadCoverFromUrl(bookId, QUrl(QStringLiteral("https://covers.openlibrary.org/b/id/%1-M.jpg").arg(coverId)));
}

void ReadSpaceEngine::downloadCoverFromUrl(const QString &bookId, const QUrl &coverUrl)
{
    if (bookId.isEmpty() || !coverUrl.isValid()) return;
    QNetworkRequest req(coverUrl);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolReadSpace/0.1 (+https://zethropol.org)"));
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, bookId]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(QStringLiteral("Kapak indirilemedi: %1").arg(reply->errorString()));
            return;
        }
        const QByteArray imgData = reply->read(4 * 1024 * 1024);
        if (imgData.size() < 256) {
            setStatus(QStringLiteral("Geçerli kapak görseli alınamadı."));
            return;
        }
        const QString dstPath = QDir(coversDirPath()).filePath(bookId + QStringLiteral(".jpg"));
        QFile f(dstPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        f.write(imgData);
        f.close();
        for (Book &b : m_books) {
            if (b.id == bookId) {
                b.coverPath = dstPath;
                saveState();
                emit dataChanged();
                setStatus(QStringLiteral("Kapak indirildi ve önbelleğe alındı: %1").arg(b.title));
                break;
            }
        }
    });
}

void ReadSpaceEngine::fetchBookCoverGoogleBooks(const QString &bookId, const QString &query)
{
    QUrl url(QStringLiteral("https://www.googleapis.com/books/v1/volumes"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), query);
    uq.addQueryItem(QStringLiteral("maxResults"), QStringLiteral("4"));
    url.setQuery(uq);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolReadSpace/0.1 (+https://zethropol.org)"));
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, bookId, query]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(reply->read(1024 * 1024));
            const QJsonArray items = doc.object().value(QStringLiteral("items")).toArray();
            for (const QJsonValue &v : items) {
                const QJsonObject vol = v.toObject().value(QStringLiteral("volumeInfo")).toObject();
                const QJsonObject links = vol.value(QStringLiteral("imageLinks")).toObject();
                QString thumb = links.value(QStringLiteral("thumbnail")).toString();
                if (thumb.isEmpty()) thumb = links.value(QStringLiteral("smallThumbnail")).toString();
                if (!thumb.isEmpty()) {
                    if (thumb.startsWith(QStringLiteral("http://"))) {
                        thumb.replace(0, 7, QStringLiteral("https://"));
                    }
                    downloadCoverFromUrl(bookId, QUrl(thumb));
                    return;
                }
            }
        }
        // Tier 3 fallback: Web book cover image search (great for Turkish editions)
        fetchBookCoverWebFallback(bookId, query);
    });
}

void ReadSpaceEngine::fetchBookCoverWebFallback(const QString &bookId, const QString &query)
{
    QUrl url(QStringLiteral("https://www.bing.com/images/search"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), query + QStringLiteral(" kitap kapağı"));
    uq.addQueryItem(QStringLiteral("first"), QStringLiteral("1"));
    url.setQuery(uq);

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0 Safari/537.36"));
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, bookId]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            setStatus(QStringLiteral("Web kapak araması başarısız; 'Kapak Seç' ile yerel görsel ekleyebilirsiniz."));
            return;
        }
        const QString html = QString::fromUtf8(reply->read(2 * 1024 * 1024));
        // Prefer direct thumbnail URL (tse*.mm.bing.net) or murl (direct image URL)
        const QRegularExpression murlRe(QStringLiteral("murl&quot;:&quot;(https?://[^&\"']+\\.(?:jpg|jpeg|png|webp)[^&\"']*)&quot;"),
                                        QRegularExpression::CaseInsensitiveOption);
        const auto m1 = murlRe.match(html);
        if (m1.hasMatch()) {
            downloadCoverFromUrl(bookId, QUrl(m1.captured(1)));
            return;
        }
        const QRegularExpression turlRe(QStringLiteral("turl&quot;:&quot;(https?://[^&\"']+)&quot;"),
                                        QRegularExpression::CaseInsensitiveOption);
        const auto m2 = turlRe.match(html);
        if (m2.hasMatch()) {
            downloadCoverFromUrl(bookId, QUrl(m2.captured(1)));
            return;
        }
        setStatus(QStringLiteral("İnternette uygun kapak bulunamadı; 'Kapak Seç' ile yerel görsel ekleyebilirsiniz."));
    });
}

void ReadSpaceEngine::fetchBookCoverOnline(const QString &bookId)
{
    QString query;
    for (const Book &b : m_books) {
        if (b.id == bookId) {
            query = b.title + (b.author.isEmpty() ? QString() : (QLatin1Char(' ') + b.author));
            break;
        }
    }
    if (query.isEmpty()) return;

    setStatus(QStringLiteral("İnternette kapak aranıyor: %1").arg(query));
    QUrl url(QStringLiteral("https://openlibrary.org/search.json"));
    QUrlQuery uq;
    uq.addQueryItem(QStringLiteral("q"), query);
    uq.addQueryItem(QStringLiteral("limit"), QStringLiteral("3"));
    url.setQuery(uq);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolReadSpace/0.1 (+https://zethropol.org)"));
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, bookId, query]() {
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            const QVariantList results = parseOpenLibraryResponse(reply->read(1024 * 1024));
            for (const QVariant &v : results) {
                const int cid = v.toMap().value(QStringLiteral("coverId")).toInt(0);
                if (cid > 0) {
                    downloadCoverById(bookId, cid);
                    return;
                }
            }
        }
        // Fallback to Google Books (much better coverage for Turkish editions)
        fetchBookCoverGoogleBooks(bookId, query);
    });
}

bool ReadSpaceEngine::exportQuotesMarkdown(const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".md");
    }

    QStringList lines;
    lines << QStringLiteral("# Zethropol ReadSpace — Alıntılar");
    lines << QStringLiteral("_Dışa aktarma tarihi: %1_")
                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")));
    lines << QString();

    for (const Quote &q : m_quotes) {
        lines << QStringLiteral("> “%1”").arg(q.text);
        QString meta = QStringLiteral("— **%1**").arg(q.bookTitle);
        if (!q.bookAuthor.isEmpty()) meta += QStringLiteral(" (%1)").arg(q.bookAuthor);
        if (q.pageNumber > 0) meta += QStringLiteral(" • s. %1").arg(q.pageNumber);
        if (!q.tags.isEmpty()) meta += QStringLiteral(" • `%1`").arg(q.tags);
        lines << meta;
        lines << QString();
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    f.write(lines.join(QLatin1Char('\n')).toUtf8());
    return true;
}

bool ReadSpaceEngine::exportQuoteCardPng(const QString &quoteId, const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".png");
    }

    const Quote *found = nullptr;
    for (const Quote &q : m_quotes) {
        if (q.id == quoteId) {
            found = &q;
            break;
        }
    }
    if (!found) return false;

    QImage img(1200, 630, QImage::Format_ARGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    QLinearGradient bg(0, 0, 1200, 630);
    bg.setColorAt(0.0, QColor(QStringLiteral("#070C18")));
    bg.setColorAt(0.5, QColor(QStringLiteral("#0E1A33")));
    bg.setColorAt(1.0, QColor(QStringLiteral("#070D1B")));
    p.fillRect(img.rect(), bg);

    QPainterPath cardPath;
    cardPath.addRoundedRect(QRectF(52, 48, 1096, 534), 24, 24);
    p.fillPath(cardPath, QColor(14, 23, 42, 220));
    p.setPen(QPen(QColor(56, 189, 248, 120), 2));
    p.drawPath(cardPath);

    QFont markFont(QStringLiteral("Serif"), 72, QFont::Bold);
    p.setFont(markFont);
    p.setPen(QColor(QStringLiteral("#38BDF8")));
    p.drawText(QRect(92, 68, 120, 100), Qt::AlignLeft | Qt::AlignTop, QStringLiteral("“"));

    QFont quoteFont(QStringLiteral("Sans Serif"), 24);
    quoteFont.setItalic(true);
    p.setFont(quoteFont);
    p.setPen(QColor(QStringLiteral("#F8FAFC")));
    p.drawText(QRect(110, 160, 980, 290), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
               QStringLiteral("“%1”").arg(found->text));

    QString attr = QStringLiteral("— %1").arg(found->bookTitle);
    if (!found->bookAuthor.isEmpty()) attr += QStringLiteral(" · %1").arg(found->bookAuthor);
    if (found->pageNumber > 0) attr += QStringLiteral(" · s. %1").arg(found->pageNumber);
    QFont attrFont(QStringLiteral("Sans Serif"), 16, QFont::DemiBold);
    p.setFont(attrFont);
    p.setPen(QColor(QStringLiteral("#7DD3FC")));
    p.drawText(QRect(110, 470, 980, 44), Qt::AlignLeft | Qt::AlignVCenter, attr);

    QFont wmFont(QStringLiteral("Sans Serif"), 12);
    p.setFont(wmFont);
    p.setPen(QColor(148, 163, 184, 160));
    p.drawText(QRect(110, 526, 980, 32), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("Zethropol ReadSpace"));

    p.end();
    return img.save(path, "PNG");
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
