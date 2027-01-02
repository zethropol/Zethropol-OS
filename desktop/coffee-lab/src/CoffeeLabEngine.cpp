#include "CoffeeLabEngine.h"

#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

struct TurkeyCityDistricts {
    const char *city;
    const char *districtsPipe;
};

constexpr TurkeyCityDistricts kTurkeyLocations[] = {
    {"Adana", "Seyhan|Çukurova|Yüreğir|Sarıçam|Ceyhan|Kozan|İmamoğlu|Karaisalı|Karataş|Pozantı|Tufanbeyli|Yumurtalık"},
    {"Adıyaman", "Merkez|Kahta|Besni|Gölbaşı|Gerger|Samsat|Sincik|Tut|Çelikhan"},
    {"Afyonkarahisar", "Merkez|Sandıklı|Dinar|Bolvadin|Emirdağ|Şuhut|Çay|İscehisar|Sultandağı|Sinanpaşa"},
    {"Ağrı", "Merkez|Doğubayazıt|Patnos|Diyadin|Eleşkirt|Hamur|Taşlıçay|Tutak"},
    {"Aksaray", "Merkez|Ortaköy|Eskil|Gülağaç|Güzelyurt|Ağaçören|Sarıyahşi|Sultanhanı"},
    {"Amasya", "Merkez|Merzifon|Suluova|Taşova|Gümüşhacıköy|Göynücek|Hamamözü"},
    {"Ankara", "Çankaya|Yenimahalle|Keçiören|Mamak|Etimesgut|Sincan|Altındağ|Gölbaşı|Pursaklar|Polatlı|Beypazarı|Çubuk|Kahramankazan|Elmadağ|Kızılcahamam|Şereflikoçhisar|Akyurt|Ayaş|Bala|Haymana|Kalecik|Nallıhan"},
    {"Antalya", "Muratpaşa|Konyaaltı|Kepez|Alanya|Manavgat|Serik|Döşemealtı|Aksu|Kemer|Kaş|Kumluca|Finike|Gazipaşa|Korkuteli|Elmalı|Demre"},
    {"Ardahan", "Merkez|Göle|Çıldır|Hanak|Posof|Damal"},
    {"Artvin", "Merkez|Hopa|Arhavi|Borçka|Yusufeli|Şavşat|Ardanuç|Murgul|Kemalpaşa"},
    {"Aydın", "Efeler|Kuşadası|Didim|Nazilli|Söke|İncirliova|Germencik|Çine|Bozdoğan|Köşk|Kuyucak|Sultanhisar"},
    {"Balıkesir", "Altıeylül|Karesi|Edremit|Bandırma|Ayvalık|Burhaniye|Gönen|Erdek|Susurluk|Bigadiç|Dursunbey|Havran|İvrindi|Manyas|Sındırgı"},
    {"Bartın", "Merkez|Amasra|Ulus|Kurucaşile"},
    {"Batman", "Merkez|Kozluk|Beşiri|Sason|Gercüş|Hasankeyf"},
    {"Bayburt", "Merkez|Aydıntepe|Demirözü"},
    {"Bilecik", "Merkez|Bozüyük|Osmaneli|Söğüt|Gölpazarı|Pazaryeri|İnhisar|Yenipazar"},
    {"Bingöl", "Merkez|Genç|Solhan|Karlıova|Adaklı|Kiğı|Yayladere|Yedisu"},
    {"Bitlis", "Merkez|Tatvan|Ahlat|Adilcevaz|Güroymak|Hizan|Mutki"},
    {"Bolu", "Merkez|Gerede|Mudurnu|Göynük|Mengen|Yeniçağa|Dörtdivan|Kıbrıscık|Seben"},
    {"Burdur", "Merkez|Bucak|Gölhisar|Yeşilova|Tefenni|Ağlasun|Çavdır|Karamanlı"},
    {"Bursa", "Nilüfer|Osmangazi|Yıldırım|Mudanya|İnegöl|Gemlik|Mustafakemalpaşa|Karacabey|Orhangazi|İznik|Gürsu|Kestel|Yenişehir|Orhaneli"},
    {"Çanakkale", "Merkez|Biga|Çan|Gelibolu|Bozcaada|Gökçeada|Ayvacık|Ezine|Bayramiç|Lapseki|Eceabat|Yenice"},
    {"Çankırı", "Merkez|Çerkeş|Ilgaz|Kurşunlu|Orta|Şabanözü|Eldivan|Yapraklı"},
    {"Çorum", "Merkez|Sungurlu|Osmancık|İskilip|Alaca|Bayat|Kargı|Mecitözü|Uğurludağ"},
    {"Denizli", "Pamukkale|Merkezefendi|Çivril|Acıpayam|Tavas|Honaz|Sarayköy|Buldan|Kale|Çal|Bozkurt"},
    {"Diyarbakır", "Kayapınar|Bağlar|Yenişehir|Sur|Ergani|Bismil|Silvan|Çınar|Çermik|Dicle|Eğil|Hani|Kulp|Lice"},
    {"Düzce", "Merkez|Akçakoca|Kaynaşlı|Gölyaka|Çilimli|Cumayeri|Gümüşova|Yığılca"},
    {"Edirne", "Merkez|Keşan|Uzunköprü|İpsala|Havsa|Enez|Lalapaşa|Meriç|Süloğlu"},
    {"Elazığ", "Merkez|Kovancılar|Karakoçan|Palu|Baskil|Maden|Sivrice|Arıcak|Keban"},
    {"Erzincan", "Merkez|Tercan|Üzümlü|Refahiye|Çayırlı|İliç|Kemah|Kemaliye|Otlukbeli"},
    {"Erzurum", "Yakutiye|Palandöken|Aziziye|Horasan|Oltu|Pasinler|Aşkale|Hınıs|İspir|Narman|Tortum"},
    {"Eskişehir", "Tepebaşı|Odunpazarı|Sivrihisar|Çifteler|Seyitgazi|Alpu|İnönü|Mahmudiye|Mihalıççık"},
    {"Gaziantep", "Şahinbey|Şehitkamil|Nizip|İslahiye|Nurdağı|Oğuzeli|Araban|Yavuzeli|Karkamış"},
    {"Giresun", "Merkez|Bulancak|Espiye|Görele|Tirebolu|Şebinkarahisar|Keşap|Dereli|Eynesil|Piraziz"},
    {"Gümüşhane", "Merkez|Kelkit|Şiran|Torul|Kürtün|Köse"},
    {"Hakkari", "Merkez|Yüksekova|Şemdinli|Çukurca|Derecik"},
    {"Hatay", "Antakya|Defne|İskenderun|Arsuz|Dörtyol|Samandağ|Kırıkhan|Reyhanlı|Payas|Erzin|Belen|Altınözü|Yayladağı"},
    {"Iğdır", "Merkez|Tuzluca|Aralık|Karakoyunlu"},
    {"Isparta", "Merkez|Yalvaç|Eğirdir|Şarkikaraağaç|Gelendost|Keçiborlu|Senirkent|Uluborlu"},
    {"İstanbul", "Kadıköy|Beşiktaş|Beyoğlu|Şişli|Üsküdar|Bakırköy|Fatih|Ataşehir|Sarıyer|Maltepe|Kartal|Pendik|Ümraniye|Beykoz|Başakşehir|Beylikdüzü|Avcılar|Bahçelievler|Bağcılar|Büyükçekmece|Çekmeköy|Esenler|Esenyurt|Eyüpsultan|Gaziosmanpaşa|Güngören|Kağıthane|Küçükçekmece|Sancaktepe|Silivri|Sultanbeyli|Sultangazi|Şile|Tuzla|Zeytinburnu|Adalar|Arnavutköy|Bayrampaşa|Çatalca"},
    {"İzmir", "Konak|Karşıyaka|Bornova|Buca|Çiğli|Bayraklı|Gaziemir|Balçova|Narlıdere|Güzelbahçe|Urla|Çeşme|Seferihisar|Foça|Karaburun|Menemen|Torbalı|Ödemiş|Tire|Bergama|Aliağa|Dikili|Kemalpaşa|Menderes|Selçuk"},
    {"Kahramanmaraş", "Onikişubat|Dulkadiroğlu|Elbistan|Afşin|Türkoğlu|Pazarcık|Göksun|Andırın|Çağlayancerit"},
    {"Karabük", "Merkez|Safranbolu|Yenice|Eskipazar|Eflani|Ovacık"},
    {"Karaman", "Merkez|Ermenek|Sarıveliler|Ayrancı|Kazımkarabekir|Başyayla"},
    {"Kars", "Merkez|Kağızman|Sarıkamış|Selim|Digor|Arpaçay|Akyaka|Susuz"},
    {"Kastamonu", "Merkez|Tosya|Taşköprü|Cide|İnebolu|Araç|Daday|Devrekani|Küre"},
    {"Kayseri", "Melikgazi|Kocasinan|Talas|Develi|Yahyalı|Bünyan|İncesu|Pınarbaşı|Tomarza|Yeşilhisar|Hacılar"},
    {"Kırıkkale", "Merkez|Yahşihan|Keskin|Delice|Sulakyurt|Bahşılı|Balışeyh|Çelebi|Karakeçili"},
    {"Kırklareli", "Merkez|Lüleburgaz|Babaeski|Vize|Pınarhisar|Demirköy|Kofçaz|Pehlivanköy"},
    {"Kırşehir", "Merkez|Kaman|Mucur|Çiçekdağı|Akpınar|Akçakent|Boztepe"},
    {"Kilis", "Merkez|Elbeyli|Musabeyli|Polateli"},
    {"Kocaeli", "İzmit|Gebze|Darıca|Körfez|Gölcük|Derince|Çayırova|Kartepe|Başiskele|Karamürsel|Kandıra|Dilovası"},
    {"Konya", "Selçuklu|Meram|Karatay|Ereğli|Akşehir|Beyşehir|Çumra|Seydişehir|Ilgın|Cihanbeyli|Kulu|Karapınar|Bozkır"},
    {"Kütahya", "Merkez|Tavşanlı|Simav|Gediz|Emet|Altıntaş|Domaniç|Hisarcık"},
    {"Malatya", "Yeşilyurt|Battalgazi|Doğanşehir|Akçadağ|Darende|Hekimhan|Arapgir|Pütürge|Yazıhan"},
    {"Manisa", "Yunusemre|Şehzadeler|Akhisar|Turgutlu|Salihli|Soma|Alaşehir|Saruhanlı|Kırkağaç|Kula|Demirci|Gördes"},
    {"Mardin", "Artuklu|Kızıltepe|Midyat|Nusaybin|Derik|Mazıdağı|Savur|Ömerli|Dargeçit|Yeşilli"},
    {"Mersin", "Yenişehir|Mezitli|Toroslar|Akdeniz|Tarsus|Erdemli|Silifke|Anamur|Mut|Bozyazı|Gülnar|Aydıncık|Çamlıyayla"},
    {"Muğla", "Menteşe|Bodrum|Fethiye|Marmaris|Milas|Ortaca|Dalaman|Datça|Köyceğiz|Ula|Yatağan|Seydikemer|Kavaklıdere"},
    {"Muş", "Merkez|Bulanık|Malazgirt|Varto|Hasköy|Korkut"},
    {"Nevşehir", "Merkez|Ürgüp|Avanos|Gülşehir|Derinkuyu|Hacıbektaş|Kozaklı|Acıgöl"},
    {"Niğde", "Merkez|Bor|Çiftlik|Ulukışla|Altunhisar|Çamardı"},
    {"Ordu", "Altınordu|Ünye|Fatsa|Perşembe|Kumru|Korgan|Gölköy|Ulubey|Aybastı|Mesudiye"},
    {"Osmaniye", "Merkez|Kadirli|Düziçi|Bahçe|Toprakkale|Sumbas|Hasanbeyli"},
    {"Rize", "Merkez|Çayeli|Ardeşen|Pazar|Fındıklı|Güneysu|İkizdere|Çamlıhemşin|Derepazarı|İyidere"},
    {"Sakarya", "Adapazarı|Serdivan|Erenler|Arifiye|Hendek|Akyazı|Karasu|Sapanca|Geyve|Pamukova|Ferizli|Kaynarca|Kocaali|Söğütlü"},
    {"Samsun", "Atakum|İlkadım|Canik|Bafra|Çarşamba|Terme|Tekkeköy|Vezirköprü|Havza|Alaçam|19 Mayıs|Kavak"},
    {"Siirt", "Merkez|Kurtalan|Pervari|Baykan|Şirvan|Eruh|Tillo"},
    {"Sinop", "Merkez|Boyabat|Gerze|Ayancık|Durağan|Türkeli|Erfelek|Dikmen|Saraydüzü"},
    {"Sivas", "Merkez|Şarkışla|Yıldızeli|Suşehri|Gemerek|Zara|Kangal|Divriği|Gürün|Hafik"},
    {"Şanlıurfa", "Haliliye|Eyyübiye|Karaköprü|Siverek|Viranşehir|Suruç|Akçakale|Birecik|Ceylanpınar|Harran|Hilvan|Bozova|Halfeti"},
    {"Şırnak", "Merkez|Cizre|Silopi|İdil|Uludere|Beytüşşebap|Güçlükonak"},
    {"Tekirdağ", "Süleymanpaşa|Çorlu|Çerkezköy|Kapaklı|Ergene|Malkara|Saray|Hayrabolu|Şarköy|Muratlı|Marmaraereğlisi"},
    {"Tokat", "Merkez|Erbaa|Turhal|Niksar|Zile|Reşadiye|Almus|Artova|Pazar"},
    {"Trabzon", "Ortahisar|Akçaabat|Yomra|Araklı|Of|Sürmene|Vakfıkebir|Beşikdüzü|Arsin|Maçka|Çaykara|Tonya"},
    {"Tunceli", "Merkez|Pertek|Mazgirt|Çemişgezek|Hozat|Ovacık|Nazımiye|Pülümür"},
    {"Uşak", "Merkez|Banaz|Eşme|Sivaslı|Ulubey|Karahallı"},
    {"Van", "İpekyolu|Tuşba|Edremit|Erciş|Özalp|Çaldıran|Başkale|Muradiye|Gürpınar|Gevaş"},
    {"Yalova", "Merkez|Çiftlikköy|Çınarcık|Altınova|Armutlu|Termal"},
    {"Yozgat", "Merkez|Sorgun|Akdağmadeni|Yerköy|Boğazlıyan|Sarıkaya|Çekerek|Şefaatli"},
    {"Zonguldak", "Merkez|Ereğli|Çaycuma|Devrek|Kozlu|Alaplı|Kilimli|Gökçebey"}
};

struct CoffeeGuideTopic {
    const char *id;
    const char *category;
    const char *title;
    const char *badge;
    const char *summary;
    const char *parameters;
    const char *technique;
    const char *tips;
};

constexpr CoffeeGuideTopic kGuideTopics[] = {
    {
        "guide_v60", "Demleme Yöntemleri", "Hario V60 (Pour-Over)", "Temiz · Aromatik",
        "Konik filtre ve spiral yivleri sayesinde yüksek berraklık, belirgin asidite ve çiçeksi/meyvemsi notalar sunar.",
        "Oran: 1:15 – 1:16.5 · Öğütme: Orta-İnce · Sıcaklık: 92–95 °C (açık kavrumda 94–96 °C) · Süre: 2:30 – 3:00",
        "1) Filtreyi sıcak suyla ıslatın.\n2) 0:00–0:45: Kahve gramajının 2.5–3 katı su ile Blooming (ön-ıslatma).\n3) 0:45–1:45: Merkezden dışa dairesel döküşle toplam suyun %60'ına çıkın.\n4) 1:45–2:30: Kalan suyu yavaşça tamamlayın, hafif dairesel çalkalama (swirl) ile yatağı düzleştirin.",
        "• Süre 3:30'u geçiyorsa ve tat acıysa öğütmeyi 2 klik kalınlaştırın.\n• Su çok hızlı akıyor ve tat ekşi/sulu kalıyorsa öğütmeyi inceltin."
    },
    {
        "guide_chemex", "Demleme Yöntemleri", "Chemex", "İpeksi · Çay Benzeri Berraklık",
        "Kalın özel kağıt filtresi kahve yağlarının çoğunu tutar; son derece berrak, hafif gövdeli ve pürüzsüz bir fincan üretir.",
        "Oran: 1:15 – 1:17 · Öğütme: Orta-Kalın · Sıcaklık: 93–95 °C · Süre: 3:30 – 4:30",
        "1) Üç katlı filtre tarafı dökme oluğuna gelecek şekilde yerleştirip bol sıcak suyla yıkayın.\n2) 45 sn Blooming yapın.\n3) Yavaş ve düzenli dairesel döküşlerle 3 aşamada tamamlayın.",
        "• V60 kadar ince öğütürseniz kalın filtre tıkanır; mutlaka bir kademe kalın öğütün."
    },
    {
        "guide_aeropress", "Demleme Yöntemleri", "AeroPress", "Çok Yönlü · Tatlı & Temiz",
        "Hem daldırma (immersion) hem basınçlı süzme birleşimiyle kısa sürede zengin, düşük acılıklı fincanlar verir.",
        "Oran: 1:12 – 1:15 · Öğütme: İnce-Orta · Sıcaklık: 88–93 °C · Süre: 1:30 – 2:15",
        "1) Filtreyi ıslatıp yerleştirin.\n2) 15g kahve + 220 ml su ekleyin, 10 sn nazikçe karıştırın.\n3) 1:15'te pistonu takıp 30 saniyede yumuşak ve sabit basınçla süzün.",
        "• Tıslama sesi duyduğunuzda basmayı bırakın; son damlaları zorlamak acılık katar."
    },
    {
        "guide_frenchpress", "Demleme Yöntemleri", "French Press", "Dolgun Gövde · Yoğun Aroma",
        "Metal filtre kahve yağlarını fincana geçirdiği için kadifemsi, dolgun gövdeli ve çikolata/fındık notaları belirgin bir deneyim sunar.",
        "Oran: 1:14 – 1:16 · Öğütme: Kalın (deniz tuzu) · Sıcaklık: 92–94 °C · Süre: 4:00 (Hoffmann yönteminde 9:00)",
        "1) Kahve ve suyu birleştirin.\n2) 4. dakikada üstteki kabuğu kaşıkla kırıp köpüğü alın.\n3) 2–3 dk tortunun çökmesini bekleyip pistonu yüzeyin hemen altında tutarak dökün.",
        "• Pistonu dibe kadar sertçe bastırmak ince tozları kaldırıp fincanı çamurlaştırır."
    },
    {
        "guide_espresso", "Demleme Yöntemleri", "Espresso", "Yüksek Yoğunluk · Krema",
        "9 bar basınç altında 25–32 saniyede yoğun, şuruplu ve kremalı konsantre kahve ekstraksiyonu.",
        "Oran: 1:2 (ör. 18g → 36g çıktı) · Öğütme: Çok İnce · Sıcaklık: 92–94 °C · Süre: 25–32 sn",
        "1) Sepeti kurutun, WDT ile topakları dağıtıp eşit tamp uygulayın.\n2) İlk damlalar 6–9. saniyede gelmeli.\n3) 28 sn civarında 36g çıktıya ulaşın.",
        "• 20 sn altında hızlı akıyorsa (ekşi) öğütmeyi inceltin.\n• 38 sn üstünde damla damla akıyorsa (acı) öğütmeyi kalınlaştırın."
    },
    {
        "guide_turkish", "Demleme Yöntemleri", "Türk Kahvesi (Cezve)", "Geleneksel · Yoğun Gövde & Köpük",
        "Pudra inceliğinde öğütülmüş kahvenin bakır cezvede filtresiz, aroması tam korunan geleneksel demleme sanatı.",
        "Oran: 1:9 – 1:10 (ör. 7g kahve + 65–70 ml su) · Öğütme: Pudra · Başlangıç Suyu: 60–65 °C · Süre: 2:00 – 2:30",
        "1) 60 °C ılık su + kahveyi cezvede iyice karıştırıp kısık ateşe alın.\n2) Ateşte tekrar karıştırmayın.\n3) Köpük kabarıp kenarlardan yükselmeye başladığında (kaynatmadan!) fincana alın.",
        "• Kahveyi kaynatmak (100 °C) aromaları yakar ve köpüğü söndürür."
    },
    {
        "guide_coldbrew", "Demleme Yöntemleri", "Cold Brew", "Düşük Asidite · Tatlı & Ferah",
        "Soğuk suyla 12–16 saat yavaş demleme; düşük asiditeli, çikolata/karamel tatlılığı yüksek soğuk konsantre.",
        "Oran: 1:8 (konsantre) veya 1:12 (hazır içim) · Öğütme: Çok Kalın · Su: Soğuk/Oda · Süre: 12–16 saat",
        "1) Kalın öğütülmüş kahveyi soğuk suyla ıslatıp karıştırın.\n2) Buzdolabında 14 saat bekletin.\n3) Kağıt filtreden geçirip buz ve isteğe göre su/sütle servis edin.",
        "• 20 saati aşan demlemeler odunsu ve okside tat verebilir."
    },
    {
        "guide_processing", "Çekirdek, Kavurma & Ekstraksiyon", "İşleme Yöntemleri (Washed · Natural · Honey)", "Menşei & Tat Karakteri",
        "Kahve kirazının hasat sonrası kurutulma biçimi fincandaki meyvemsi tatlılık ve berraklığı doğrudan belirler.",
        "Yıkanmış (Washed): Berrak asidite, çiçeksi/narenciye · Natürel (Natural): Yoğun meyve, şurupsu tatlılık · Honey: Dengeli meyvemsi & karamel",
        "• Filtre kahvede temiz ve zarif profiller için Washed (Etiyopya/Kenya/Kolombiya).\n• Tatlı, çilek/yaban mersini patlamalı fincanlar için Natural veya Anaerobik çekirdekler seçin.",
        "• Natürel çekirdekler genelde daha fazla ince toz üretir; V60'ta 1–2 klik kalın öğütmek akışı rahatlatır."
    },
    {
        "guide_roast", "Çekirdek, Kavurma & Ekstraksiyon", "Kavurma Seviyeleri & Degassing", "Tazelik & Sıcaklık İlişkisi",
        "Kavurma derecesi arttıkça orijin asiditesi azalır, karamelize/çikolata ve kavruk notalar öne çıkar.",
        "Açık Kavrum: 94–96 °C su · Orta Kavrum: 91–93 °C su · Koyu Kavrum: 86–90 °C su",
        "• Taze kavrulmuş kahve ilk 3–5 günde yoğun CO2 salar (degassing). Filtre için 7–21. günler, espresso için 10–28. günler en dengeli aralıktır.",
        "• Koyu kavrum çekirdekleri 96 °C suyla demlemek hızla acı/yanık tat çıkarır; sıcaklığı düşürün."
    },
    {
        "guide_extraction", "Çekirdek, Kavurma & Ekstraksiyon", "Ekstraksiyon Pusulası (Dial-In Mantığı)", "Tat Dengesi",
        "Kahve demlemede önce ekşi asitler, sonra tatlı şekerler, en son acı bileşikler çözünür.",
        "Eksik (Under): Ekşi, tuzlu, sulu → İnce öğüt / sıcaklığı artır / süreyi uzat.\nAşırı (Over): Acı, buruk, kuru → Kalın öğüt / sıcaklığı düşür / süreyi kısalt.",
        "• Her denemede YALNIZCA TEK BİR DEĞİŞKENİ (ör. sadece öğütme kliği veya sadece sıcaklık) değiştirip CoffeeLab A/B Karşılaştırma sekmesinde sonucu kıyaslayın.",
        "• Su kalitesi fincanın %98'idir: Çok sert kireçli musluk suyu yerine yumuşak içme suyu (60–100 ppm) kullanın."
    }
};

double haversineMeters(double lat1, double lon1, double lat2, double lon2)
{
    constexpr double kR = 6371000.0;
    constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
    const double dLat = (lat2 - lat1) * kDegToRad;
    const double dLon = (lon2 - lon1) * kDegToRad;
    const double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0)
        + std::cos(lat1 * kDegToRad) * std::cos(lat2 * kDegToRad)
        * std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    return 2.0 * kR * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
}

QString formatDistance(double meters)
{
    if (meters < 1000.0) {
        return QStringLiteral("%1 m").arg(static_cast<int>(std::round(meters)));
    }
    return QStringLiteral("%1 km").arg(QString::number(meters / 1000.0, 'f', 2));
}

QString formatSecMmSs(int secs)
{
    const int s = std::max(0, secs);
    return QStringLiteral("%1:%2")
        .arg(s / 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString normalizeLocalPath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

} // namespace

CoffeeLabEngine::CoffeeLabEngine(const QString &customStorageDir, QObject *parent)
    : QObject(parent)
{
    if (!customStorageDir.trimmed().isEmpty()) {
        m_storageDir = customStorageDir.trimmed();
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_storageDir = QDir(base).filePath(QStringLiteral("zethropol/coffee-lab"));
    }
    QDir().mkpath(m_storageDir);
    m_storageFilePath = QDir(m_storageDir).filePath(QStringLiteral("coffeelab.json"));

    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &CoffeeLabEngine::timerChanged);

    loadFromDisk();
    ensureSampleData();
    setStatus(QStringLiteral("CoffeeLab hazır — tüm çekirdek ve demleme kayıtları yerelde saklanır."));
}

void CoffeeLabEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusChanged();
}

QStringList CoffeeLabEngine::brewMethods() const
{
    return {
        QStringLiteral("V60"),
        QStringLiteral("Chemex"),
        QStringLiteral("AeroPress"),
        QStringLiteral("French Press"),
        QStringLiteral("Espresso"),
        QStringLiteral("Moka Pot"),
        QStringLiteral("Türk Kahvesi"),
        QStringLiteral("Cold Brew"),
        QStringLiteral("Kalita Wave")
    };
}

QStringList CoffeeLabEngine::roastLevels() const
{
    return {
        QStringLiteral("Açık (Light)"),
        QStringLiteral("Orta-Açık (Light-Medium)"),
        QStringLiteral("Orta (Medium)"),
        QStringLiteral("Orta-Koyu (Medium-Dark)"),
        QStringLiteral("Koyu (Dark)")
    };
}

QStringList CoffeeLabEngine::processMethods() const
{
    return {
        QStringLiteral("Yıkanmış (Washed)"),
        QStringLiteral("Natürel (Natural)"),
        QStringLiteral("Honey"),
        QStringLiteral("Anaerobik")
    };
}

QStringList CoffeeLabEngine::extractionVerdicts() const
{
    return {
        QStringLiteral("Dengeli (Sweet Spot)"),
        QStringLiteral("Eksik / Ekşi (Under-extracted)"),
        QStringLiteral("Aşırı / Acı (Over-extracted)")
    };
}

QStringList CoffeeLabEngine::moodOptions() const
{
    return {
        QStringLiteral("Canlı & Enerji Verici"),
        QStringLiteral("Yumuşak & Rahatlatıcı"),
        QStringLiteral("Yoğun & Güçlü"),
        QStringLiteral("Meyvemsi & Ferah"),
        QStringLiteral("Çikolata & Tatlı Notalı"),
        QStringLiteral("Sütlü & Kremamsı"),
        QStringLiteral("Geleneksel & Köpüklü"),
        QStringLiteral("Akşam / Düşük Kafein")
    };
}

void CoffeeLabEngine::ensureSampleData()
{
    if (m_beans.isEmpty()) {
        CoffeeBean b;
        b.id = QStringLiteral("bean-sample-eth");
        b.name = QStringLiteral("Etiyopya Yirgacheffe Worka");
        b.roaster = QStringLiteral("Yerel Kavurucu");
        b.origin = QStringLiteral("Etiyopya · Gedeb");
        b.process = QStringLiteral("Yıkanmış (Washed)");
        b.roastLevel = QStringLiteral("Açık (Light)");
        b.roastDateIso = QDate::currentDate().addDays(-10).toString(Qt::ISODate);
        b.gramsRemaining = 220.0;
        b.tastingNotes = QStringLiteral("Bergamot, yasemin, şeftali, temiz bitiş");
        m_beans.append(b);
        m_activeBeanId = b.id;

        BrewLog l1;
        l1.id = QStringLiteral("brew-sample-1");
        l1.beanId = b.id;
        l1.beanName = b.name;
        l1.method = QStringLiteral("V60");
        l1.doseGrams = 15.0;
        l1.waterMl = 240.0;
        l1.waterTempC = 92.0;
        l1.grindSetting = QStringLiteral("24 klik (Orta)");
        l1.durationSec = 140;
        l1.extractionVerdict = QStringLiteral("Eksik / Ekşi (Under-extracted)");
        l1.acidity = 5; l1.sweetness = 2; l1.body = 2; l1.aftertaste = 3; l1.balance = 3;
        l1.overallScore = 7.2;
        l1.flavorTags = QStringLiteral("Limon, hafif sulu");
        l1.notes = QStringLiteral("İlk deneme: biraz hızlı aktı, bir sonrakinde 2 klik inceleştir.");
        l1.timestampIso = QDateTime::currentDateTimeUtc().addDays(-1).toString(Qt::ISODate);

        BrewLog l2;
        l2.id = QStringLiteral("brew-sample-2");
        l2.beanId = b.id;
        l2.beanName = b.name;
        l2.method = QStringLiteral("V60");
        l2.doseGrams = 15.0;
        l2.waterMl = 240.0;
        l2.waterTempC = 94.0;
        l2.grindSetting = QStringLiteral("21 klik (Orta-İnce)");
        l2.durationSec = 168;
        l2.extractionVerdict = QStringLiteral("Dengeli (Sweet Spot)");
        l2.acidity = 4; l2.sweetness = 5; l2.body = 4; l2.aftertaste = 5; l2.balance = 5;
        l2.overallScore = 9.1;
        l2.flavorTags = QStringLiteral("Bergamot, şeftali, bal tatlılığı");
        l2.notes = QStringLiteral("21 klik + 94°C ile tatlılık açıldı — referans reçete!");
        l2.isReference = true;
        l2.timestampIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

        m_brews.append(l2);
        m_brews.append(l1);
        m_compareBrewAId = l1.id;
        m_compareBrewBId = l2.id;
        saveToDisk();
    } else {
        if (m_activeBeanId.isEmpty()) m_activeBeanId = m_beans.first().id;
        if (m_compareBrewAId.isEmpty() && !m_brews.isEmpty()) m_compareBrewAId = m_brews.first().id;
        if (m_compareBrewBId.isEmpty() && m_brews.size() > 1) m_compareBrewBId = m_brews[1].id;
    }
}

QString CoffeeLabEngine::evaluateRoastFreshness(const QString &roastDateIso, const QDate &referenceDate)
{
    const QDate rd = QDate::fromString(roastDateIso.trimmed(), Qt::ISODate);
    if (!rd.isValid()) return QStringLiteral("Kavurma tarihi yok");
    const qint64 days = rd.daysTo(referenceDate);
    if (days < 0) return QStringLiteral("İleri tarih");
    if (days <= 4) return QStringLiteral("%1 gün — Çok taze (Degassing devam ediyor)").arg(days);
    if (days <= 28) return QStringLiteral("%1 gün — İdeal demleme penceresi ✓").arg(days);
    if (days <= 60) return QStringLiteral("%1 gün — Aromalar yumuşuyor").arg(days);
    return QStringLiteral("%1 gün — Bayatlamaya başlamış").arg(days);
}

QVariantMap CoffeeLabEngine::beanToVariantMap(const CoffeeBean &b) const
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), b.id);
    m.insert(QStringLiteral("name"), b.name);
    m.insert(QStringLiteral("roaster"), b.roaster);
    m.insert(QStringLiteral("origin"), b.origin);
    m.insert(QStringLiteral("process"), b.process);
    m.insert(QStringLiteral("roastLevel"), b.roastLevel);
    m.insert(QStringLiteral("roastDate"), b.roastDateIso);
    m.insert(QStringLiteral("freshness"), evaluateRoastFreshness(b.roastDateIso));
    m.insert(QStringLiteral("gramsRemaining"), b.gramsRemaining);
    m.insert(QStringLiteral("tastingNotes"), b.tastingNotes);
    return m;
}

QVariantMap CoffeeLabEngine::brewToVariantMap(const BrewLog &b) const
{
    const QVariantMap ratioMap = calculateBrewRatio(b.doseGrams, b.waterMl);
    const QDateTime localTs = QDateTime::fromString(b.timestampIso, Qt::ISODate).toLocalTime();
    QVariantMap m;
    m.insert(QStringLiteral("id"), b.id);
    m.insert(QStringLiteral("beanId"), b.beanId);
    m.insert(QStringLiteral("beanName"), b.beanName);
    m.insert(QStringLiteral("method"), b.method);
    m.insert(QStringLiteral("doseGrams"), b.doseGrams);
    m.insert(QStringLiteral("waterMl"), b.waterMl);
    m.insert(QStringLiteral("ratio"), ratioMap.value(QStringLiteral("ratio")).toDouble());
    m.insert(QStringLiteral("ratioLabel"), ratioMap.value(QStringLiteral("label")).toString());
    m.insert(QStringLiteral("waterTempC"), b.waterTempC);
    m.insert(QStringLiteral("grindSetting"), b.grindSetting);
    m.insert(QStringLiteral("durationSec"), b.durationSec);
    m.insert(QStringLiteral("durationText"), formatSecMmSs(b.durationSec));
    m.insert(QStringLiteral("extractionVerdict"), b.extractionVerdict);
    m.insert(QStringLiteral("dialInAdvice"), dialInAdvice(b.extractionVerdict, b.method, b.waterTempC));
    m.insert(QStringLiteral("acidity"), b.acidity);
    m.insert(QStringLiteral("sweetness"), b.sweetness);
    m.insert(QStringLiteral("body"), b.body);
    m.insert(QStringLiteral("aftertaste"), b.aftertaste);
    m.insert(QStringLiteral("balance"), b.balance);
    m.insert(QStringLiteral("overallScore"), b.overallScore);
    m.insert(QStringLiteral("flavorTags"), b.flavorTags);
    m.insert(QStringLiteral("notes"), b.notes);
    m.insert(QStringLiteral("isReference"), b.isReference);
    m.insert(QStringLiteral("timeLabel"), localTs.isValid() ? localTs.toString(QStringLiteral("dd.MM HH:mm")) : b.timestampIso);
    return m;
}

QVariantList CoffeeLabEngine::beans() const
{
    QVariantList out;
    for (const auto &b : m_beans) out.append(beanToVariantMap(b));
    return out;
}

QVariantMap CoffeeLabEngine::activeBean() const
{
    for (const auto &b : m_beans) {
        if (b.id == m_activeBeanId) return beanToVariantMap(b);
    }
    return m_beans.isEmpty() ? QVariantMap{} : beanToVariantMap(m_beans.first());
}

QVariantList CoffeeLabEngine::brews() const
{
    QVariantList out;
    for (const auto &b : m_brews) out.append(brewToVariantMap(b));
    return out;
}

QVariantMap CoffeeLabEngine::labStats() const
{
    double avgScore = 0.0;
    int refCount = 0;
    for (const auto &b : m_brews) {
        avgScore += b.overallScore;
        if (b.isReference) ++refCount;
    }
    if (!m_brews.isEmpty()) avgScore /= static_cast<double>(m_brews.size());
    QVariantMap m;
    m.insert(QStringLiteral("beanCount"), m_beans.size());
    m.insert(QStringLiteral("brewCount"), m_brews.size());
    m.insert(QStringLiteral("referenceCount"), refCount);
    m.insert(QStringLiteral("avgScore"), QString::number(avgScore, 'f', 1));
    m.insert(QStringLiteral("favoriteCafeCount"), m_favoriteCafes.size());
    return m;
}

// --- Bean CRUD ---

QString CoffeeLabEngine::addBean(const QString &name,
                                 const QString &roaster,
                                 const QString &origin,
                                 const QString &process,
                                 const QString &roastLevel,
                                 const QString &roastDateIso,
                                 double gramsRemaining,
                                 const QString &tastingNotes)
{
    if (name.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Çekirdek adı boş olamaz."));
        return {};
    }
    CoffeeBean b;
    b.id = QStringLiteral("bean-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    b.name = name.trimmed();
    b.roaster = roaster.trimmed().isEmpty() ? QStringLiteral("Belirtilmedi") : roaster.trimmed();
    b.origin = origin.trimmed().isEmpty() ? QStringLiteral("Karışım / Blend") : origin.trimmed();
    b.process = process.trimmed().isEmpty() ? QStringLiteral("Yıkanmış (Washed)") : process.trimmed();
    b.roastLevel = roastLevel.trimmed().isEmpty() ? QStringLiteral("Orta (Medium)") : roastLevel.trimmed();
    b.roastDateIso = QDate::fromString(roastDateIso.trimmed(), Qt::ISODate).isValid()
        ? roastDateIso.trimmed()
        : QDate::currentDate().toString(Qt::ISODate);
    b.gramsRemaining = std::max(0.0, gramsRemaining);
    b.tastingNotes = tastingNotes.trimmed();

    m_beans.prepend(b);
    m_activeBeanId = b.id;
    saveToDisk();
    setStatus(QStringLiteral("Çekirdek eklendi: %1").arg(b.name));
    emit dataChanged();
    return b.id;
}

bool CoffeeLabEngine::selectBean(const QString &beanId)
{
    for (const auto &b : m_beans) {
        if (b.id == beanId) {
            m_activeBeanId = beanId;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CoffeeLabEngine::adjustBeanGrams(const QString &beanId, double deltaGrams)
{
    for (auto &b : m_beans) {
        if (b.id == beanId) {
            b.gramsRemaining = std::max(0.0, b.gramsRemaining + deltaGrams);
            saveToDisk();
            setStatus(QStringLiteral("%1 kalan gramajı güncellendi: %2 g")
                          .arg(b.name)
                          .arg(QString::number(b.gramsRemaining, 'f', 0)));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CoffeeLabEngine::deleteBean(const QString &beanId)
{
    for (int i = 0; i < m_beans.size(); ++i) {
        if (m_beans[i].id == beanId) {
            m_beans.removeAt(i);
            if (m_activeBeanId == beanId) {
                m_activeBeanId = m_beans.isEmpty() ? QString() : m_beans.first().id;
            }
            saveToDisk();
            setStatus(QStringLiteral("Çekirdek silindi."));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

// --- Live Brew Timer ---

void CoffeeLabEngine::startBrewTimer()
{
    if (m_brewTimerRunning) return;
    m_brewTimerRunning = true;
    m_brewStartedAt = QDateTime::currentDateTimeUtc();
    if (!m_tickTimer.isActive()) m_tickTimer.start();
    setStatus(QStringLiteral("Demleme kronometresi başlatıldı."));
    emit timerChanged();
}

int CoffeeLabEngine::stopBrewTimer()
{
    if (m_brewTimerRunning) {
        m_accumulatedTimerSec += static_cast<int>(std::max<qint64>(0, m_brewStartedAt.secsTo(QDateTime::currentDateTimeUtc())));
        m_brewTimerRunning = false;
        m_tickTimer.stop();
        emit timerChanged();
    }
    return m_accumulatedTimerSec;
}

void CoffeeLabEngine::resetBrewTimer()
{
    m_brewTimerRunning = false;
    m_accumulatedTimerSec = 0;
    m_tickTimer.stop();
    emit timerChanged();
}

int CoffeeLabEngine::brewTimerSeconds() const
{
    int secs = m_accumulatedTimerSec;
    if (m_brewTimerRunning && m_brewStartedAt.isValid()) {
        secs += static_cast<int>(std::max<qint64>(0, m_brewStartedAt.secsTo(QDateTime::currentDateTimeUtc())));
    }
    return secs;
}

QString CoffeeLabEngine::brewTimerText() const
{
    return formatSecMmSs(brewTimerSeconds());
}

QString CoffeeLabEngine::brewPhaseLabel() const
{
    const int s = brewTimerSeconds();
    if (!m_brewTimerRunning && s == 0) return QStringLiteral("Hazır — Başlatıldığında 45 sn Blooming takibi");
    if (s <= 45) return QStringLiteral("Aşama 1: Blooming (Ön-ıslatma · 0:00–0:45)");
    if (s <= 110) return QStringLiteral("Aşama 2: Ana Döküş (Dairesel · 0:45–1:50)");
    if (s <= 180) return QStringLiteral("Aşama 3: Tamamlama & Süzülme (1:50–3:00)");
    return QStringLiteral("Uzun Demleme / Süzülme Tamamlanıyor");
}

// --- Brew Logging ---

QString CoffeeLabEngine::logBrew(const QString &beanId,
                                 const QString &method,
                                 double doseGrams,
                                 double waterMl,
                                 double waterTempC,
                                 const QString &grindSetting,
                                 int durationSec,
                                 const QString &extractionVerdict,
                                 int acidity,
                                 int sweetness,
                                 int body,
                                 int aftertaste,
                                 int balance,
                                 double overallScore,
                                 const QString &flavorTags,
                                 const QString &notes,
                                 bool isReference)
{
    BrewLog log;
    log.id = QStringLiteral("brew-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    log.beanId = beanId.isEmpty() ? m_activeBeanId : beanId;
    log.beanName = QStringLiteral("Seçili Çekirdek");
    for (auto &b : m_beans) {
        if (b.id == log.beanId) {
            log.beanName = b.name;
            b.gramsRemaining = std::max(0.0, b.gramsRemaining - std::max(0.0, doseGrams));
            break;
        }
    }
    log.method = method.trimmed().isEmpty() ? QStringLiteral("V60") : method.trimmed();
    log.doseGrams = std::max(1.0, doseGrams);
    log.waterMl = std::max(10.0, waterMl);
    log.waterTempC = std::clamp(waterTempC, 4.0, 100.0);
    log.grindSetting = grindSetting.trimmed().isEmpty() ? QStringLiteral("Orta") : grindSetting.trimmed();
    log.durationSec = std::max(5, durationSec);
    log.extractionVerdict = extractionVerdict.trimmed().isEmpty()
        ? QStringLiteral("Dengeli (Sweet Spot)")
        : extractionVerdict.trimmed();
    log.acidity = std::clamp(acidity, 1, 5);
    log.sweetness = std::clamp(sweetness, 1, 5);
    log.body = std::clamp(body, 1, 5);
    log.aftertaste = std::clamp(aftertaste, 1, 5);
    log.balance = std::clamp(balance, 1, 5);
    log.overallScore = std::clamp(overallScore, 1.0, 10.0);
    log.flavorTags = flavorTags.trimmed();
    log.notes = notes.trimmed();
    log.isReference = isReference;
    log.timestampIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    m_brews.prepend(log);
    if (m_compareBrewAId.isEmpty()) {
        m_compareBrewAId = log.id;
    } else if (m_compareBrewBId.isEmpty()) {
        m_compareBrewBId = log.id;
    } else {
        m_compareBrewBId = m_compareBrewAId;
        m_compareBrewAId = log.id;
    }
    saveToDisk();
    setStatus(QStringLiteral("%1 demlemesi kaydedildi (Skor: %2/10).").arg(log.method, QString::number(log.overallScore, 'f', 1)));
    emit dataChanged();
    emit compareChanged();
    return log.id;
}

bool CoffeeLabEngine::toggleBrewReference(const QString &brewId)
{
    for (auto &b : m_brews) {
        if (b.id == brewId) {
            b.isReference = !b.isReference;
            saveToDisk();
            emit dataChanged();
            emit compareChanged();
            return true;
        }
    }
    return false;
}

bool CoffeeLabEngine::deleteBrew(const QString &brewId)
{
    for (int i = 0; i < m_brews.size(); ++i) {
        if (m_brews[i].id == brewId) {
            m_brews.removeAt(i);
            saveToDisk();
            setStatus(QStringLiteral("Demleme kaydı silindi."));
            emit dataChanged();
            emit compareChanged();
            return true;
        }
    }
    return false;
}

// --- Side-by-side A/B Comparison ---

const CoffeeLabEngine::BrewLog *CoffeeLabEngine::findBrewById(const QString &id) const
{
    for (const auto &b : m_brews) {
        if (b.id == id) return &b;
    }
    return nullptr;
}

void CoffeeLabEngine::setCompareBrewAId(const QString &id)
{
    if (m_compareBrewAId == id) return;
    m_compareBrewAId = id;
    emit compareChanged();
}

void CoffeeLabEngine::setCompareBrewBId(const QString &id)
{
    if (m_compareBrewBId == id) return;
    m_compareBrewBId = id;
    emit compareChanged();
}

QVariantMap CoffeeLabEngine::compareBrewA() const
{
    const BrewLog *b = findBrewById(m_compareBrewAId);
    return b ? brewToVariantMap(*b) : QVariantMap{};
}

QVariantMap CoffeeLabEngine::compareBrewB() const
{
    const BrewLog *b = findBrewById(m_compareBrewBId);
    return b ? brewToVariantMap(*b) : QVariantMap{};
}

QVariantMap CoffeeLabEngine::compareDelta() const
{
    const BrewLog *a = findBrewById(m_compareBrewAId);
    const BrewLog *b = findBrewById(m_compareBrewBId);
    if (!a || !b) return {};

    const double ratioA = a->waterMl / std::max(1.0, a->doseGrams);
    const double ratioB = b->waterMl / std::max(1.0, b->doseGrams);
    const double dTemp = b->waterTempC - a->waterTempC;
    const int dDur = b->durationSec - a->durationSec;
    const double dScore = b->overallScore - a->overallScore;
    const double dRatio = ratioB - ratioA;

    auto fmtSigned = [](double v, const QString &unit, int dec = 1) {
        return QStringLiteral("%1%2 %3")
            .arg(v >= 0 ? QStringLiteral("+") : QStringLiteral(""))
            .arg(QString::number(v, 'f', dec), unit);
    };

    QVariantMap out;
    out.insert(QStringLiteral("deltaTempText"), fmtSigned(dTemp, QStringLiteral("°C"), 1));
    out.insert(QStringLiteral("deltaDurationText"), QStringLiteral("%1%2 sn").arg(dDur >= 0 ? QStringLiteral("+") : QStringLiteral("")).arg(dDur));
    out.insert(QStringLiteral("deltaRatioText"), fmtSigned(dRatio, QStringLiteral(""), 1));
    out.insert(QStringLiteral("deltaScoreText"), fmtSigned(dScore, QStringLiteral("puan"), 1));
    out.insert(QStringLiteral("winner"),
               std::abs(dScore) < 0.05
                   ? QStringLiteral("Berabere")
                   : (dScore > 0 ? QStringLiteral("Demleme B önde (+%1)").arg(QString::number(dScore, 'f', 1))
                                 : QStringLiteral("Demleme A önde (+%1)").arg(QString::number(-dScore, 'f', 1))));
    return out;
}

// --- Dial-In, Ratio & Mood Recommendation ---

QString CoffeeLabEngine::dialInAdvice(const QString &extractionVerdict, const QString &method, double waterTempC)
{
    if (extractionVerdict.contains(QStringLiteral("Eksik"), Qt::CaseInsensitive)
        || extractionVerdict.contains(QStringLiteral("Ekşi"), Qt::CaseInsensitive)) {
        if (method == QStringLiteral("Espresso")) {
            return QStringLiteral("Eksik ekstraksiyon: Öğütmeyi 1–2 kademe inceltin, süreyi 28–30 sn bandına çekin veya çıktıyı 1:2.2 oranına uzatın.");
        }
        return QStringLiteral("Eksik ekstraksiyon: Öğütmeyi 1–2 klik inceltin, su sıcaklığını %1 °C civarına yükseltin ve toplam demleme süresini +15–20 sn uzatın.")
            .arg(QString::number(std::min(96.0, waterTempC + 2.0), 'f', 0));
    }
    if (extractionVerdict.contains(QStringLiteral("Aşırı"), Qt::CaseInsensitive)
        || extractionVerdict.contains(QStringLiteral("Acı"), Qt::CaseInsensitive)) {
        return QStringLiteral("Aşırı ekstraksiyon: Öğütmeyi 1–2 klik kalınlaştırın, su sıcaklığını %1 °C bandına düşürün veya döküş/temas süresini kısaltın.")
            .arg(QString::number(std::max(86.0, waterTempC - 2.0), 'f', 0));
    }
    return QStringLiteral("Sweet Spot! Bu parametre dengeli ekstraksiyon sağladı — çekirdeğin Referans Reçetesi olarak işaretleyebilirsiniz.");
}

QVariantMap CoffeeLabEngine::calculateBrewRatio(double doseGrams, double waterMl)
{
    const double d = std::max(0.1, doseGrams);
    const double ratio = waterMl / d;
    QVariantMap m;
    m.insert(QStringLiteral("ratio"), ratio);
    m.insert(QStringLiteral("label"), QStringLiteral("1:%1").arg(QString::number(ratio, 'f', 1)));
    return m;
}

QVariantMap CoffeeLabEngine::recommendForMood(const QString &mood,
                                              const QString &tempPref,
                                              const QString &milkPref,
                                              const QString &caffeinePref)
{
    const bool isCold = tempPref.contains(QStringLiteral("Soğuk"), Qt::CaseInsensitive)
        || tempPref.contains(QStringLiteral("Buz"), Qt::CaseInsensitive);
    const bool isMilk = milkPref.contains(QStringLiteral("Süt"), Qt::CaseInsensitive);
    const bool isLowCaf = caffeinePref.contains(QStringLiteral("Düşük"), Qt::CaseInsensitive)
        || mood.contains(QStringLiteral("Akşam"), Qt::CaseInsensitive);

    QString drink;
    QString bean;
    QString method;
    double dose = 15.0;
    double water = 240.0;
    double temp = 93.0;
    QString reason;

    if (isLowCaf) {
        drink = isMilk ? QStringLiteral("Decaf Flat White / Sütlü Filtre") : QStringLiteral("Swiss Water Decaf V60");
        bean = QStringLiteral("Kolombiya Sugarcane Decaf · Orta Kavrum (Karamel & Fındık)");
        method = isMilk ? QStringLiteral("Espresso") : QStringLiteral("V60");
        dose = isMilk ? 18.0 : 15.0;
        water = isMilk ? 36.0 : 240.0;
        temp = 91.0;
        reason = QStringLiteral("Akşam saatlerinde uyku düzenini bozmadan yumuşak, tatlı bir kahve keyfi sunar.");
    } else if (mood.contains(QStringLiteral("Geleneksel"), Qt::CaseInsensitive)) {
        drink = QStringLiteral("Klasik Bol Köpüklü Türk Kahvesi");
        bean = QStringLiteral("Brezilya Santos / Yemen · Orta Kavrum (Kakao & Baharat)");
        method = QStringLiteral("Türk Kahvesi");
        dose = 7.0; water = 65.0; temp = 65.0;
        reason = QStringLiteral("Yoğun gövde, zengin aroma ve geleneksel ritüel için 1:9 oranında yavaş cezve demlemesi.");
    } else if (isCold && mood.contains(QStringLiteral("Meyvemsi"), Qt::CaseInsensitive)) {
        drink = QStringLiteral("Japanese Iced V60 (Flash Brew)");
        bean = QStringLiteral("Etiyopya veya Kenya · Açık Kavrum · Yıkanmış (Narenciye & Çiçeksi)");
        method = QStringLiteral("V60");
        dose = 18.0; water = 270.0; temp = 94.0;
        reason = QStringLiteral("150 ml sıcak suyla doğrudan 120 g buz üzerine demlenir; tüm meyvemsi aromaları taze biçimde kilitler.");
    } else if (isCold) {
        drink = isMilk ? QStringLiteral("Iced Cold Brew Latte") : QStringLiteral("Klasik Cold Brew");
        bean = QStringLiteral("Brezilya veya Guatemala · Orta Kavrum (Çikolata & Karamel)");
        method = QStringLiteral("Cold Brew");
        dose = 40.0; water = 480.0; temp = 10.0;
        reason = QStringLiteral("Soğuk demleme düşük asidite ve pürüzsüz, ferahlatıcı tatlılık sağlar.");
    } else if (isMilk || mood.contains(QStringLiteral("Sütlü"), Qt::CaseInsensitive)) {
        drink = QStringLiteral("Flat White / Moka Pot Cortado");
        bean = QStringLiteral("Brezilya + Kolombiya · Orta-Koyu Kavrum (Fındık, Sütlü Çikolata)");
        method = QStringLiteral("Moka Pot");
        dose = 18.0; water = 120.0; temp = 90.0;
        reason = QStringLiteral("Orta-koyu gövdeli çekirdekler sütün doğal tatlılığıyla kaybolmadan kremamsı bir denge kurar.");
    } else if (mood.contains(QStringLiteral("Yoğun"), Qt::CaseInsensitive)) {
        drink = QStringLiteral("Double Espresso / Yoğun AeroPress");
        bean = QStringLiteral("Guatemala Antigua veya Sumatra · Orta-Koyu Kavrum");
        method = QStringLiteral("Espresso");
        dose = 18.0; water = 36.0; temp = 92.0;
        reason = QStringLiteral("Yüksek gövde ve belirgin bitter çikolata bitişiyle güçlü bir uyanıklık sağlar.");
    } else if (mood.contains(QStringLiteral("Canlı"), Qt::CaseInsensitive)) {
        drink = QStringLiteral("Parlak Asiditeli V60 Pour-Over");
        bean = QStringLiteral("Kenya AA veya Etiyopya Yirgacheffe · Açık Kavrum (Yıkanmış)");
        method = QStringLiteral("V60");
        dose = 16.0; water = 255.0; temp = 94.0;
        reason = QStringLiteral("Canlı narenciye asiditesi ve yüksek berraklık zihni tazeler.");
    } else if (mood.contains(QStringLiteral("Çikolata"), Qt::CaseInsensitive)) {
        drink = QStringLiteral("Dolgun Gövdeli French Press / Kalita");
        bean = QStringLiteral("Kolombiya Huila veya Brezilya Cerrado · Orta Kavrum (Natürel/Honey)");
        method = QStringLiteral("French Press");
        dose = 18.0; water = 270.0; temp = 92.0;
        reason = QStringLiteral("Metal filtre kahve yağlarını koruyarak kakao, karamel ve fındık notalarını öne çıkarır.");
    } else {
        drink = QStringLiteral("İpeksi & Dengeli Chemex Filtre");
        bean = QStringLiteral("Kosta Rika Honey · Orta-Açık Kavrum (Bal, Badem, Yumuşak Meyve)");
        method = QStringLiteral("Chemex");
        dose = 20.0; water = 320.0; temp = 93.0;
        reason = QStringLiteral("Kalın filtre sayesinde acılıktan uzak, sakin ve yumuşak içimli bir fincan verir.");
    }

    QVariantMap out;
    out.insert(QStringLiteral("drink"), drink);
    out.insert(QStringLiteral("bean"), bean);
    out.insert(QStringLiteral("method"), method);
    out.insert(QStringLiteral("doseGrams"), dose);
    out.insert(QStringLiteral("waterMl"), water);
    out.insert(QStringLiteral("waterTempC"), temp);
    out.insert(QStringLiteral("reason"), reason);
    return out;
}

QStringList CoffeeLabEngine::turkeyCities() const
{
    QStringList out;
    out.reserve(static_cast<int>(std::size(kTurkeyLocations)));
    for (const auto &entry : kTurkeyLocations) {
        out.append(QString::fromUtf8(entry.city));
    }
    return out;
}

QStringList CoffeeLabEngine::districtsForCity(const QString &city) const
{
    const QString target = city.trimmed();
    for (const auto &entry : kTurkeyLocations) {
        if (QString::fromUtf8(entry.city).compare(target, Qt::CaseInsensitive) == 0) {
            return QString::fromUtf8(entry.districtsPipe).split(QLatin1Char('|'), Qt::SkipEmptyParts);
        }
    }
    return {QStringLiteral("Merkez")};
}

QStringList CoffeeLabEngine::currentCityDistricts() const
{
    return districtsForCity(m_selectedCity);
}

void CoffeeLabEngine::setSelectedCity(const QString &city)
{
    const QString clean = city.trimmed();
    if (clean.isEmpty() || m_selectedCity == clean) return;
    m_selectedCity = clean;
    const QStringList dists = districtsForCity(m_selectedCity);
    m_selectedDistrict = dists.isEmpty() ? QStringLiteral("Merkez") : dists.first();
    m_neighborhoods = {QStringLiteral("Tüm İlçe")};
    m_selectedNeighborhood = QStringLiteral("Tüm İlçe");
    emit locationChanged();
    emit neighborhoodsChanged();
    fetchNeighborhoodsForCurrentDistrict();
}

void CoffeeLabEngine::setSelectedDistrict(const QString &district)
{
    const QString clean = district.trimmed();
    if (clean.isEmpty() || m_selectedDistrict == clean) return;
    m_selectedDistrict = clean;
    m_neighborhoods = {QStringLiteral("Tüm İlçe")};
    m_selectedNeighborhood = QStringLiteral("Tüm İlçe");
    emit locationChanged();
    emit neighborhoodsChanged();
    fetchNeighborhoodsForCurrentDistrict();
}

void CoffeeLabEngine::setSelectedNeighborhood(const QString &neighborhood)
{
    const QString clean = neighborhood.trimmed();
    if (clean.isEmpty() || m_selectedNeighborhood == clean) return;
    m_selectedNeighborhood = clean;
    emit neighborhoodsChanged();
}

QStringList CoffeeLabEngine::parseOverpassNeighborhoodsJson(const QByteArray &jsonBytes)
{
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) return {QStringLiteral("Tüm İlçe")};
    const QJsonArray elements = doc.object().value(QStringLiteral("elements")).toArray();

    QStringList names;
    for (const QJsonValue &v : elements) {
        const QString n = v.toObject().value(QStringLiteral("tags")).toObject().value(QStringLiteral("name")).toString().trimmed();
        if (!n.isEmpty() && !names.contains(n, Qt::CaseInsensitive)) {
            names.append(n);
        }
    }
    std::sort(names.begin(), names.end(), [](const QString &a, const QString &b) {
        return QString::localeAwareCompare(a, b) < 0;
    });
    names.prepend(QStringLiteral("Tüm İlçe"));
    return names;
}

void CoffeeLabEngine::fetchNeighborhoodsForCurrentDistrict()
{
    const QString city = m_selectedCity.trimmed();
    const QString dist = m_selectedDistrict.trimmed();
    if (city.isEmpty() || dist.isEmpty()) return;

    m_neighborhoodsBusy = true;
    emit neighborhoodsChanged();

    const QString areaLabel = dist + QStringLiteral(", ") + city;
    QUrl url(QStringLiteral("https://nominatim.openstreetmap.org/search"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("q"), areaLabel + QStringLiteral(", Türkiye"));
    q.addQueryItem(QStringLiteral("format"), QStringLiteral("json"));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("1"));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolCoffeeLab/0.1.0 (Zethropol OS)"));
    req.setTransferTimeout(10000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, city, dist]() {
        reply->deleteLater();
        if (m_selectedCity != city || m_selectedDistrict != dist) {
            return; // selection changed while in-flight
        }
        if (reply->error() != QNetworkReply::NoError) {
            m_neighborhoodsBusy = false;
            emit neighborhoodsChanged();
            return;
        }
        const QJsonArray arr = QJsonDocument::fromJson(reply->readAll()).array();
        if (arr.isEmpty()) {
            m_neighborhoodsBusy = false;
            emit neighborhoodsChanged();
            return;
        }
        const QJsonObject first = arr.first().toObject();
        const double lat = first.value(QStringLiteral("lat")).toString().toDouble();
        const double lon = first.value(QStringLiteral("lon")).toString().toDouble();

        const QString ovQuery = QStringLiteral(
            "[out:json][timeout:12];("
            "node[\"place\"~\"neighbourhood|suburb|quarter\"](around:6000,%1,%2);"
            "relation[\"admin_level\"=\"8\"](around:6000,%1,%2);"
            ");out tags;")
            .arg(QString::number(lat, 'f', 6))
            .arg(QString::number(lon, 'f', 6));

        QNetworkRequest ovReq(QUrl(QStringLiteral("https://overpass-api.de/api/interpreter")));
        ovReq.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolCoffeeLab/0.1.0 (Zethropol OS)"));
        ovReq.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
        ovReq.setTransferTimeout(12000);

        QUrlQuery postData;
        postData.addQueryItem(QStringLiteral("data"), ovQuery);
        QNetworkReply *ovReply = m_nam.post(ovReq, postData.toString(QUrl::FullyEncoded).toUtf8());
        connect(ovReply, &QNetworkReply::finished, this, [this, ovReply, city, dist]() {
            ovReply->deleteLater();
            if (m_selectedCity != city || m_selectedDistrict != dist) {
                return;
            }
            m_neighborhoodsBusy = false;
            if (ovReply->error() == QNetworkReply::NoError) {
                m_neighborhoods = parseOverpassNeighborhoodsJson(ovReply->readAll());
                if (!m_neighborhoods.contains(m_selectedNeighborhood)) {
                    m_selectedNeighborhood = QStringLiteral("Tüm İlçe");
                }
            }
            emit neighborhoodsChanged();
        });
    });
}

QString CoffeeLabEngine::buildCafeMapUrl(const QString &name, double lat, double lon)
{
    const QString coords = QStringLiteral("%1,%2")
        .arg(QString::number(lat, 'f', 6))
        .arg(QString::number(lon, 'f', 6));
    QUrl url(QStringLiteral("https://www.google.com/maps/search/"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("api"), QStringLiteral("1"));
    const QString queryStr = name.trimmed().isEmpty()
        ? coords
        : (name.trimmed() + QStringLiteral(" ") + coords);
    q.addQueryItem(QStringLiteral("query"), queryStr);
    url.setQuery(q);
    return url.toString();
}

void CoffeeLabEngine::openCafeInBrowser(const QString &name, double lat, double lon)
{
    const QString urlStr = buildCafeMapUrl(name, lat, lon);
    QDesktopServices::openUrl(QUrl(urlStr));
    setStatus(QStringLiteral("Tarayıcıda harita açılıyor: %1").arg(name.trimmed()));
}

// --- OpenStreetMap Nominatim + Overpass Nearby Cafes ---

QVariantList CoffeeLabEngine::parseOverpassCafesJson(const QByteArray &jsonBytes, double centerLat, double centerLon)
{
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) return {};
    const QJsonArray elements = doc.object().value(QStringLiteral("elements")).toArray();

    struct CafeRow {
        QVariantMap map;
        double distM = 0.0;
    };
    QList<CafeRow> rows;

    for (const QJsonValue &v : elements) {
        const QJsonObject o = v.toObject();
        const QJsonObject tags = o.value(QStringLiteral("tags")).toObject();
        const QString name = tags.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) continue;

        double lat = o.value(QStringLiteral("lat")).toDouble(0.0);
        double lon = o.value(QStringLiteral("lon")).toDouble(0.0);
        if (lat == 0.0 && lon == 0.0 && o.contains(QStringLiteral("center"))) {
            const QJsonObject c = o.value(QStringLiteral("center")).toObject();
            lat = c.value(QStringLiteral("lat")).toDouble(0.0);
            lon = c.value(QStringLiteral("lon")).toDouble(0.0);
        }
        if (lat == 0.0 && lon == 0.0) continue;

        const double distM = haversineMeters(centerLat, centerLon, lat, lon);
        QStringList addrParts;
        const QString street = tags.value(QStringLiteral("addr:street")).toString().trimmed();
        const QString house = tags.value(QStringLiteral("addr:housenumber")).toString().trimmed();
        const QString suburb = tags.value(QStringLiteral("addr:suburb")).toString().trimmed();
        if (!street.isEmpty()) addrParts << (house.isEmpty() ? street : (street + QStringLiteral(" No:") + house));
        if (!suburb.isEmpty()) addrParts << suburb;
        const QString address = addrParts.isEmpty() ? QStringLiteral("Harita konumu mevcut") : addrParts.join(QStringLiteral(", "));

        QStringList badges;
        if (tags.value(QStringLiteral("shop")).toString() == QStringLiteral("coffee")) badges << QStringLiteral("Kahve Dükkanı");
        else badges << QStringLiteral("Kafe");
        const QString hours = tags.value(QStringLiteral("opening_hours")).toString().trimmed();
        if (!hours.isEmpty()) badges << hours;
        if (tags.value(QStringLiteral("outdoor_seating")).toString() == QStringLiteral("yes")) badges << QStringLiteral("Açık Alan");
        if (tags.value(QStringLiteral("internet_access")).toString().contains(QStringLiteral("wlan"), Qt::CaseInsensitive)) badges << QStringLiteral("Wi-Fi");

        QVariantMap m;
        m.insert(QStringLiteral("name"), name);
        m.insert(QStringLiteral("address"), address);
        m.insert(QStringLiteral("badges"), badges.join(QStringLiteral(" · ")));
        m.insert(QStringLiteral("distanceMeters"), distM);
        m.insert(QStringLiteral("distanceText"), formatDistance(distM));
        m.insert(QStringLiteral("lat"), lat);
        m.insert(QStringLiteral("lon"), lon);
        rows.append({m, distM});
    }

    std::sort(rows.begin(), rows.end(), [](const CafeRow &a, const CafeRow &b) {
        return a.distM < b.distM;
    });

    QVariantList out;
    const int limit = std::min<int>(35, rows.size());
    for (int i = 0; i < limit; ++i) out.append(rows[i].map);
    return out;
}

void CoffeeLabEngine::searchNearbyCafes(const QString &city, const QString &district, const QString &neighborhood)
{
    const QString c = city.trimmed();
    const QString d = district.trimmed();
    const QString n = neighborhood.trimmed();
    if (c.isEmpty() && d.isEmpty()) {
        m_cafeSearchStatus = QStringLiteral("Lütfen bir İl ve İlçe seçin.");
        emit cafesChanged();
        return;
    }

    const bool hasNeighborhood = !n.isEmpty() && n != QStringLiteral("Tüm İlçe");
    const QString areaLabel = hasNeighborhood
        ? (n + QStringLiteral(", ") + d + QStringLiteral(", ") + c)
        : (d.isEmpty() ? c : (d + QStringLiteral(", ") + c));
    const int searchRadius = hasNeighborhood ? 1500 : 3000;

    m_cafeSearchBusy = true;
    m_cafeSearchStatus = QStringLiteral("'%1' konumu çözümleniyor (OpenStreetMap)...").arg(areaLabel);
    m_nearbyCafes.clear();
    emit cafesChanged();

    QUrl url(QStringLiteral("https://nominatim.openstreetmap.org/search"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("q"), areaLabel + QStringLiteral(", Türkiye"));
    q.addQueryItem(QStringLiteral("format"), QStringLiteral("json"));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("1"));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolCoffeeLab/0.1.0 (Zethropol OS)"));
    req.setTransferTimeout(12000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, searchRadius, areaLabel]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_cafeSearchBusy = false;
            m_cafeSearchStatus = QStringLiteral("Konum alınamadı (çevrimdışı veya ağ hatası): %1").arg(reply->errorString());
            emit cafesChanged();
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonArray arr = doc.array();
        if (arr.isEmpty()) {
            m_cafeSearchBusy = false;
            m_cafeSearchStatus = QStringLiteral("'%1' için konum bulunamadı.").arg(areaLabel);
            emit cafesChanged();
            return;
        }
        const QJsonObject first = arr.first().toObject();
        const double lat = first.value(QStringLiteral("lat")).toString().toDouble();
        const double lon = first.value(QStringLiteral("lon")).toString().toDouble();
        queryOverpassForCafes(lat, lon, searchRadius, areaLabel);
    });
}

void CoffeeLabEngine::queryOverpassForCafes(double lat, double lon, int radiusMeters, const QString &areaLabel)
{
    m_cafeSearchStatus = QStringLiteral("'%1' çevresindeki (%2) kahveciler aranıyor...")
                             .arg(areaLabel, formatDistance(radiusMeters));
    emit cafesChanged();

    const QString queryBody = QStringLiteral(
        "[out:json][timeout:15];("
        "node[\"amenity\"=\"cafe\"](around:%1,%2,%3);"
        "way[\"amenity\"=\"cafe\"](around:%1,%2,%3);"
        "node[\"shop\"=\"coffee\"](around:%1,%2,%3);"
        ");out center 40;")
        .arg(radiusMeters)
        .arg(QString::number(lat, 'f', 6))
        .arg(QString::number(lon, 'f', 6));

    QNetworkRequest req(QUrl(QStringLiteral("https://overpass-api.de/api/interpreter")));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolCoffeeLab/0.1.0 (Zethropol OS)"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    req.setTransferTimeout(18000);

    QUrlQuery postData;
    postData.addQueryItem(QStringLiteral("data"), queryBody);

    QNetworkReply *reply = m_nam.post(req, postData.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply, lat, lon, areaLabel]() {
        reply->deleteLater();
        m_cafeSearchBusy = false;
        if (reply->error() != QNetworkReply::NoError) {
            m_cafeSearchStatus = QStringLiteral("Kahveci listesi alınamadı: %1").arg(reply->errorString());
            emit cafesChanged();
            return;
        }
        m_nearbyCafes = parseOverpassCafesJson(reply->readAll(), lat, lon);
        m_cafeSearchStatus = m_nearbyCafes.isEmpty()
            ? QStringLiteral("'%1' için bu yarıçapta kayıtlı kahveci bulunamadı; yarıçapı artırmayı deneyin.").arg(areaLabel)
            : QStringLiteral("'%1' çevresinde %2 kahve mekanı bulundu (mesafeye göre sıralı).").arg(areaLabel).arg(m_nearbyCafes.size());
        emit cafesChanged();
    });
}

QVariantList CoffeeLabEngine::favoriteCafes() const
{
    QVariantList out;
    for (const auto &c : m_favoriteCafes) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), c.id);
        m.insert(QStringLiteral("name"), c.name);
        m.insert(QStringLiteral("address"), c.address);
        m.insert(QStringLiteral("cityDistrict"), c.cityDistrict);
        m.insert(QStringLiteral("lat"), c.lat);
        m.insert(QStringLiteral("lon"), c.lon);
        m.insert(QStringLiteral("notes"), c.notes);
        out.append(m);
    }
    return out;
}

bool CoffeeLabEngine::saveFavoriteCafe(const QString &name,
                                       const QString &address,
                                       const QString &cityDistrict,
                                       double lat,
                                       double lon,
                                       const QString &notes)
{
    if (name.trimmed().isEmpty()) return false;
    m_favoriteCafes.prepend({QStringLiteral("cafe-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                             name.trimmed(), address.trimmed(), cityDistrict.trimmed(), lat, lon, notes.trimmed()});
    saveToDisk();
    setStatus(QStringLiteral("Favori mekan kaydedildi: %1").arg(name.trimmed()));
    emit dataChanged();
    return true;
}

bool CoffeeLabEngine::deleteFavoriteCafe(const QString &favId)
{
    for (int i = 0; i < m_favoriteCafes.size(); ++i) {
        if (m_favoriteCafes[i].id == favId) {
            m_favoriteCafes.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

// --- 2-Level Coffee Knowledge Lab ---

QStringList CoffeeLabEngine::guideCategories() const
{
    return {
        QStringLiteral("Tümü"),
        QStringLiteral("Demleme Yöntemleri"),
        QStringLiteral("Çekirdek, Kavurma & Ekstraksiyon")
    };
}

void CoffeeLabEngine::setSelectedGuideCategory(const QString &cat)
{
    if (m_selectedGuideCategory == cat) return;
    m_selectedGuideCategory = cat;
    const QVariantList topics = guideTopics();
    if (!topics.isEmpty()) {
        m_selectedGuideTopicId = topics.first().toMap().value(QStringLiteral("id")).toString();
    }
    emit guideChanged();
}

void CoffeeLabEngine::setSelectedGuideTopicId(const QString &id)
{
    if (m_selectedGuideTopicId == id) return;
    m_selectedGuideTopicId = id;
    emit guideChanged();
}

QVariantList CoffeeLabEngine::guideTopics() const
{
    const bool filterCat = !m_selectedGuideCategory.isEmpty() && m_selectedGuideCategory != QStringLiteral("Tümü");
    QVariantList out;
    for (const auto &t : kGuideTopics) {
        const QString cat = QString::fromUtf8(t.category);
        if (filterCat && cat != m_selectedGuideCategory) continue;
        QVariantMap m;
        m.insert(QStringLiteral("id"), QString::fromLatin1(t.id));
        m.insert(QStringLiteral("category"), cat);
        m.insert(QStringLiteral("title"), QString::fromUtf8(t.title));
        m.insert(QStringLiteral("badge"), QString::fromUtf8(t.badge));
        m.insert(QStringLiteral("summary"), QString::fromUtf8(t.summary));
        out.append(m);
    }
    return out;
}

QVariantMap CoffeeLabEngine::selectedGuideDetail() const
{
    for (const auto &t : kGuideTopics) {
        if (QString::fromLatin1(t.id) == m_selectedGuideTopicId) {
            QVariantMap m;
            m.insert(QStringLiteral("id"), QString::fromLatin1(t.id));
            m.insert(QStringLiteral("category"), QString::fromUtf8(t.category));
            m.insert(QStringLiteral("title"), QString::fromUtf8(t.title));
            m.insert(QStringLiteral("badge"), QString::fromUtf8(t.badge));
            m.insert(QStringLiteral("summary"), QString::fromUtf8(t.summary));
            m.insert(QStringLiteral("parameters"), QString::fromUtf8(t.parameters));
            m.insert(QStringLiteral("technique"), QString::fromUtf8(t.technique));
            m.insert(QStringLiteral("tips"), QString::fromUtf8(t.tips));
            return m;
        }
    }
    return {};
}

// --- Persistence & Export ---

bool CoffeeLabEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("activeBeanId"), m_activeBeanId);

    QJsonArray bArr;
    for (const auto &b : m_beans) {
        bArr.append(QJsonObject{
            {QStringLiteral("id"), b.id},
            {QStringLiteral("name"), b.name},
            {QStringLiteral("roaster"), b.roaster},
            {QStringLiteral("origin"), b.origin},
            {QStringLiteral("process"), b.process},
            {QStringLiteral("roastLevel"), b.roastLevel},
            {QStringLiteral("roastDateIso"), b.roastDateIso},
            {QStringLiteral("gramsRemaining"), b.gramsRemaining},
            {QStringLiteral("tastingNotes"), b.tastingNotes}
        });
    }
    root.insert(QStringLiteral("beans"), bArr);

    QJsonArray lArr;
    for (const auto &l : m_brews) {
        lArr.append(QJsonObject{
            {QStringLiteral("id"), l.id},
            {QStringLiteral("beanId"), l.beanId},
            {QStringLiteral("beanName"), l.beanName},
            {QStringLiteral("method"), l.method},
            {QStringLiteral("doseGrams"), l.doseGrams},
            {QStringLiteral("waterMl"), l.waterMl},
            {QStringLiteral("waterTempC"), l.waterTempC},
            {QStringLiteral("grindSetting"), l.grindSetting},
            {QStringLiteral("durationSec"), l.durationSec},
            {QStringLiteral("extractionVerdict"), l.extractionVerdict},
            {QStringLiteral("acidity"), l.acidity},
            {QStringLiteral("sweetness"), l.sweetness},
            {QStringLiteral("body"), l.body},
            {QStringLiteral("aftertaste"), l.aftertaste},
            {QStringLiteral("balance"), l.balance},
            {QStringLiteral("overallScore"), l.overallScore},
            {QStringLiteral("flavorTags"), l.flavorTags},
            {QStringLiteral("notes"), l.notes},
            {QStringLiteral("isReference"), l.isReference},
            {QStringLiteral("timestampIso"), l.timestampIso}
        });
    }
    root.insert(QStringLiteral("brews"), lArr);

    QJsonArray cArr;
    for (const auto &c : m_favoriteCafes) {
        cArr.append(QJsonObject{
            {QStringLiteral("id"), c.id},
            {QStringLiteral("name"), c.name},
            {QStringLiteral("address"), c.address},
            {QStringLiteral("cityDistrict"), c.cityDistrict},
            {QStringLiteral("lat"), c.lat},
            {QStringLiteral("lon"), c.lon},
            {QStringLiteral("notes"), c.notes}
        });
    }
    root.insert(QStringLiteral("favoriteCafes"), cArr);

    QDir().mkpath(m_storageDir);
    QSaveFile f(m_storageFilePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

void CoffeeLabEngine::loadFromDisk()
{
    QFile f(m_storageFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    m_activeBeanId = root.value(QStringLiteral("activeBeanId")).toString();
    m_beans.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("beans")).toArray()) {
        const QJsonObject o = v.toObject();
        m_beans.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("name")).toString(),
            o.value(QStringLiteral("roaster")).toString(),
            o.value(QStringLiteral("origin")).toString(),
            o.value(QStringLiteral("process")).toString(),
            o.value(QStringLiteral("roastLevel")).toString(),
            o.value(QStringLiteral("roastDateIso")).toString(),
            o.value(QStringLiteral("gramsRemaining")).toDouble(250.0),
            o.value(QStringLiteral("tastingNotes")).toString()
        });
    }

    m_brews.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("brews")).toArray()) {
        const QJsonObject o = v.toObject();
        m_brews.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("beanId")).toString(),
            o.value(QStringLiteral("beanName")).toString(),
            o.value(QStringLiteral("method")).toString(),
            o.value(QStringLiteral("doseGrams")).toDouble(15.0),
            o.value(QStringLiteral("waterMl")).toDouble(240.0),
            o.value(QStringLiteral("waterTempC")).toDouble(93.0),
            o.value(QStringLiteral("grindSetting")).toString(),
            o.value(QStringLiteral("durationSec")).toInt(160),
            o.value(QStringLiteral("extractionVerdict")).toString(),
            o.value(QStringLiteral("acidity")).toInt(3),
            o.value(QStringLiteral("sweetness")).toInt(3),
            o.value(QStringLiteral("body")).toInt(3),
            o.value(QStringLiteral("aftertaste")).toInt(3),
            o.value(QStringLiteral("balance")).toInt(3),
            o.value(QStringLiteral("overallScore")).toDouble(8.0),
            o.value(QStringLiteral("flavorTags")).toString(),
            o.value(QStringLiteral("notes")).toString(),
            o.value(QStringLiteral("isReference")).toBool(false),
            o.value(QStringLiteral("timestampIso")).toString()
        });
    }

    m_favoriteCafes.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("favoriteCafes")).toArray()) {
        const QJsonObject o = v.toObject();
        m_favoriteCafes.append({
            o.value(QStringLiteral("id")).toString(),
            o.value(QStringLiteral("name")).toString(),
            o.value(QStringLiteral("address")).toString(),
            o.value(QStringLiteral("cityDistrict")).toString(),
            o.value(QStringLiteral("lat")).toDouble(0.0),
            o.value(QStringLiteral("lon")).toDouble(0.0),
            o.value(QStringLiteral("notes")).toString()
        });
    }
}

bool CoffeeLabEngine::exportBrewJournalHtml(const QString &filePath)
{
    const QString target = normalizeLocalPath(filePath);
    if (target.isEmpty()) return false;

    QStringList rows;
    for (const auto &b : m_brews) {
        const QVariantMap r = calculateBrewRatio(b.doseGrams, b.waterMl);
        rows << QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4 g / %5 ml (%6)</td><td>%7 °C · %8 · %9</td><td><b>%10/10</b> (%11)</td></tr>")
                    .arg(b.beanName.toHtmlEscaped(),
                         b.method.toHtmlEscaped(),
                         b.isReference ? QStringLiteral("★ Referans") : QStringLiteral("Deneme"),
                         QString::number(b.doseGrams, 'f', 1),
                         QString::number(b.waterMl, 'f', 0),
                         r.value(QStringLiteral("label")).toString(),
                         QString::number(b.waterTempC, 'f', 0),
                         b.grindSetting.toHtmlEscaped(),
                         formatSecMmSs(b.durationSec),
                         QString::number(b.overallScore, 'f', 1),
                         b.extractionVerdict.toHtmlEscaped());
    }

    const QString html = QStringLiteral(
        "<!DOCTYPE html><html lang='tr'><head><meta charset='UTF-8'><title>Zethropol CoffeeLab — Demleme Günlüğü</title>"
        "<style>body{font-family:'Noto Sans',sans-serif;color:#0B132B;margin:24px;} "
        ".hdr{background:#0B132B;color:#F0F4FF;padding:16px 20px;border-radius:10px;border-left:5px solid #00E5FF;} "
        ".hdr h1{margin:0;font-size:20px;color:#00E5FF;} "
        "table{width:100%%;border-collapse:collapse;margin-top:14px;font-size:13px;} th,td{border:1px solid #CBD5E1;padding:6px 8px;text-align:left;} th{background:#EAF1FB;}</style></head><body>"
        "<div class='hdr'><h1>Zethropol CoffeeLab — Demleme & Tadım Günlüğü</h1><div>Toplam %1 demleme kaydı · %2</div></div>"
        "<table><thead><tr><th>Çekirdek</th><th>Yöntem</th><th>Durum</th><th>Oran</th><th>Parametreler</th><th>Skor & Teşhis</th></tr></thead><tbody>%3</tbody></table></body></html>")
        .arg(QString::number(m_brews.size()),
             QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
             rows.join(QString()));

    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(html.toUtf8());
    const bool ok = f.commit();
    setStatus(ok ? QStringLiteral("Demleme günlüğü dışa aktarıldı: %1").arg(QFileInfo(target).fileName())
                 : QStringLiteral("Günlük kaydedilemedi."));
    return ok;
}

bool CoffeeLabEngine::exportBackupJson(const QString &filePath)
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

bool CoffeeLabEngine::importBackupJson(const QString &filePath)
{
    const QString source = normalizeLocalPath(filePath);
    QFile src(source);
    if (!src.open(QIODevice::ReadOnly)) return false;
    if (src.size() > 10 * 1024 * 1024) {
        setStatus(QStringLiteral("Yedek dosyası 10 MiB sınırını aşıyor."));
        return false;
    }
    const QByteArray bytes = src.readAll();
    if (!QJsonDocument::fromJson(bytes).isObject()) return false;
    QSaveFile dst(m_storageFilePath);
    if (!dst.open(QIODevice::WriteOnly)) return false;
    dst.write(bytes);
    if (!dst.commit()) return false;
    loadFromDisk();
    ensureSampleData();
    setStatus(QStringLiteral("CoffeeLab yedeği geri yüklendi."));
    emit dataChanged();
    emit compareChanged();
    return true;
}

QString CoffeeLabEngine::defaultExportDirectory() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return docs.isEmpty() ? m_storageDir : docs;
}
