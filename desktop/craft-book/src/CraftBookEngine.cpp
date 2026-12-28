#include "CraftBookEngine.h"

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

struct SubcraftGuideEntry {
    const char *id;
    const char *mainCategory;
    const char *projectCategory;
    const char *name;
    const char *difficulty;
    const char *shortSummary;
    const char *overview;
    const char *starterTools;
    const char *coreTechniques;
    const char *commonMistakes;
    const char *firstProject;
    const char *starterStepsPipe; // pipe-separated starter steps
};

constexpr SubcraftGuideEntry kSubcrafts[] = {
    // 1. Örgü & İplik
    {
        "sub_knitting", "Örgü & İplik", "Örgü / Tığ İşi", "Şiş Örgü (Knitting)", "Başlangıç",
        "İki şiş ile düz, ters ve ajurlu kumaşlar üretme sanatı.",
        "Şiş örgü, esnek ve nefes alan örgü dokular oluşturmak için iki şiş (veya misinalı şiş) ile ilmeklerin birbirine geçirilmesine dayanır. Atkı, bere, kazak, hırka ve bebek battaniyelerinde en yaygın yöntemdir.",
        "4.5–5 mm bambu veya metal şiş, orta kalınlıkta (worsted/DK) pamuk-akrilik karışımı açık renkli iplik, ilmek işaretleyici, yün iğnesi ve mezura.",
        "1) İlmek atma (Long-tail cast on)\n2) Düz örgü (Knit) ve Ters örgü (Purl)\n3) Haroşa, düz jarse ve 1x1 / 2x2 lastik örgü\n4) Artırma (M1/YO), eksiltme (K2tog) ve ilmek kapatma (Bind off).",
        "• İlmekleri çok sıkı çekmek şişin ilerlemesini zorlaştırır.\n• Örnek parça (10x10 cm gauge) örmeden kazak/bere başlamak ölçü kaymasına yol açar.\n• Kenar ilmeklerini düzenli almamak kenarın kıvrılmasına neden olur.",
        "Haroşa veya 2x2 lastik atkı (30 ilmek, 5 mm şiş, yaklaşık 160 cm).",
        "Örnek parça (10x10 cm) ör ve ölç|İlmek at ve lastik bölümünü ör|Ana gövdeyi hedef uzunluğa kadar ör|İlmekleri kapat ve ipleri gizle|Ilık suda bloklama (blocking) yap"
    },
    {
        "sub_crochet", "Örgü & İplik", "Örgü / Tığ İşi", "Tığ İşi (Crochet)", "Başlangıç",
        "Tek kancalı tığ ile hızlı, tok ve geometrik motifler örme.",
        "Tığ işi tek bir aktif ilmek üzerinden ilerlediği için sökülme riski düşüktür. Motifli battaniyeler (granny square), çantalar, fileler, dantel ve ev dekorasyonu için idealdir.",
        "3.5–4.5 mm ergonomik silikon saplı tığ, pamuklu veya koton-akrilik ip, ilmek belirleyici, makas ve etamin iğnesi.",
        "1) Sihirli halka (Magic Ring) ve Zincir (ch)\n2) Sık iğne (sc), Tekli tırabzan (hdc), İkili tırabzan (dc)\n3) İlmek kaydırma (sl st) ile sıra birleştirme\n4) Hanım dilendi bey beğendi (Granny Square) motifi.",
        "• Sıra başı/sonu dönüş zincirlerini unutmak kenarın yamulmasına yol açar.\n• Sıkı el ayarına rağmen küçük tığ seçmek örgüyü sertleştirir.",
        "Pamuklu iple 6 adet Granny Square motiften bardak altlığı veya küçük el çantası.",
        "İp ve tığ uyumunu test et|Sihirli halka ile ilk motifi ör|Gereken sayıda motifi tamamla|Motifleri ilmek kaydırma ile birleştir|Kenar bordürünü geç ve ipleri temizle"
    },
    {
        "sub_amigurumi", "Örgü & İplik", "Örgü / Tığ İşi", "Amigurumi", "Orta",
        "Spiral sık iğne ile üç boyutlu oyuncak ve figür örme tekniği.",
        "Japon kökenli amigurumi tekniği, sıkı örülen spiral tığ işi parçaların boncuk elyaf ile doldurulup birleştirilmesiyle dayanıklı ve yıkanabilir figürler üretir.",
        "2.2–2.5 mm tığ, %55 pamuklu amigurumi ipi, kilitli güvenlik gözleri (3 yaş altı için işleme göz!), boncuk elyaf, uzun dikiş iğnesi ve ilmek işaretleyici.",
        "1) Sihirli halka içine 6 sık iğne ile başlangıç\n2) X-formu (yarn under) sık iğne ile deliksiz doku\n3) Görünmez eksiltme (inv dec — yalnızca ön ilmekten)\n4) Simetrik parça dikimi ve yüz ifadesi işleme.",
        "• Tığ numarası büyük kalırsa elyaf deliklerden görünür.\n• 3 yaş altı bebek oyuncaklarında plastik kilitli göz yerine mutlaka iple işleme göz kullanın.",
        "Küçük örgü anahtarlık ayıcık veya sevimli ahtapot.",
        "Baş ve gövdeyi spiral sık iğne ile ör|Göz/yüz ifadesini güvenli biçimde işle|Kol, bacak ve kulakları ör|Boncuk elyafı eşit doldur ve parçaları dik"
    },
    {
        "sub_macrame", "Örgü & İplik", "Örgü / Tığ İşi", "Makrome", "Başlangıç",
        "Şiş veya tığ kullanmadan yalnızca el düğümleriyle dekoratif dokuma.",
        "Makrome, taranabilir veya bükümlü pamuk halatların düğüm dizileriyle duvar süsü, saksı askısı, runner ve çantalara dönüştürülmesidir.",
        "3–4 mm pamuk makrome ipi, ahşap çıta veya metal halka, keskin makas, mezura ve püskül tarama tarağı.",
        "1) Başlangıç (Lark's Head) düğümü\n2) Kare düğüm (Square Knot) ve sarmal düğüm\n3) Sarma/çapraz (Double Half Hitch) düğümü\n4) Püskül tarama ve sabitleme.",
        "• İpleri kısa kesmek projenin yarıda kalmasına yol açar (genel kural: bitmiş uzunluğun 4 katı ip kesin).",
        "Ahşap çıtada temel kare düğümlü mini duvar süsü veya saksı askısı.",
        "İpleri bitmiş boyun 4 katı ölçüp kes|Başlangıç düğümleriyle çıtaya sabitle|Kare ve sarma düğüm desenini ör|Püskülleri tara ve eşitle"
    },
    {
        "sub_punch", "Örgü & İplik", "Örgü / Tığ İşi", "Panç Nakışı (Punch Needle)", "Başlangıç",
        "Özel panç iğnesiyle kumaş üzerinde kabarık ilmek dokusu oluşturma.",
        "Panç nakışı, gergin dokuma kumaş üzerine iğneyle ritmik batışlar yaparak halı benzeri yumuşak, kabarık yüzeyler (kırlent, pano, çanta, paspas) üretir.",
        "Ayarlanabilir panç iğnesi, keten/duck/monk's cloth kumaş, vidalı ahşap kasnak, iplik geçirici, orta kalınlık ip ve arka yüzey için tekstil tutkalı.",
        "1) Kumaşı davul gibi gergin kasnağa germe\n2) İğnenin kesik ucunu her zaman ilerleme yönüne tutma\n3) İlmek yüksekliğini ayarlayarak düz ve kabarık doku oluşturma\n4) Arka yüzeyi sabitleme.",
        "• İp serbest akmazsa (gergin kalırsa) ilmekler geri sökülür.\n• Kumaş gevşek gerilirse iğne kumaşı yırtar veya ilmek tutmaz.",
        "18 cm kasnakta 3 renkli soyut gökkuşağı duvar panosu.",
        "Deseni kumaşa aktar ve kasnağa sıkıca ger|Dış konturları panç iğnesiyle işle|İç dolgu alanlarını tamamla|Arka yüzeyi tekstil tutkalıyla sabitle"
    },

    // 2. Dikiş & Tekstil
    {
        "sub_sewing_basic", "Dikiş & Tekstil", "Dikiş / Terzilik", "Temel El & Makine Dikişi", "Başlangıç",
        "Günlük tekstil ürünleri, tamir ve giysi üretiminin temel dikiş teknikleri.",
        "Dikiş, kumaş parçalarını düz, zikzak ve overlok/sürfile dikişlerle birleştirerek çanta, yastık, mutfak tekstili ve giysi üretmeyi kapsar.",
        "Dikiş makinesi, kumaş makası (kağıt kesmeyin!), toplu iğne, mezura, sabun/uçan kalem, sökücü (seam ripper) ve ütü.",
        "1) Düz dikiş ve başlangıç-bitiş sağlamlaştırma (geri dikiş)\n2) Dikiş payı (genellikle 1–1.5 cm) koruma\n3) Kumaş kenarı temizleme (zikzak / Fransız dikişi)\n4) Her dikişten sonra ütüleme.",
        "• Kumaşı dikmeden önce yıkamamak (çekme payı) ilk yıkamada ürünün küçülmesine neden olur.\n• Kumaş kalınlığına uygun iğne seçmemek dikiş atlamasına yol açar.",
        "Astarlı pamuklu bez çanta (tote bag) veya zarf yastık kılıfı.",
        "Kumaşı ön yıkama yap ve ütüle|Parçaları dikiş payı ekleyerek kes|Ana gövde ve astarı dik|Ütüle, çevir ve üst baskı dikişini geç"
    },
    {
        "sub_pattern", "Dikiş & Tekstil", "Dikiş / Terzilik", "Kalıp Çıkarma & Ölçü Alma", "Orta",
        "Vücut ölçülerine göre giysi kalıbı hazırlama ve prova uyarlama.",
        "Kalıp çıkarma, iki boyutlu kağıt şablonları üç boyutlu vücut formuna dönüştürme bilimidir. Kişiye tam oturan etek, gömlek ve elbiselerin temelidir.",
        "Milaj/parşömen kağıdı, riga cetvel takımı (pistol/kavis cetveli), mezura, rulet, kurşun kalem ve kopya karbonu.",
        "1) Doğru vücut ölçüsü alma (göğüs, bel, basen, sırt uzunluğu)\n2) Düz ip (grainline) yönünü kumaş kenarına paralel yerleştirme\n3) Pens (dart) yerleştirme ve bolluk payı ekleme\n4) Amerikan beziyle ilk prova (toile).",
        "• Düz ip yönünü kaydırarak kesmek giysinin dönmesine ve potluk yapmasına yol açar.",
        "Kendi ölçülerine göre temel düz etek kalıbı ve provası.",
        "Vücut ölçülerini al ve kaydet|Kağıda temel kalıbı çiz ve dikiş payı ekle|Amerikan bezinden prova kes ve dik|Prova düzeltmelerini ana kalıba aktar"
    },
    {
        "sub_patchwork", "Dikiş & Tekstil", "Dikiş / Terzilik", "Patchwork & Kapitone (Quilting)", "Orta",
        "Geometrik kumaş parçalarını birleştirip elyaflı üç katmanlı örtüler üretme.",
        "Patchwork, artan veya uyumlu pamuklu kumaşların hassas ölçülerle kesilip birleştirilmesi; kapitone ise üst kumaş, elyaf ve arka kumaşın birlikte dikilmesidir.",
        "Kesim matı, döner bıçak (rotary cutter), akrilik patchwork cetveli, %100 pamuk kumaşlar, ince elyaf ve 0.6 cm (1/4 inç) dikiş ayağı.",
        "1) Hassas 0.6 cm dikiş payı tutarlılığı\n2) Blok desenleri (Nine Patch, Log Cabin, Half-Square Triangle)\n3) Sandviç katmanlama (üst + elyaf + arka)\n4) Kapitone dikişi ve biye ile kenar kapatma.",
        "• Farklı esneklikteki kumaşları karıştırmak blokların büzüşmesine yol açar — yalnızca dokuma pamuk kullanın.",
        "9 kareli (Nine Patch) masa örtüsü veya bebek oyun örtüsü.",
        "Kumaş karelerini döner bıçakla eşit kes|Blokları 0.6 cm payla birleştir ve ütüle|Elyaf ve arka kumaşı teyelle|Kapitone dikişini yap ve biye geçir"
    },
    {
        "sub_felting", "Dikiş & Tekstil", "Dikiş / Terzilik", "Keçe İşleme (İğne & Islak Keçe)", "Başlangıç",
        "Ham yünün çentikli iğne veya sıcak sabunlu suyla keçe formuna getirilmesi.",
        "İğne keçe (kuru) ile minyatür figür ve broşlar; ıslak keçe ile şal, patik, çanta ve kase gibi dikişsiz formlar üretilir.",
        "Taranmış merinos yünü, çentikli keçe iğneleri (36–40 numara), kalın keçe süngeri, parmak koruyucu (ıslak keçe için zeytinyağlı sabun ve baloncuklu naylon).",
        "1) İğneyi her zaman dik açıyla batırıp çıkarma\n2) Yünü çapraz katmanlar halinde yerleştirme\n3) Islak keçede dairesel ovma ve şoklama (sıcak-soğuk su).",
        "• İğneyi açılı bükmek kolayca kırılmasına yol açar.\n• Parmak koruyucu kullanmamak ciddi batmalara neden olabilir.",
        "İğne keçe ile renkli broş veya minyatür mantar figürü.",
        "Ana yün gövdeyi sünger üzerinde iğnele|Formu sıkılaştırıp konturları belirginleştir|Renkli detay yünlerini yüzeye ekle|Broş iğnesini veya askı halkasını sabitle"
    },

    // 3. Nakış & İşleme
    {
        "sub_cross_stitch", "Nakış & İşleme", "Nakış", "Kanaviçe / Çarpı İşi", "Başlangıç",
        "Kareli etamin kumaş üzerinde sayılabilir çarpı (X) dikişlerle desen işleme.",
        "Kanaviçe, piksel sanatı mantığıyla şablon üzerinden ilerlediği için öğrenmesi en kolay ve meditatif nakış türlerinden biridir.",
        "14 veya 16 count etamin (Aida) kumaş, 6 katlı muline iplik, küt uçlu kanaviçe iğnesi (24 no), kasnak ve desen şablonu.",
        "1) Kumaşın tam ortasını bulup merkezden başlama\n2) Tüm üst çarpıların aynı yöne yatması (ör. hepsi / sonra \\)\n3) 14 count kumaşta 2 kat muline kullanma\n4) Kontur için geri dikiş (backstitch).",
        "• Üst çarpı yönlerinin karışması desenin dağınık görünmesine yol açar.\n• İpi çok uzun kesmek (45 cm üzeri) düğümlenmeye ve tüylenmeye neden olur.",
        "14 count etaminde küçük botanik yaprak veya harf kitap ayracı.",
        "Kumaşın merkezini işaretle ve kasnağa ger|Şablondaki ana renk bloklarını işle|Kontur (backstitch) detaylarını ekle|Arka yüzeyi temizle ve çerçevele"
    },
    {
        "sub_brazilian", "Nakış & İşleme", "Nakış", "Brezilya Nakışı (3D Nakış)", "Orta",
        "Parlak ipliklerle yüzeyden kabaran üç boyutlu çiçek ve yaprak işlemeleri.",
        "Brezilya nakışı, rokoko (bullion), düğüm işi (French knot) ve cast-on teknikleriyle gerçekçi, kabarık buketler oluşturur.",
        "Sıkı dokunmuş keten/pamuk kumaş, parlak bükümlü nakış ipliği (rayon/muline), uzun ince milliner iğnesi ve ahşap kasnak.",
        "1) Rokoko gül (Bullion Stitch)\n2) Fransız düğümü (French Knot)\n3) Zincir ve sap işi (Stem Stitch)\n4) Cast-on yaprak tekniği.",
        "• İğne deliği kalın (normal nakış iğnesi) kullanmak rokoko sarmalarını iğneden geçirmeyi zorlaştırır; gövdesi eşit kalınlıkta milliner iğnesi seçin.",
        "15 cm kasnakta 3 boyutlu rokoko gül ve lavanta buketi.",
        "Çiçek taslağını uçan kalemle kumaşa çiz|Sap ve yaprakları sap/balık sırtı işi ile işle|Rokoko gülleri ve Fransız düğümlerini ekle|Kalem izini temizle ve kasnağı kapat"
    },
    {
        "sub_turkish_embroidery", "Nakış & İşleme", "Nakış", "Geleneksel Türk İşlemesi (Tel Kırma / Hesap İşi)", "İleri",
        "Kültürel mirasımız olan metal tel kırma ve iplik sayarak işlenen hesap işi.",
        "Bartın tel kırma tekniğinde yassı metal tel özel iğneyle tül/keten üzerinde kırılır; hesap işinde ise kumaş iplikleri sayılarak geometrik motifler oluşturulur.",
        "Tel kırma iğnesi (çift gözlü veya özel yassı), gümüş/altın tel kırma teli, tül veya seyrek keten kumaş, kasnak ve küçük makas.",
        "1) Telin düğüm atılmadan kilitlenmesi\n2) Artı (+) ve çarpı (×) tel kırma birimleri\n3) Teli makasla değil bükerek kırma\n4) Hesap işinde simetrik iplik sayma.",
        "• Teli aşırı çekmek tül kumaşı büzüştürür; gerginliği dengeli bırakın.",
        "Küçük kare keten peçete köşesinde geleneksel yıldız tel kırma motifi.",
        "Kumaşı kasnağa germeden önce motif yerini belirle|İlk kilit dikişini yap ve ana yıldız birimini işle|Simetrik köşe desenlerini tamamla|Ters yüzden nemli bez üzerinden hafifçe ütüle"
    },

    // 4. Seramik & Çömlek
    {
        "sub_handbuilding", "Seramik & Çömlek", "Seramik", "Elle Şekillendirme (Çimdik, Sucuk, Plaka)", "Başlangıç",
        "Çark gerektirmeden el ve basit araçlarla kupa, kase ve vazo yapımı.",
        "Elle şekillendirme seramiğin en erişilebilir başlangıcıdır. Çimdikleme (pinch), sucuk (coil) ve plaka (slab) teknikleriyle hem organik hem mimari formlar yapılabilir.",
        "Şamotlu veya beyaz seramik çamuru, merdane, çıta (eşit kalınlık için 5–6 mm), çizik tarağı, sünger, tel kesici ve balçık (slip).",
        "1) Çamuru yoğurarak (wedging) hava kabarcıklarını çıkarma\n2) Çizik at + balçık sür (Score & Slip) ile kopmayan birleştirme\n3) Deri sertliğinde (leather-hard) rötuş ve kulp takma\n4) Yavaş ve kontrollü kurutma.",
        "• Çizik-balçık yapmadan kulp yapıştırmak kururken/fırında kopmasına yol açar.\n• Hızlı kurutmak (güneş/rüzgar) çatlak oluşturur; naylon altında yavaş kurutun.",
        "Çimdikleme tekniğiyle el yapımı sabah kahvesi kupası veya küçük tabak.",
        "Çamuru yoğurup havasını al|Formu çimdikleme veya plaka ile şekillendir|Deri sertliğinde süngerle rötuş yap ve kulp ekle|Naylon altında yavaş kurut ve bisküvi pişirime gönder"
    },
    {
        "sub_wheel", "Seramik & Çömlek", "Seramik", "Çömlekçi Çarkı (Wheel Throwing)", "İleri",
        "Dönen çark merkezinde simetrik silindir, kase ve vazo çekme sanatı.",
        "Çömlekçi çarkı, merkezleme (centering), açma ve duvar çekme (pulling) koordinasyonuyla ince duvarlı, kusursuz simetrik kaplar üretmeyi sağlar.",
        "Seramik çarkı, yumuşak/plastik çamur, su kabı, doğal sünger, tahta/metal rib, tel kesici ve torna (trimming) bıçakları.",
        "1) Çamuru çark tablasına sabitleme ve merkezleme (Centering)\n2) Taban kalınlığını (6–8 mm) bırakarak açma\n3) İç ve dış parmak basıncıyla duvarı yukarı çekme\n4) Deri sertliğinde ayak tornalama (Trimming).",
        "• Merkezleme tam oturmadan açmaya geçmek duvarın dalgalı ve yamuk olmasına neden olur.\n• Fazla su kullanmak çamurun çökmesine yol açar.",
        "350 gr çamurdan düz duvarlı silindir bardak çalışması.",
        "Çamuru 350 gr tart ve yoğur|Çarkta merkezle ve tabanı aç|Duvarı 3 kontrollü geçişle yukarı çek|Deri sertliğinde taban ayağını tornala"
    },
    {
        "sub_glazing", "Seramik & Çömlek", "Seramik", "Sırlama & Fırın Pişirimi", "Orta",
        "Bisküvi pişmiş seramiğe renk, su geçirmezlik ve gıda uyumu kazandırma.",
        "Sır, yüksek ısıda eriyerek camsı yüzey oluşturan mineral kaplamadır. Doğru pişirim derecesi ve kat kalınlığı sonucun parlaklığını ve çatlamamasını belirler.",
        "Bisküvi pişmiş parça, gıda uyumlu (kurşunsuz) sır, yumuşak geniş fırça veya daldırma kovası, nemli sünger ve fırın ayakları.",
        "1) Bisküvi parçasını tozdan arındırma (nemli sünger)\n2) Çapraz yönlerde 2–3 eşit kat fırça sır uygulaması\n3) Tabanı fırın rafına yapışmaması için tamamen temizleme\n4) Çamur ve sırın aynı derece/koni aralığında (ör. 1040°C veya 1220°C) pişirilmesi.",
        "• Tabandaki sırrı silmemek parçanın fırın rafına kaynamasına neden olur.\n• Düşük dereceli çamuru yüksek derecede pişirmek çamuru fırında eritir!",
        "Farklı 2–3 kat sır yoğunluğunu test eden küçük deneme karoları (test tiles).",
        "Bisküvi parçayı nemli süngerle temizle|Sırı iyice karıştır ve 3 çapraz kat uygula|Taban kenarından 3 mm yukarıya kadar sırrı sil|Sır pişirimini (derece/koni) kaydet"
    },

    // 5. Ahşap İşleri
    {
        "sub_woodcarving", "Ahşap İşleri", "Ahşap İşleri", "Ahşap Oyma & Yontma", "Orta",
        "Yumuşak ağaç bloklarından kaşık, kase ve rölyef figürler yontma.",
        "Ahşap yontma (whittling) ve kaşık oyma, az aletle sessizce yapılabilen, ahşabın lif (suyuna) yönünü okumayı öğreten geleneksel bir zanaattır.",
        "Ihlamur veya kayın/ceviz bloğu, oyma bıçağı (sloyd knife), kaşık oyma bıçağı (hook knife), kesilmeye dayanıklı eldiven, masat (strop) ve gıda uyumlu keten/ceviz yağı.",
        "1) Her zaman lif yönüne (suyuna) doğru yontma\n2) Bıçağı vücuttan dışarı doğru kontrollü hareket ettirme\n3) Kesici ağzı sık sık deri masatla bileyleme\n4) 120 → 240 → 320 kum zımpara ve doğal yağlama.",
        "• Kör bıçakla zorlamak hem yüzeyi bozar hem el kayması/kesik riskini artırır.\n• Kesilmeye dayanıklı eldiven olmadan çalışmayın.",
        "Ihlamur ağacından el yapımı küçük baharat veya kahve kaşığı.",
        "Kaşık taslağını ahşaba çiz|Dış formu oyma bıçağıyla lif yönünde yont|Kase çukurunu kaşık bıçağıyla oy|120-240-320 zımpara yap ve gıda uyumlu yağ sür"
    },
    {
        "sub_woodworking", "Ahşap İşleri", "Ahşap İşleri", "Temel Marangozluk & Birleştirme", "Orta",
        "Ölçülü kesim, ahşap birleştirme teknikleri ve son kat yüzey bitirme.",
        "Raf, kutu, sehpa ve organizer gibi fonksiyonel eşyaların doğru gönye, kesim listesi, tutkal/kavela birleştirmesi ve vernik/yağ uygulamasıyla üretilmesi.",
        "Şerit metre, gönye, el testeresi (Japon testeresi önerilir), işkence (clamp), ahşap tutkalı (PVA D3), zımpara takozu ve koruyucu gözlük/toz maskesi.",
        "1) Kesim listesi çıkarma ve testere payını (kerf) hesaplama\n2) Kuru prova (dry fit) yapmadan tutkal sürmeme\n3) Kavela / kırlangıç / gönye birleştirme\n4) Aşamalı zımpara (80→120→180→240) ve su bazlı vernik/yağ.",
        "• Kuru prova yapmadan tutkal sürmek gönye hatalarını telafisiz hale getirir.\n• Zımpara numaralarını atlamak (80'den direkt 240'a) çiziklerin vernik altında kalmasına yol açar.",
        "Masaüstü ahşap kalemlik veya kapaksız düzenleyici kutu.",
        "Kesim listesini oluştur ve parçaları işaretle|Parçaları gönyesinde kes ve kuru prova yap|PVA tutkal ve işkencelerle sıkıştırıp kurut|Aşamalı zımpara yap ve yağ/vernik uygula"
    },
    {
        "sub_pyrography", "Ahşap İşleri", "Ahşap İşleri", "Ahşap Yakma (Pirografi)", "Başlangıç",
        "Isıtılmış metal uçlarla ahşap yüzeyde çizim ve gölgelendirme sanatı.",
        "Pirografi, açık renkli ve pürüzsüz ahşaplar üzerine sıcaklık kontrolüyle kalıcı desenler, yazılar ve tonlamalı illüstrasyonlar yakma tekniğidir.",
        "Isı ayarlı pirografi kalemi, kavak/huş/ıhlamur plakası, karbon kağıdı, 240–320 kum zımpara ve iyi havalandırma.",
        "1) Ahşabı yakmadan önce 320 kum ile pürüzsüzleştirme\n2) Düşük ısıda yavaş ve eşit hızla çizgi çekme\n3) Düz/eğik uçlarla açık-koyu gölge geçişleri\n4) Son kat UV korumalı mat vernik.",
        "• Çok yüksek ısıda hızlı geçmek kenarları yanık/lekeli yapar; düşük ısıda katmanlı koyulaştırma daha profesyonel sonuç verir.\n• Vernikli veya MDF/sunta malzeme ASLA yakılmaz (zehirli duman!).",
        "Doğal huş dilimi üzerine botanik desenli bardak altlığı.",
        "Ham ahşabı 240 ve 320 kumla pürüzsüz zımparala|Deseni karbon kağıdıyla aktar|Konturları düşük-orta ısıda yak|Gölgelendirmeyi tamamla ve mat koruyucu sür"
    },

    // 6. Deri, Takı & Geleneksel
    {
        "sub_leathercraft", "Deri, Takı & Geleneksel", "Deri / Takı", "El Dikişi Deri İşçiliği (Saddle Stitch)", "Orta",
        "Vaketa (vejetal) deriden cüzdan, kartlık ve kılıf üretimi.",
        "Geleneksel saraç dikişi (saddle stitch), iki iğneyle mumlu ipin her delikten karşılıklı geçirilmesiyle makine dikişinden bile sağlam ve ömürlük deri ürünler üretir.",
        "1.2–1.6 mm vejetal deri, maket bıçağı + metal cetvel, dikiş çatalı (pricking iron), 2 adet küt uçlu deri iğnesi, mumlu ip, ahşap kenar perdahlama (slicker) ve tokonole.",
        "1) Kalıbı deriye aktarıp keskin bıçakla kesme\n2) Kenar çizici ile dikiş hattı belirleme ve çatal ile delme\n3) Çift iğneli saraç dikişi (Saddle Stitch)\n4) Kenar zımparası ve perdahlama (burnishing).",
        "• Dikiş sırasında ip gerginliğini her ilmekte aynı tutmamak dikişin yamuk görünmesine yol açar.",
        "İki bölmeli minimalist el dikişi deri kartlık.",
        "Kartlık kalıbını deriye aktar ve kes|Dikiş hattını çiz ve çatal ile del|Çift iğneli saraç dikişi ile dik|Kenarları zımparala ve perdahla"
    },
    {
        "sub_jewelry", "Deri, Takı & Geleneksel", "Deri / Takı", "Takı Tasarımı & Tel Sarma (Wire Wrapping)", "Başlangıç",
        "Doğal taş, boncuk ve bakır/gümüş tellerle özgün kolye, küpe ve yüzük yapımı.",
        "Tel sarma tekniği lehim gerektirmeden yalnızca kargaburun ve yuvarlak uçlu penselerle taşları kafesleme ve zarif halkalar oluşturma imkanı sunar.",
        "Yuvarlak uçlu pense, düz kargaburun, yan keski, 0.8 mm (ana çerçeve) ve 0.4 mm (sarma) kararmaz tel, doğal taş/boncuk ve klipsler.",
        "1) Pürüzsüz basit halka ve sarılmış halka (wrapped loop)\n2) Taş sabitleme kafesi ve spiral uçlar\n3) Tel uçlarını cilt tahrişi yapmayacak şekilde gizleme ve törpüleme.",
        "• Tırtıklı pense kullanmak tel yüzeyinde derin çizikler bırakır; düz ağızlı takı pensesi kullanın.",
        "Doğal taş boncuklu sarılmış halkalı kolye ucu veya küpe çifti.",
        "Taş ve tel kalınlığını (0.8 / 0.4 mm) seç|Ana taşı tel çerçeveyle sabitle|Sarma detayları ve askı halkasını oluştur|Tel uçlarını gizle ve zincire tak"
    },
    {
        "sub_ebru", "Deri, Takı & Geleneksel", "Diğer", "Ebru Sanatı Temelleri", "Orta",
        "Kitreli su yüzeyinde öd ayarlı toprak boyalarla tekil desenler oluşturma.",
        "Geleneksel Türk ebru sanatı, yoğunlaştırılmış su (kitre/deniz kadayıfı) üzerinde yüzebilen doğal boyaların biz ve fırçalarla şekillendirilip kağıda aktarılmasıdır.",
        "35x50 cm paslanmaz tekne, kitre veya deniz kadayıfı, sığır ödü, toprak ebru boyaları, at kılı + gül dalı fırçalar, biz (iğne), tarak ve 1. hamur emici kağıt.",
        "1) Tekne kıvamı ve boya-öd dengesi testi\n2) Battal ebru (temel serpme)\n3) Gelgit, şal ve taraklı ebru desenleri\n4) Çiçek (lale/karanfil) formasyonu ve kağıdı tekneye yatırıp çekme.",
        "• Boya dibe çöküyorsa öd az veya su çok yoğundur; aşırı açılıyorsa öd fazladır.\n• Hava akımı (açık pencere/klima) tekne yüzeyini dalgalandırıp deseni bozar.",
        "Temel 3 renkli battal ve gelgit ebru çalışması.",
        "Kitreli suyu dinlendirip tekneye al|Boyaların öd ayarını tekne köşesinde test et|Battal serpme ve biz ile gelgit desenini oluştur|Kağıdı hava kabarcığı bırakmadan yatırıp sıyır"
    }
};

struct GlossaryItem {
    const char *category;
    const char *termTr;
    const char *termEn;
    const char *meaning;
};

constexpr GlossaryItem kGlossary[] = {
    {"Örgü / Tığ", "Zincir", "Chain (ch)", "Tığ işinde başlangıç temeli ve sıra yükseltme ilmeği."},
    {"Örgü / Tığ", "Sık İğne", "Single Crochet (sc)", "Kısa, sıkı ve tok tığ işi ilmeği (amiguruminin temeli)."},
    {"Örgü / Tığ", "Tekli Tırabzan", "Half Double Crochet (hdc)", "Sık iğne ile ikili tırabzan arası orta boy esnek ilmek."},
    {"Örgü / Tığ", "İkili Tırabzan", "Double Crochet (dc)", "Yüksek ve hızlı ilerleyen klasik tığ işi ilmeği."},
    {"Örgü / Tığ", "İlmek Kaydırma", "Slip Stitch (sl st)", "Yükseklik eklemeden sıra birleştirme ve kenar bitirme."},
    {"Örgü / Tığ", "Sihirli Halka", "Magic Ring (MR)", "Ortada delik bırakmadan yuvarlak başlangıç tekniği."},
    {"Örgü / Tığ", "Düz / Ters İlmek", "Knit (K) / Purl (P)", "Şiş örgünün iki temel ilmeği."},
    {"Örgü / Tığ", "Örnek Parça", "Gauge / Tension Swatch", "10×10 cm alanda kaç ilmek ve sıra çıktığını gösteren ölçü testi."},
    {"Dikiş", "Dikiş Payı", "Seam Allowance", "Kalıp çizgisinin dışına eklenen birleştirme kumaş payı (genelde 1–1.5 cm)."},
    {"Dikiş", "Düz İp Yönü", "Grainline", "Kumaş kenarına paralel dokuma yönü; kalıp buna paralel serilir."},
    {"Dikiş", "İğne Numaraları", "Needle Sizes", "İnce kumaş 70/10 · Pamuklu 80/12 · Kalın pamuk 90/14 · Kot/Kanvas 100/16."},
    {"Ahşap", "Zımpara Sırası", "Grit Progression", "Kaba şekil 80 → Temizlik 120 → Pürüzsüz 180 → Son kat 240/320 kum."},
    {"Ahşap", "Testere Payı", "Kerf", "Testere bıçağının keserken ahşaptan eksilttiği kalınlık (genelde 1–3 mm)."},
    {"Seramik", "Deri Sertliği", "Leather-Hard", "Çamurun eğilmeden şeklini koruduğu, rötuş ve kulp takmaya ideal nem aşaması."},
    {"Seramik", "Bisküvi Pişirimi", "Bisque Firing", "Sır öncesi çamuru dayanıklı ve emici hale getiren ilk fırın pişirimi (~980°C)."}
};

QString normalizeLocalPath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

QString formatMinutesHuman(int mins)
{
    if (mins <= 0) return QStringLiteral("0 dk");
    const int h = mins / 60;
    const int m = mins % 60;
    if (h == 0) return QStringLiteral("%1 dk").arg(m);
    if (m == 0) return QStringLiteral("%1 sa").arg(h);
    return QStringLiteral("%1 sa %2 dk").arg(h).arg(m);
}

} // namespace

CraftBookEngine::CraftBookEngine(const QString &customStorageDir, QObject *parent)
    : QObject(parent)
{
    if (!customStorageDir.trimmed().isEmpty()) {
        m_storageDir = customStorageDir.trimmed();
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_storageDir = QDir(base).filePath(QStringLiteral("zethropol/craft-book"));
    }
    QDir().mkpath(m_storageDir);
    m_storageFilePath = QDir(m_storageDir).filePath(QStringLiteral("craftbook.json"));

    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &CraftBookEngine::timerChanged);

    loadFromDisk();
    ensureSampleProject();
    setStatus(QStringLiteral("CraftBook hazır — tüm proje ve atölye kayıtları yerelde saklanır."));
}

void CraftBookEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusChanged();
}

QStringList CraftBookEngine::craftCategories() const
{
    return {
        QStringLiteral("Tümü"),
        QStringLiteral("Örgü / Tığ İşi"),
        QStringLiteral("Dikiş / Terzilik"),
        QStringLiteral("Nakış"),
        QStringLiteral("Seramik"),
        QStringLiteral("Ahşap İşleri"),
        QStringLiteral("Deri / Takı"),
        QStringLiteral("Diğer")
    };
}

QStringList CraftBookEngine::projectStatuses() const
{
    return {
        QStringLiteral("Tümü"),
        QStringLiteral("Fikir"),
        QStringLiteral("Malzeme Bekliyor"),
        QStringLiteral("Devam Ediyor"),
        QStringLiteral("Beklemede"),
        QStringLiteral("Tamamlandı")
    };
}

void CraftBookEngine::setFilterCategory(const QString &cat)
{
    if (m_filterCategory == cat) return;
    m_filterCategory = cat;
    emit filterChanged();
    emit dataChanged();
}

void CraftBookEngine::setFilterStatus(const QString &status)
{
    if (m_filterStatus == status) return;
    m_filterStatus = status;
    emit filterChanged();
    emit dataChanged();
}

void CraftBookEngine::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    emit filterChanged();
    emit dataChanged();
}

void CraftBookEngine::ensureSampleProject()
{
    if (!m_projects.isEmpty()) {
        if (m_activeProjectId.isEmpty()) m_activeProjectId = m_projects.first().id;
        return;
    }
    CraftProject sample;
    sample.id = QStringLiteral("proj-welcome");
    sample.title = QStringLiteral("Örnek Proje: Yumuşak Pamuklu Atkı");
    sample.category = QStringLiteral("Örgü / Tığ İşi");
    sample.subcraft = QStringLiteral("Şiş Örgü (Knitting)");
    sample.status = QStringLiteral("Devam Ediyor");
    sample.recipient = QStringLiteral("Kendim için");
    sample.createdDateIso = QDate::currentDate().toString(Qt::ISODate);
    sample.techNotes = QStringLiteral("5 mm bambu şiş · 10x10 cm = 18 ilmek x 24 sıra · Haroşa kenar");
    sample.workedMinutes = 45;
    sample.steps = {
        {QStringLiteral("st-1"), QStringLiteral("Örnek parça (10x10 cm) ör ve ölç"), true},
        {QStringLiteral("st-2"), QStringLiteral("32 ilmek at ve ilk 20 sırayı ör"), true},
        {QStringLiteral("st-3"), QStringLiteral("160 cm hedef uzunluğa kadar devam et"), false},
        {QStringLiteral("st-4"), QStringLiteral("İlmekleri kapat ve ılık suda blokla"), false}
    };
    sample.counters = {
        {QStringLiteral("cnt-1"), QStringLiteral("Ana Sıra"), 28, 180}
    };
    sample.materials = {
        {QStringLiteral("mat-1"), QStringLiteral("Orta kalınlık pamuk-yün ip (Lacivert)"), QStringLiteral("3 yumak (300g)"), 95.0, true},
        {QStringLiteral("mat-2"), QStringLiteral("5 mm Bambu Şiş"), QStringLiteral("1 çift"), 140.0, true}
    };
    m_projects.append(sample);
    m_activeProjectId = sample.id;
    saveToDisk();
}

CraftBookEngine::CraftProject *CraftBookEngine::findActiveProjectMutable()
{
    for (auto &p : m_projects) {
        if (p.id == m_activeProjectId) return &p;
    }
    return m_projects.isEmpty() ? nullptr : &m_projects.first();
}

const CraftBookEngine::CraftProject *CraftBookEngine::findActiveProject() const
{
    for (const auto &p : m_projects) {
        if (p.id == m_activeProjectId) return &p;
    }
    return m_projects.isEmpty() ? nullptr : &m_projects.first();
}

int CraftBookEngine::computeProgressPercent(const CraftProject &p)
{
    if (p.status == QStringLiteral("Tamamlandı")) return 100;
    if (p.steps.isEmpty()) return 0;
    int done = 0;
    for (const auto &s : p.steps) {
        if (s.done) ++done;
    }
    return static_cast<int>(std::round((static_cast<double>(done) / static_cast<double>(p.steps.size())) * 100.0));
}

double CraftBookEngine::computeMaterialTotal(const CraftProject &p)
{
    double sum = 0.0;
    for (const auto &m : p.materials) {
        sum += std::max(0.0, m.unitCost);
    }
    return sum;
}

QVariantMap CraftBookEngine::projectToVariantMap(const CraftProject &p) const
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), p.id);
    m.insert(QStringLiteral("title"), p.title);
    m.insert(QStringLiteral("category"), p.category);
    m.insert(QStringLiteral("subcraft"), p.subcraft);
    m.insert(QStringLiteral("status"), p.status);
    m.insert(QStringLiteral("recipient"), p.recipient);
    m.insert(QStringLiteral("dueDate"), p.dueDateIso);
    m.insert(QStringLiteral("createdDate"), p.createdDateIso);
    m.insert(QStringLiteral("completedDate"), p.completedDateIso);
    m.insert(QStringLiteral("techNotes"), p.techNotes);
    m.insert(QStringLiteral("photoPath"), p.photoPath);
    m.insert(QStringLiteral("nextTimeNotes"), p.nextTimeNotes);
    m.insert(QStringLiteral("workedMinutes"), p.workedMinutes);
    m.insert(QStringLiteral("workedLabel"), formatMinutesHuman(p.workedMinutes));
    m.insert(QStringLiteral("progressPct"), computeProgressPercent(p));
    m.insert(QStringLiteral("materialTotal"), computeMaterialTotal(p));

    QVariantList stepList;
    for (const auto &s : p.steps) {
        QVariantMap sm;
        sm.insert(QStringLiteral("id"), s.id);
        sm.insert(QStringLiteral("title"), s.title);
        sm.insert(QStringLiteral("done"), s.done);
        stepList.append(sm);
    }
    m.insert(QStringLiteral("steps"), stepList);

    QVariantList cntList;
    for (const auto &c : p.counters) {
        QVariantMap cm;
        cm.insert(QStringLiteral("id"), c.id);
        cm.insert(QStringLiteral("label"), c.label);
        cm.insert(QStringLiteral("value"), c.value);
        cm.insert(QStringLiteral("target"), c.target);
        cntList.append(cm);
    }
    m.insert(QStringLiteral("counters"), cntList);

    QVariantList measList;
    for (const auto &me : p.measurements) {
        QVariantMap mm;
        mm.insert(QStringLiteral("id"), me.id);
        mm.insert(QStringLiteral("partName"), me.partName);
        mm.insert(QStringLiteral("dimensions"), me.dimensions);
        mm.insert(QStringLiteral("qty"), me.qty);
        mm.insert(QStringLiteral("note"), me.note);
        mm.insert(QStringLiteral("done"), me.done);
        measList.append(mm);
    }
    m.insert(QStringLiteral("measurements"), measList);

    QVariantList matList;
    for (const auto &ma : p.materials) {
        QVariantMap mm;
        mm.insert(QStringLiteral("id"), ma.id);
        mm.insert(QStringLiteral("name"), ma.name);
        mm.insert(QStringLiteral("qtySpec"), ma.qtySpec);
        mm.insert(QStringLiteral("unitCost"), ma.unitCost);
        mm.insert(QStringLiteral("inStock"), ma.inStock);
        matList.append(mm);
    }
    m.insert(QStringLiteral("materials"), matList);
    return m;
}

QVariantList CraftBookEngine::projects() const
{
    const QString q = m_searchQuery.trimmed().toLower();
    QVariantList out;
    for (const auto &p : m_projects) {
        if (m_filterCategory != QStringLiteral("Tümü") && p.category != m_filterCategory) continue;
        if (m_filterStatus != QStringLiteral("Tümü") && p.status != m_filterStatus) continue;
        if (!q.isEmpty()) {
            const bool match = p.title.toLower().contains(q)
                || p.category.toLower().contains(q)
                || p.subcraft.toLower().contains(q)
                || p.techNotes.toLower().contains(q);
            if (!match) continue;
        }
        out.append(projectToVariantMap(p));
    }
    return out;
}

QVariantList CraftBookEngine::completedProjects() const
{
    QVariantList out;
    for (const auto &p : m_projects) {
        if (p.status == QStringLiteral("Tamamlandı")) {
            out.append(projectToVariantMap(p));
        }
    }
    return out;
}

QVariantMap CraftBookEngine::activeProject() const
{
    const CraftProject *p = findActiveProject();
    return p ? projectToVariantMap(*p) : QVariantMap{};
}

QVariantMap CraftBookEngine::studioSummary() const
{
    int activeCount = 0;
    int completedCount = 0;
    int totalMins = 0;
    int pendingShopping = 0;
    for (const auto &p : m_projects) {
        totalMins += p.workedMinutes;
        if (p.status == QStringLiteral("Tamamlandı")) ++completedCount;
        else if (p.status == QStringLiteral("Devam Ediyor")) ++activeCount;
    }
    for (const auto &s : m_shoppingList) {
        if (!s.bought) ++pendingShopping;
    }
    QVariantMap m;
    m.insert(QStringLiteral("totalProjects"), m_projects.size());
    m.insert(QStringLiteral("activeCount"), activeCount);
    m.insert(QStringLiteral("completedCount"), completedCount);
    m.insert(QStringLiteral("totalWorkedLabel"), formatMinutesHuman(totalMins));
    m.insert(QStringLiteral("inventoryCount"), m_inventory.size());
    m.insert(QStringLiteral("pendingShopping"), pendingShopping);
    return m;
}

// --- Project CRUD ---

QString CraftBookEngine::createProject(const QString &title,
                                       const QString &category,
                                       const QString &subcraft,
                                       const QString &recipient,
                                       const QString &dueDateIso,
                                       const QString &techNotes)
{
    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) {
        setStatus(QStringLiteral("Proje adı boş olamaz."));
        return {};
    }
    CraftProject p;
    p.id = QStringLiteral("proj-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    p.title = cleanTitle;
    p.category = category.trimmed().isEmpty() ? QStringLiteral("Diğer") : category.trimmed();
    p.subcraft = subcraft.trimmed();
    p.status = QStringLiteral("Devam Ediyor");
    p.recipient = recipient.trimmed().isEmpty() ? QStringLiteral("Kendim için") : recipient.trimmed();
    p.dueDateIso = dueDateIso.trimmed();
    p.createdDateIso = QDate::currentDate().toString(Qt::ISODate);
    p.techNotes = techNotes.trimmed();

    m_projects.prepend(p);
    m_activeProjectId = p.id;
    saveToDisk();
    setStatus(QStringLiteral("Yeni proje oluşturuldu: %1").arg(p.title));
    emit dataChanged();
    return p.id;
}

bool CraftBookEngine::selectProject(const QString &projectId)
{
    for (const auto &p : m_projects) {
        if (p.id == projectId) {
            m_activeProjectId = projectId;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::updateActiveProjectMeta(const QString &title,
                                              const QString &category,
                                              const QString &status,
                                              const QString &recipient,
                                              const QString &dueDateIso,
                                              const QString &techNotes,
                                              const QString &photoPath,
                                              const QString &nextTimeNotes)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    if (!title.trimmed().isEmpty()) p->title = title.trimmed();
    if (!category.trimmed().isEmpty()) p->category = category.trimmed();
    if (!status.trimmed().isEmpty()) {
        p->status = status.trimmed();
        if (p->status == QStringLiteral("Tamamlandı") && p->completedDateIso.isEmpty()) {
            p->completedDateIso = QDate::currentDate().toString(Qt::ISODate);
        }
    }
    p->recipient = recipient.trimmed();
    p->dueDateIso = dueDateIso.trimmed();
    p->techNotes = techNotes.trimmed();
    p->photoPath = normalizeLocalPath(photoPath);
    p->nextTimeNotes = nextTimeNotes.trimmed();
    saveToDisk();
    setStatus(QStringLiteral("Proje güncellendi: %1").arg(p->title));
    emit dataChanged();
    return true;
}

bool CraftBookEngine::deleteProject(const QString &projectId)
{
    for (int i = 0; i < m_projects.size(); ++i) {
        if (m_projects[i].id == projectId) {
            m_projects.removeAt(i);
            if (m_activeProjectId == projectId) {
                m_activeProjectId = m_projects.isEmpty() ? QString() : m_projects.first().id;
            }
            saveToDisk();
            setStatus(QStringLiteral("Proje silindi."));
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QString CraftBookEngine::startProjectFromGuide(const QString &subcraftId)
{
    for (const auto &s : kSubcrafts) {
        if (QString::fromLatin1(s.id) == subcraftId) {
            const QString id = createProject(
                QStringLiteral("%1 — İlk Proje").arg(QString::fromUtf8(s.name)),
                QString::fromUtf8(s.projectCategory),
                QString::fromUtf8(s.name),
                QStringLiteral("Öğrenme Çalışması"),
                QString(),
                QString::fromUtf8(s.firstProject));
            CraftProject *p = findActiveProjectMutable();
            if (p && p->id == id) {
                const QStringList steps = QString::fromUtf8(s.starterStepsPipe).split(QLatin1Char('|'), Qt::SkipEmptyParts);
                for (const QString &st : steps) {
                    p->steps.append({QStringLiteral("st-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6), st.trimmed(), false});
                }
                if (p->category == QStringLiteral("Örgü / Tığ İşi")) {
                    p->counters.append({QStringLiteral("cnt-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                                        QStringLiteral("Ana Sıra"), 0, 50});
                }
                saveToDisk();
                emit dataChanged();
            }
            return id;
        }
    }
    return {};
}

// --- Work Timer ---

void CraftBookEngine::startWorkTimer()
{
    m_workTimerRunning = true;
    m_workStartedAt = QDateTime::currentDateTimeUtc();
    if (!m_tickTimer.isActive()) m_tickTimer.start();
    setStatus(QStringLiteral("Atölye çalışma sayacı başlatıldı."));
    emit timerChanged();
}

bool CraftBookEngine::stopAndSaveWorkTimer()
{
    if (!m_workTimerRunning) return false;
    const qint64 secs = std::max<qint64>(60, m_workStartedAt.secsTo(QDateTime::currentDateTimeUtc()));
    const int mins = static_cast<int>((secs + 30) / 60);
    m_workTimerRunning = false;
    m_tickTimer.stop();
    emit timerChanged();
    return addManualWorkMinutes(mins);
}

void CraftBookEngine::cancelWorkTimer()
{
    m_workTimerRunning = false;
    m_tickTimer.stop();
    emit timerChanged();
}

QString CraftBookEngine::workTimerElapsedText() const
{
    if (!m_workTimerRunning || !m_workStartedAt.isValid()) return QStringLiteral("00:00");
    const qint64 secs = std::max<qint64>(0, m_workStartedAt.secsTo(QDateTime::currentDateTimeUtc()));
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

bool CraftBookEngine::addManualWorkMinutes(int minutes)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p || minutes <= 0) return false;
    p->workedMinutes += minutes;
    saveToDisk();
    setStatus(QStringLiteral("+%1 eklendi (Toplam: %2).").arg(formatMinutesHuman(minutes), formatMinutesHuman(p->workedMinutes)));
    emit dataChanged();
    return true;
}

// --- Steps, Counters, Measurements, Materials ---

bool CraftBookEngine::addStep(const QString &title)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p || title.trimmed().isEmpty()) return false;
    p->steps.append({QStringLiteral("st-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6), title.trimmed(), false});
    saveToDisk();
    emit dataChanged();
    return true;
}

bool CraftBookEngine::toggleStep(const QString &stepId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (auto &s : p->steps) {
        if (s.id == stepId) {
            s.done = !s.done;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::deleteStep(const QString &stepId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (int i = 0; i < p->steps.size(); ++i) {
        if (p->steps[i].id == stepId) {
            p->steps.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::addCounter(const QString &label, int target)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p || label.trimmed().isEmpty()) return false;
    p->counters.append({QStringLiteral("cnt-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                        label.trimmed(), 0, std::max(0, target)});
    saveToDisk();
    emit dataChanged();
    return true;
}

bool CraftBookEngine::adjustCounter(const QString &counterId, int delta)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (auto &c : p->counters) {
        if (c.id == counterId) {
            c.value = std::max(0, c.value + delta);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::resetCounter(const QString &counterId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (auto &c : p->counters) {
        if (c.id == counterId) {
            c.value = 0;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::deleteCounter(const QString &counterId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (int i = 0; i < p->counters.size(); ++i) {
        if (p->counters[i].id == counterId) {
            p->counters.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::addMeasurement(const QString &partName, const QString &dimensions, int qty, const QString &note)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p || partName.trimmed().isEmpty()) return false;
    p->measurements.append({QStringLiteral("ms-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                            partName.trimmed(), dimensions.trimmed(), std::max(1, qty), note.trimmed(), false});
    saveToDisk();
    emit dataChanged();
    return true;
}

bool CraftBookEngine::toggleMeasurementDone(const QString &measId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (auto &m : p->measurements) {
        if (m.id == measId) {
            m.done = !m.done;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::deleteMeasurement(const QString &measId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (int i = 0; i < p->measurements.size(); ++i) {
        if (p->measurements[i].id == measId) {
            p->measurements.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::addProjectMaterial(const QString &name, const QString &qtySpec, double unitCost, bool inStock)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p || name.trimmed().isEmpty()) return false;
    p->materials.append({QStringLiteral("mat-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                         name.trimmed(), qtySpec.trimmed(), std::max(0.0, unitCost), inStock});
    saveToDisk();
    emit dataChanged();
    return true;
}

bool CraftBookEngine::toggleProjectMaterialStock(const QString &matId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (auto &m : p->materials) {
        if (m.id == matId) {
            m.inStock = !m.inStock;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::deleteProjectMaterial(const QString &matId)
{
    CraftProject *p = findActiveProjectMutable();
    if (!p) return false;
    for (int i = 0; i < p->materials.size(); ++i) {
        if (p->materials[i].id == matId) {
            p->materials.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

int CraftBookEngine::sendMissingMaterialsToShoppingList()
{
    const CraftProject *p = findActiveProject();
    if (!p) return 0;
    int added = 0;
    for (const auto &mat : p->materials) {
        if (mat.inStock) continue;
        bool exists = false;
        for (const auto &sh : m_shoppingList) {
            if (!sh.bought && sh.name.compare(mat.name, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            m_shoppingList.append({QStringLiteral("sh-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                                   mat.name, mat.qtySpec, p->title, false});
            ++added;
        }
    }
    if (added > 0) {
        saveToDisk();
        emit dataChanged();
    }
    setStatus(added > 0
                  ? QStringLiteral("%1 eksik malzeme alışveriş listesine aktarıldı.").arg(added)
                  : QStringLiteral("Eksik malzeme bulunmadı veya zaten listede."));
    return added;
}

// --- Inventory & Shopping ---

QVariantList CraftBookEngine::inventory() const
{
    QVariantList out;
    for (const auto &it : m_inventory) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), it.id);
        m.insert(QStringLiteral("name"), it.name);
        m.insert(QStringLiteral("category"), it.category);
        m.insert(QStringLiteral("colorLot"), it.colorLot);
        m.insert(QStringLiteral("quantity"), it.quantity);
        m.insert(QStringLiteral("notes"), it.notes);
        out.append(m);
    }
    return out;
}

bool CraftBookEngine::addInventoryItem(const QString &name,
                                       const QString &category,
                                       const QString &colorLot,
                                       const QString &quantity,
                                       const QString &notes)
{
    if (name.trimmed().isEmpty()) return false;
    m_inventory.prepend({QStringLiteral("inv-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                         name.trimmed(),
                         category.trimmed().isEmpty() ? QStringLiteral("Genel") : category.trimmed(),
                         colorLot.trimmed(),
                         quantity.trimmed(),
                         notes.trimmed()});
    saveToDisk();
    setStatus(QStringLiteral("Envantere eklendi: %1").arg(name.trimmed()));
    emit dataChanged();
    return true;
}

bool CraftBookEngine::deleteInventoryItem(const QString &itemId)
{
    for (int i = 0; i < m_inventory.size(); ++i) {
        if (m_inventory[i].id == itemId) {
            m_inventory.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QVariantList CraftBookEngine::shoppingList() const
{
    QVariantList out;
    for (const auto &it : m_shoppingList) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), it.id);
        m.insert(QStringLiteral("name"), it.name);
        m.insert(QStringLiteral("qtySpec"), it.qtySpec);
        m.insert(QStringLiteral("projectRef"), it.projectRef);
        m.insert(QStringLiteral("bought"), it.bought);
        out.append(m);
    }
    return out;
}

bool CraftBookEngine::addShoppingItem(const QString &name, const QString &qtySpec, const QString &projectRef)
{
    if (name.trimmed().isEmpty()) return false;
    m_shoppingList.prepend({QStringLiteral("sh-") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(6),
                            name.trimmed(), qtySpec.trimmed(), projectRef.trimmed(), false});
    saveToDisk();
    emit dataChanged();
    return true;
}

bool CraftBookEngine::toggleShoppingItem(const QString &itemId)
{
    for (auto &s : m_shoppingList) {
        if (s.id == itemId) {
            s.bought = !s.bought;
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool CraftBookEngine::deleteShoppingItem(const QString &itemId)
{
    for (int i = 0; i < m_shoppingList.size(); ++i) {
        if (m_shoppingList[i].id == itemId) {
            m_shoppingList.removeAt(i);
            saveToDisk();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

// --- 2-Level Craft Learning Guide ---

QStringList CraftBookEngine::learnMainCategories() const
{
    return {
        QStringLiteral("Tümü"),
        QStringLiteral("Örgü & İplik"),
        QStringLiteral("Dikiş & Tekstil"),
        QStringLiteral("Nakış & İşleme"),
        QStringLiteral("Seramik & Çömlek"),
        QStringLiteral("Ahşap İşleri"),
        QStringLiteral("Deri, Takı & Geleneksel")
    };
}

void CraftBookEngine::setSelectedLearnMainCategory(const QString &cat)
{
    if (m_selectedLearnMainCategory == cat) return;
    m_selectedLearnMainCategory = cat;
    // Auto-select first matching subcraft so Level 2 detail stays in sync
    const QVariantList subs = learnSubcrafts();
    if (!subs.isEmpty()) {
        m_selectedSubcraftId = subs.first().toMap().value(QStringLiteral("id")).toString();
    }
    emit learnChanged();
}

void CraftBookEngine::setLearnSearchQuery(const QString &q)
{
    if (m_learnSearchQuery == q) return;
    m_learnSearchQuery = q;
    const QVariantList subs = learnSubcrafts();
    if (!subs.isEmpty()) {
        bool stillPresent = false;
        for (const auto &v : subs) {
            if (v.toMap().value(QStringLiteral("id")).toString() == m_selectedSubcraftId) {
                stillPresent = true;
                break;
            }
        }
        if (!stillPresent) {
            m_selectedSubcraftId = subs.first().toMap().value(QStringLiteral("id")).toString();
        }
    }
    emit learnChanged();
}

void CraftBookEngine::setSelectedSubcraftId(const QString &id)
{
    if (m_selectedSubcraftId == id) return;
    m_selectedSubcraftId = id;
    emit learnChanged();
}

QVariantList CraftBookEngine::learnSubcrafts() const
{
    const QString q = m_learnSearchQuery.trimmed().toLower();
    const bool filterMain = !m_selectedLearnMainCategory.isEmpty() && m_selectedLearnMainCategory != QStringLiteral("Tümü");

    QVariantList out;
    for (const auto &s : kSubcrafts) {
        const QString mainCat = QString::fromUtf8(s.mainCategory);
        if (filterMain && mainCat != m_selectedLearnMainCategory) continue;

        const QString name = QString::fromUtf8(s.name);
        const QString shortSum = QString::fromUtf8(s.shortSummary);
        const QString overview = QString::fromUtf8(s.overview);
        if (!q.isEmpty()) {
            const bool match = name.toLower().contains(q)
                || mainCat.toLower().contains(q)
                || shortSum.toLower().contains(q)
                || overview.toLower().contains(q);
            if (!match) continue;
        }

        QVariantMap m;
        m.insert(QStringLiteral("id"), QString::fromLatin1(s.id));
        m.insert(QStringLiteral("mainCategory"), mainCat);
        m.insert(QStringLiteral("name"), name);
        m.insert(QStringLiteral("difficulty"), QString::fromUtf8(s.difficulty));
        m.insert(QStringLiteral("shortSummary"), shortSum);
        out.append(m);
    }
    return out;
}

QVariantMap CraftBookEngine::selectedSubcraftDetail() const
{
    for (const auto &s : kSubcrafts) {
        if (QString::fromLatin1(s.id) == m_selectedSubcraftId) {
            QVariantMap m;
            m.insert(QStringLiteral("id"), QString::fromLatin1(s.id));
            m.insert(QStringLiteral("mainCategory"), QString::fromUtf8(s.mainCategory));
            m.insert(QStringLiteral("name"), QString::fromUtf8(s.name));
            m.insert(QStringLiteral("difficulty"), QString::fromUtf8(s.difficulty));
            m.insert(QStringLiteral("shortSummary"), QString::fromUtf8(s.shortSummary));
            m.insert(QStringLiteral("overview"), QString::fromUtf8(s.overview));
            m.insert(QStringLiteral("starterTools"), QString::fromUtf8(s.starterTools));
            m.insert(QStringLiteral("coreTechniques"), QString::fromUtf8(s.coreTechniques));
            m.insert(QStringLiteral("commonMistakes"), QString::fromUtf8(s.commonMistakes));
            m.insert(QStringLiteral("firstProject"), QString::fromUtf8(s.firstProject));
            return m;
        }
    }
    return {};
}

// --- Glossary & Calculators ---

void CraftBookEngine::setGlossaryQuery(const QString &q)
{
    if (m_glossaryQuery == q) return;
    m_glossaryQuery = q;
    emit glossaryChanged();
}

QVariantList CraftBookEngine::techniqueGlossary() const
{
    const QString q = m_glossaryQuery.trimmed().toLower();
    QVariantList out;
    for (const auto &g : kGlossary) {
        const QString cat = QString::fromUtf8(g.category);
        const QString tr = QString::fromUtf8(g.termTr);
        const QString en = QString::fromUtf8(g.termEn);
        const QString mean = QString::fromUtf8(g.meaning);
        if (!q.isEmpty() && !cat.toLower().contains(q) && !tr.toLower().contains(q)
            && !en.toLower().contains(q) && !mean.toLower().contains(q)) {
            continue;
        }
        QVariantMap m;
        m.insert(QStringLiteral("category"), cat);
        m.insert(QStringLiteral("termTr"), tr);
        m.insert(QStringLiteral("termEn"), en);
        m.insert(QStringLiteral("meaning"), mean);
        out.append(m);
    }
    return out;
}

QVariantList CraftBookEngine::needleSizeTable() const
{
    struct Row { const char *mm; const char *us; const char *uk; const char *yarn; };
    constexpr Row kRows[] = {
        {"2.0 mm", "US 0", "UK 14", "Dantel / Amigurumi İnce"},
        {"2.5 mm", "US 1.5", "UK 12", "Amigurumi Pamuklu"},
        {"3.0 mm", "US 2.5", "UK 11", "Fingering / Bebek İpi"},
        {"3.5 mm", "US 4 (E)", "UK 9", "Sport / İnce DK"},
        {"4.0 mm", "US 6 (G)", "UK 8", "DK (Çift Katlı)"},
        {"4.5 mm", "US 7", "UK 7", "DK / Orta Kalınlık"},
        {"5.0 mm", "US 8 (H)", "UK 6", "Worsted / Aran"},
        {"6.0 mm", "US 10 (J)", "UK 4", "Kalın Yün (Bulky)"},
        {"8.0 mm", "US 11 (L)", "UK 0", "Süper Kalın (Super Bulky)"}
    };
    QVariantList out;
    for (const auto &r : kRows) {
        QVariantMap m;
        m.insert(QStringLiteral("mm"), QString::fromUtf8(r.mm));
        m.insert(QStringLiteral("us"), QString::fromUtf8(r.us));
        m.insert(QStringLiteral("uk"), QString::fromUtf8(r.uk));
        m.insert(QStringLiteral("yarn"), QString::fromUtf8(r.yarn));
        out.append(m);
    }
    return out;
}

QVariantMap CraftBookEngine::calculateGaugeStitches(double swatchStitchesPer10Cm,
                                                    double swatchRowsPer10Cm,
                                                    double targetWidthCm,
                                                    double targetHeightCm)
{
    const int neededStitches = (swatchStitchesPer10Cm > 0.0 && targetWidthCm > 0.0)
        ? static_cast<int>(std::round((swatchStitchesPer10Cm / 10.0) * targetWidthCm))
        : 0;
    const int neededRows = (swatchRowsPer10Cm > 0.0 && targetHeightCm > 0.0)
        ? static_cast<int>(std::round((swatchRowsPer10Cm / 10.0) * targetHeightCm))
        : 0;
    QVariantMap out;
    out.insert(QStringLiteral("stitches"), neededStitches);
    out.insert(QStringLiteral("rows"), neededRows);
    return out;
}

QVariantMap CraftBookEngine::calculateCraftPrice(double materialCost,
                                                 double hoursWorked,
                                                 double hourlyRate,
                                                 double profitMarginPct)
{
    const double mat = std::max(0.0, materialCost);
    const double labor = std::max(0.0, hoursWorked) * std::max(0.0, hourlyRate);
    const double baseCost = mat + labor;
    const double margin = std::clamp(profitMarginPct, 0.0, 500.0);
    const double suggestedPrice = baseCost * (1.0 + margin / 100.0);
    QVariantMap out;
    out.insert(QStringLiteral("laborCost"), labor);
    out.insert(QStringLiteral("baseCost"), baseCost);
    out.insert(QStringLiteral("suggestedPrice"), suggestedPrice);
    return out;
}

// --- Persistence & Export ---

bool CraftBookEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("activeProjectId"), m_activeProjectId);

    QJsonArray pArr;
    for (const auto &p : m_projects) {
        QJsonObject po;
        po.insert(QStringLiteral("id"), p.id);
        po.insert(QStringLiteral("title"), p.title);
        po.insert(QStringLiteral("category"), p.category);
        po.insert(QStringLiteral("subcraft"), p.subcraft);
        po.insert(QStringLiteral("status"), p.status);
        po.insert(QStringLiteral("recipient"), p.recipient);
        po.insert(QStringLiteral("dueDateIso"), p.dueDateIso);
        po.insert(QStringLiteral("createdDateIso"), p.createdDateIso);
        po.insert(QStringLiteral("completedDateIso"), p.completedDateIso);
        po.insert(QStringLiteral("techNotes"), p.techNotes);
        po.insert(QStringLiteral("photoPath"), p.photoPath);
        po.insert(QStringLiteral("nextTimeNotes"), p.nextTimeNotes);
        po.insert(QStringLiteral("workedMinutes"), p.workedMinutes);

        QJsonArray sArr;
        for (const auto &s : p.steps) {
            sArr.append(QJsonObject{{QStringLiteral("id"), s.id}, {QStringLiteral("title"), s.title}, {QStringLiteral("done"), s.done}});
        }
        po.insert(QStringLiteral("steps"), sArr);

        QJsonArray cArr;
        for (const auto &c : p.counters) {
            cArr.append(QJsonObject{{QStringLiteral("id"), c.id}, {QStringLiteral("label"), c.label}, {QStringLiteral("value"), c.value}, {QStringLiteral("target"), c.target}});
        }
        po.insert(QStringLiteral("counters"), cArr);

        QJsonArray mArr;
        for (const auto &me : p.measurements) {
            mArr.append(QJsonObject{{QStringLiteral("id"), me.id}, {QStringLiteral("partName"), me.partName}, {QStringLiteral("dimensions"), me.dimensions}, {QStringLiteral("qty"), me.qty}, {QStringLiteral("note"), me.note}, {QStringLiteral("done"), me.done}});
        }
        po.insert(QStringLiteral("measurements"), mArr);

        QJsonArray matArr;
        for (const auto &ma : p.materials) {
            matArr.append(QJsonObject{{QStringLiteral("id"), ma.id}, {QStringLiteral("name"), ma.name}, {QStringLiteral("qtySpec"), ma.qtySpec}, {QStringLiteral("unitCost"), ma.unitCost}, {QStringLiteral("inStock"), ma.inStock}});
        }
        po.insert(QStringLiteral("materials"), matArr);
        pArr.append(po);
    }
    root.insert(QStringLiteral("projects"), pArr);

    QJsonArray invArr;
    for (const auto &it : m_inventory) {
        invArr.append(QJsonObject{{QStringLiteral("id"), it.id}, {QStringLiteral("name"), it.name}, {QStringLiteral("category"), it.category}, {QStringLiteral("colorLot"), it.colorLot}, {QStringLiteral("quantity"), it.quantity}, {QStringLiteral("notes"), it.notes}});
    }
    root.insert(QStringLiteral("inventory"), invArr);

    QJsonArray shArr;
    for (const auto &it : m_shoppingList) {
        shArr.append(QJsonObject{{QStringLiteral("id"), it.id}, {QStringLiteral("name"), it.name}, {QStringLiteral("qtySpec"), it.qtySpec}, {QStringLiteral("projectRef"), it.projectRef}, {QStringLiteral("bought"), it.bought}});
    }
    root.insert(QStringLiteral("shoppingList"), shArr);

    QDir().mkpath(m_storageDir);
    QSaveFile f(m_storageFilePath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

void CraftBookEngine::loadFromDisk()
{
    QFile f(m_storageFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    m_activeProjectId = root.value(QStringLiteral("activeProjectId")).toString();
    m_projects.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("projects")).toArray()) {
        const QJsonObject o = v.toObject();
        CraftProject p;
        p.id = o.value(QStringLiteral("id")).toString();
        p.title = o.value(QStringLiteral("title")).toString();
        p.category = o.value(QStringLiteral("category")).toString();
        p.subcraft = o.value(QStringLiteral("subcraft")).toString();
        p.status = o.value(QStringLiteral("status")).toString(QStringLiteral("Devam Ediyor"));
        p.recipient = o.value(QStringLiteral("recipient")).toString();
        p.dueDateIso = o.value(QStringLiteral("dueDateIso")).toString();
        p.createdDateIso = o.value(QStringLiteral("createdDateIso")).toString();
        p.completedDateIso = o.value(QStringLiteral("completedDateIso")).toString();
        p.techNotes = o.value(QStringLiteral("techNotes")).toString();
        p.photoPath = o.value(QStringLiteral("photoPath")).toString();
        p.nextTimeNotes = o.value(QStringLiteral("nextTimeNotes")).toString();
        p.workedMinutes = o.value(QStringLiteral("workedMinutes")).toInt(0);
        for (const QJsonValue &sv : o.value(QStringLiteral("steps")).toArray()) {
            const QJsonObject so = sv.toObject();
            p.steps.append({so.value(QStringLiteral("id")).toString(), so.value(QStringLiteral("title")).toString(), so.value(QStringLiteral("done")).toBool(false)});
        }
        for (const QJsonValue &cv : o.value(QStringLiteral("counters")).toArray()) {
            const QJsonObject co = cv.toObject();
            p.counters.append({co.value(QStringLiteral("id")).toString(), co.value(QStringLiteral("label")).toString(), co.value(QStringLiteral("value")).toInt(0), co.value(QStringLiteral("target")).toInt(0)});
        }
        for (const QJsonValue &mv : o.value(QStringLiteral("measurements")).toArray()) {
            const QJsonObject mo = mv.toObject();
            p.measurements.append({mo.value(QStringLiteral("id")).toString(), mo.value(QStringLiteral("partName")).toString(), mo.value(QStringLiteral("dimensions")).toString(), mo.value(QStringLiteral("qty")).toInt(1), mo.value(QStringLiteral("note")).toString(), mo.value(QStringLiteral("done")).toBool(false)});
        }
        for (const QJsonValue &matv : o.value(QStringLiteral("materials")).toArray()) {
            const QJsonObject mao = matv.toObject();
            p.materials.append({mao.value(QStringLiteral("id")).toString(), mao.value(QStringLiteral("name")).toString(), mao.value(QStringLiteral("qtySpec")).toString(), mao.value(QStringLiteral("unitCost")).toDouble(0.0), mao.value(QStringLiteral("inStock")).toBool(false)});
        }
        m_projects.append(p);
    }

    m_inventory.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("inventory")).toArray()) {
        const QJsonObject o = v.toObject();
        m_inventory.append({o.value(QStringLiteral("id")).toString(), o.value(QStringLiteral("name")).toString(), o.value(QStringLiteral("category")).toString(), o.value(QStringLiteral("colorLot")).toString(), o.value(QStringLiteral("quantity")).toString(), o.value(QStringLiteral("notes")).toString()});
    }

    m_shoppingList.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("shoppingList")).toArray()) {
        const QJsonObject o = v.toObject();
        m_shoppingList.append({o.value(QStringLiteral("id")).toString(), o.value(QStringLiteral("name")).toString(), o.value(QStringLiteral("qtySpec")).toString(), o.value(QStringLiteral("projectRef")).toString(), o.value(QStringLiteral("bought")).toBool(false)});
    }
}

bool CraftBookEngine::exportProjectCardHtml(const QString &filePath)
{
    const CraftProject *p = findActiveProject();
    const QString target = normalizeLocalPath(filePath);
    if (!p || target.isEmpty()) return false;

    QStringList stepRows;
    for (const auto &s : p->steps) {
        stepRows << QStringLiteral("<li>[%1] %2</li>").arg(s.done ? QStringLiteral("✓") : QStringLiteral(" "), s.title.toHtmlEscaped());
    }
    QStringList matRows;
    for (const auto &m : p->materials) {
        matRows << QStringLiteral("<tr><td>%1</td><td>%2</td><td>%3 ₺</td><td>%4</td></tr>")
                       .arg(m.name.toHtmlEscaped(), m.qtySpec.toHtmlEscaped(), QString::number(m.unitCost, 'f', 2), m.inStock ? QStringLiteral("Stokta") : QStringLiteral("Eksik"));
    }

    const QString html = QStringLiteral(
        "<!DOCTYPE html><html lang='tr'><head><meta charset='UTF-8'><title>Zethropol CraftBook — %1</title>"
        "<style>body{font-family:'Noto Sans',sans-serif;color:#0B132B;margin:24px;} "
        ".hdr{background:#0B132B;color:#F0F4FF;padding:16px 20px;border-radius:10px;border-left:5px solid #00E5FF;} "
        ".hdr h1{margin:0;font-size:20px;color:#00E5FF;} "
        "table{width:100%%;border-collapse:collapse;margin-top:8px;} th,td{border:1px solid #CBD5E1;padding:6px 8px;text-align:left;} th{background:#EAF1FB;}</style></head><body>"
        "<div class='hdr'><h1>%1</h1><div>%2 · %3 · Çalışma Süresi: %4 · İlerleme: %%%5</div></div>"
        "<p><b>Teknik Notlar:</b> %6</p>"
        "<h3>Aşamalar</h3><ul>%7</ul>"
        "<h3>Malzeme Listesi (Toplam: %8 ₺)</h3><table><thead><tr><th>Malzeme</th><th>Miktar</th><th>Maliyet</th><th>Durum</th></tr></thead><tbody>%9</tbody></table>"
        "<p><b>Bir Dahaki Sefere Notlar:</b> %10</p></body></html>")
        .arg(p->title.toHtmlEscaped(),
             p->category.toHtmlEscaped(),
             p->status.toHtmlEscaped(),
             formatMinutesHuman(p->workedMinutes),
             QString::number(computeProgressPercent(*p)),
             p->techNotes.isEmpty() ? QStringLiteral("—") : p->techNotes.toHtmlEscaped(),
             stepRows.join(QString()),
             QString::number(computeMaterialTotal(*p), 'f', 2),
             matRows.join(QString()),
             p->nextTimeNotes.isEmpty() ? QStringLiteral("—") : p->nextTimeNotes.toHtmlEscaped());

    QDir().mkpath(QFileInfo(target).absolutePath());
    QSaveFile f(target);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(html.toUtf8());
    const bool ok = f.commit();
    setStatus(ok ? QStringLiteral("Proje kartı dışa aktarıldı: %1").arg(QFileInfo(target).fileName())
                 : QStringLiteral("Proje kartı kaydedilemedi."));
    return ok;
}

bool CraftBookEngine::exportBackupJson(const QString &filePath)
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

bool CraftBookEngine::importBackupJson(const QString &filePath)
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
    ensureSampleProject();
    setStatus(QStringLiteral("Yedek geri yüklendi."));
    emit dataChanged();
    return true;
}

QString CraftBookEngine::defaultExportDirectory() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return docs.isEmpty() ? m_storageDir : docs;
}
