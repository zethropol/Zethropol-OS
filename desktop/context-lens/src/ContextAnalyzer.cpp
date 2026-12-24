#include "ContextAnalyzer.h"

#include <QColor>
#include <QDateTime>
#include <QHash>
#include <QRegularExpression>
#include <QTimeZone>
#include <QUrl>

namespace zethropol::lens {

namespace {

const QHash<QString, QString> &localGlossary() {
    static const QHash<QString, QString> kGlossary = {
        {QStringLiteral("api"), QStringLiteral("Application Programming Interface — Yazılımların birbiriyle standart bir sözleşme üzerinden haberleşmesini sağlayan arayüz.")},
        {QStringLiteral("dns"), QStringLiteral("Domain Name System — Alan adlarını (ör. example.com) IP adreslerine çeviren dağıtık dizin sistemi.")},
        {QStringLiteral("http"), QStringLiteral("Hypertext Transfer Protocol — Web istemcileri ile sunucular arasındaki temel veri aktarım protokolü.")},
        {QStringLiteral("https"), QStringLiteral("HTTP Secure — TLS şifrelemesiyle korunan güvenli HTTP iletişim protokolü.")},
        {QStringLiteral("ssh"), QStringLiteral("Secure Shell — Uzak sistemlere şifreli terminal erişimi ve dosya aktarımı sağlayan ağ protokolü.")},
        {QStringLiteral("tls"), QStringLiteral("Transport Layer Security — Ağ trafiğini şifreleyip kimlik doğrulayan güvenlik protokolü.")},
        {QStringLiteral("vpn"), QStringLiteral("Virtual Private Network — İnternet trafiğini şifreli bir tünel üzerinden yönlendiren sanal özel ağ.")},
        {QStringLiteral("sql"), QStringLiteral("Structured Query Language — İlişkisel veritabanlarında veri sorgulama ve yönetme dili.")},
        {QStringLiteral("ocr"), QStringLiteral("Optical Character Recognition — Görüntü veya taranmış belgelerdeki yazıları metne dönüştürme teknolojisi.")},
        {QStringLiteral("qr"), QStringLiteral("Quick Response — Hızlı okunabilen iki boyutlu matris barkod biçimi.")},
        {QStringLiteral("wayland"), QStringLiteral("Linux masaüstlerinde X11'in yerini alan, daha güvenli ve modern görüntü sunucusu protokolü.")},
        {QStringLiteral("d-bus"), QStringLiteral("Linux sistemlerinde uygulamalar ve sistem servisleri arasında mesajlaşma sağlayan IPC (süreçler arası iletişim) veri yolu.")},
        {QStringLiteral("dbus"), QStringLiteral("Linux sistemlerinde uygulamalar ve sistem servisleri arasında mesajlaşma sağlayan IPC (süreçler arası iletişim) veri yolu.")},
        {QStringLiteral("polkit"), QStringLiteral("PolicyKit — Ayrıcalıksız masaüstü uygulamalarının yetkili sistem işlemleri için izin doğrulamasını yöneten yetkilendirme çerçevesi.")},
        {QStringLiteral("ebpf"), QStringLiteral("Extended Berkeley Packet Filter — Linux çekirdeğinde güvenli korumalı alanda (sandbox) çalışan yüksek performanslı programlama teknolojisi.")},
        {QStringLiteral("cors"), QStringLiteral("Cross-Origin Resource Sharing — Tarayıcılarda farklı kaynaklar (domain) arası HTTP isteklerini denetleyen güvenlik mekanizması.")},
        {QStringLiteral("ci/cd"), QStringLiteral("Continuous Integration / Continuous Delivery — Kodun otomatik derlenmesi, test edilmesi ve dağıtılması süreci.")},
        {QStringLiteral("mvp"), QStringLiteral("Minimum Viable Product — Temel değeri sunan, en yalın çalışır ilk ürün sürümü.")},
        {QStringLiteral("tl;dr"), QStringLiteral("Too Long; Didn't Read — Uzun bir metnin kısa özeti anlamında kullanılan kısaltma.")},
        {QStringLiteral("tldr"), QStringLiteral("Too Long; Didn't Read — Uzun bir metnin kısa özeti anlamında kullanılan kısaltma.")},
        {QStringLiteral("json"), QStringLiteral("JavaScript Object Notation — İnsan tarafından okunabilir, hafif anahtar-değer tabanlı veri değişim biçimi.")},
        {QStringLiteral("yaml"), QStringLiteral("YAML Ain't Markup Language — Yapılandırma dosyalarında sık kullanılan girinti tabanlı veri serileştirme biçimi.")},
        {QStringLiteral("jwt"), QStringLiteral("JSON Web Token — Taraflar arasında imzalı kimlik ve yetki bilgisi taşımak için kullanılan kompakt belirteç biçimi.")},
        {QStringLiteral("rest"), QStringLiteral("Representational State Transfer — HTTP yöntemlerini (GET, POST, PUT, DELETE) kullanan yaygın web API mimari yaklaşımı.")},
        {QStringLiteral("grpc"), QStringLiteral("Google Remote Procedure Call — HTTP/2 ve Protocol Buffers kullanan yüksek performanslı uzak yordam çağrısı çerçevesi.")},
        {QStringLiteral("sdk"), QStringLiteral("Software Development Kit — Belirli bir platform için yazılım geliştirmeye yarayan araç, kütüphane ve belge paketi.")},
        {QStringLiteral("cli"), QStringLiteral("Command-Line Interface — Komut satırı üzerinden metin komutlarıyla çalışan arayüz.")},
        {QStringLiteral("gui"), QStringLiteral("Graphical User Interface — Pencereler, simgeler ve düğmelerle etkileşim sağlayan grafik kullanıcı arayüzü.")},
        {QStringLiteral("uuid"), QStringLiteral("Universally Unique Identifier — Çakışma olasılığı pratikte sıfır olan 128-bit evrensel benzersiz kimlik.")},
        {QStringLiteral("utf-8"), QStringLiteral("Unicode karakterlerini 1-4 bayt arasında kodlayan, web ve Linux'ta standart karakter kodlaması.")},
        {QStringLiteral("btrfs"), QStringLiteral("B-Tree File System — Anlık görüntü (snapshot), sıkıştırma ve veri bütünlüğü doğrulaması sunan modern Linux dosya sistemi.")},
        {QStringLiteral("systemd"), QStringLiteral("Modern Linux dağıtımlarında sistem başlatma, servis yönetimi ve günlükleme görevlerini üstlenen sistem yöneticisi.")},
        {QStringLiteral("pacman"), QStringLiteral("Arch Linux ve türevlerinde paket kurulumu, güncelleme ve bağımlılık çözümlemesi yapan paket yöneticisi.")},
        {QStringLiteral("zethropol"), QStringLiteral("Zethropol OS — Arch tabanlı, Plasma 6 ve yerel servis mimarisi üzerine kurulu modern Linux işletim sistemi.")},
        {QStringLiteral("llm"), QStringLiteral("Large Language Model — Geniş metin verileriyle eğitilmiş, doğal dil anlama ve üretme yeteneğine sahip yapay zekâ modeli.")},
        {QStringLiteral("rag"), QStringLiteral("Retrieval-Augmented Generation — Dil modelinin yanıt üretmeden önce harici bilgi tabanından ilgili belgeleri çekip kullanması tekniği.")},
        {QStringLiteral("ipc"), QStringLiteral("Inter-Process Communication — Aynı sistemdeki farklı süreçlerin veri ve mesaj paylaşmasını sağlayan mekanizmalar.")},
        {QStringLiteral("nat"), QStringLiteral("Network Address Translation — Özel ağ IP adreslerini genel ağ IP adresine dönüştüren ağ tekniği.")},
        {QStringLiteral("ram"), QStringLiteral("Random Access Memory — Çalışan uygulama ve verilerin hızlı erişim için geçici tutulduğu ana bellek.")},
        {QStringLiteral("cpu"), QStringLiteral("Central Processing Unit — Bilgisayarın temel hesaplama ve komut yürütme birimi (işlemci).")},
        {QStringLiteral("gpu"), QStringLiteral("Graphics Processing Unit — Grafik işleme ve paralel yapay zekâ/hesaplama görevleri için özelleşmiş işlemci.")},
        {QStringLiteral("ssd"), QStringLiteral("Solid-State Drive — Hareketli parça içermeyen, flash bellek tabanlı yüksek hızlı depolama birimi.")}
    };
    return kGlossary;
}

const QHash<QString, QString> &localEnTrDictionary() {
    static const QHash<QString, QString> kDict = {
        {QStringLiteral("hello"), QStringLiteral("merhaba")},
        {QStringLiteral("world"), QStringLiteral("dünya")},
        {QStringLiteral("error"), QStringLiteral("hata")},
        {QStringLiteral("warning"), QStringLiteral("uyarı")},
        {QStringLiteral("success"), QStringLiteral("başarılı")},
        {QStringLiteral("failed"), QStringLiteral("başarısız")},
        {QStringLiteral("settings"), QStringLiteral("ayarlar")},
        {QStringLiteral("update"), QStringLiteral("güncelleme")},
        {QStringLiteral("download"), QStringLiteral("indir")},
        {QStringLiteral("upload"), QStringLiteral("yükle")},
        {QStringLiteral("cancel"), QStringLiteral("iptal")},
        {QStringLiteral("confirm"), QStringLiteral("onayla")},
        {QStringLiteral("search"), QStringLiteral("ara")},
        {QStringLiteral("network"), QStringLiteral("ağ")},
        {QStringLiteral("security"), QStringLiteral("güvenlik")},
        {QStringLiteral("permission"), QStringLiteral("izin")},
        {QStringLiteral("denied"), QStringLiteral("reddedildi")},
        {QStringLiteral("clipboard"), QStringLiteral("pano")},
        {QStringLiteral("screenshot"), QStringLiteral("ekran görüntüsü")},
        {QStringLiteral("translation"), QStringLiteral("çeviri")},
        {QStringLiteral("definition"), QStringLiteral("tanım")},
        {QStringLiteral("instant"), QStringLiteral("anlık")},
        {QStringLiteral("context"), QStringLiteral("bağlam")},
        {QStringLiteral("lens"), QStringLiteral("mercek")},
        {QStringLiteral("offline"), QStringLiteral("çevrimdışı")},
        {QStringLiteral("online"), QStringLiteral("çevrimiçi")},
        {QStringLiteral("hybrid"), QStringLiteral("hibrit")},
        {QStringLiteral("privacy"), QStringLiteral("gizlilik")},
        {QStringLiteral("local"), QStringLiteral("yerel")},
        {QStringLiteral("remote"), QStringLiteral("uzak")}
    };
    return kDict;
}

QString parseWifiQr(const QString &payload) {
    // Format: WIFI:T:WPA;S:MySSID;P:MyPass;;
    QString ssid;
    QString auth;
    QString pass;
    const QString body = payload.mid(5);
    const QStringList parts = body.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part.startsWith(QStringLiteral("S:"))) {
            ssid = part.mid(2);
        } else if (part.startsWith(QStringLiteral("T:"))) {
            auth = part.mid(2);
        } else if (part.startsWith(QStringLiteral("P:"))) {
            pass = part.mid(2);
        }
    }
    QStringList lines;
    if (!ssid.isEmpty()) lines << QStringLiteral("Ağ (SSID): %1").arg(ssid);
    if (!auth.isEmpty()) lines << QStringLiteral("Güvenlik: %1").arg(auth);
    if (!pass.isEmpty()) lines << QStringLiteral("Parola: %1").arg(pass);
    return lines.isEmpty() ? payload : lines.join(QLatin1Char('\n'));
}

} // namespace

QString ContextAnalyzer::sanitizeInput(const QString &raw) {
    QString s = raw;
    s.replace(QRegularExpression(QStringLiteral("[\\r\\n\\t]+")), QStringLiteral(" "));
    s.replace(QRegularExpression(QStringLiteral("\\s{2,}")), QStringLiteral(" "));
    return s.trimmed();
}

QString ContextAnalyzer::truncatePreview(const QString &text, int maxLen) {
    if (text.size() <= maxLen) {
        return text;
    }
    return text.left(maxLen - 1).trimmed() + QStringLiteral("…");
}

bool ContextAnalyzer::isSafeHttpUrl(const QString &text) {
    const QUrl url(text.trimmed());
    if (!url.isValid() || url.host().isEmpty()) {
        return false;
    }
    const QString scheme = url.scheme().toLower();
    return scheme == QStringLiteral("http") || scheme == QStringLiteral("https");
}

bool ContextAnalyzer::looksLikeTurkish(const QString &text) {
    static const QRegularExpression trChars(QStringLiteral("[çğıöşüÇĞİÖŞÜ]"));
    if (trChars.match(text).hasMatch()) {
        return true;
    }
    const QString lower = QStringLiteral(" ") + text.toLower() + QStringLiteral(" ");
    static const QStringList trMarkers = {
        QStringLiteral(" ve "), QStringLiteral(" bir "), QStringLiteral(" bu "),
        QStringLiteral(" için "), QStringLiteral(" ile "), QStringLiteral(" nedir"),
        QStringLiteral(" nasıl"), QStringLiteral(" veya ")
    };
    for (const QString &m : trMarkers) {
        if (lower.contains(m)) {
            return true;
        }
    }
    return false;
}

bool ContextAnalyzer::looksLikeShortTermOrAcronym(const QString &text) {
    const QString clean = text.trimmed();
    if (clean.isEmpty() || clean.size() > 36) {
        return false;
    }
    const QStringList words = clean.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.size() > 3) {
        return false;
    }
    // Single uppercase acronym like "API", "eBPF", "CI/CD", "HTTP/3"
    static const QRegularExpression acronymRx(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9/\\-\\.;]{1,12}$"));
    if (words.size() == 1 && acronymRx.match(clean).hasMatch()) {
        int upperCount = 0;
        for (const QChar c : clean) {
            if (c.isUpper()) ++upperCount;
        }
        if (upperCount >= 2) {
            return true;
        }
    }
    return words.size() <= 2;
}

std::optional<LensResult> ContextAnalyzer::analyzeQrPayload(const QString &payload) {
    const QString clean = payload.trimmed();
    if (clean.isEmpty()) {
        return std::nullopt;
    }

    LensResult res;
    res.kind = ContextKind::QrCode;
    res.source = ResolveSource::Local;
    res.badge = QStringLiteral("QR KOD");
    res.sourceLabel = QStringLiteral("Yerel");
    res.inputPreview = truncatePreview(clean, 100);
    res.copyText = clean;

    if (isSafeHttpUrl(clean)) {
        const QUrl url(clean);
        res.title = QStringLiteral("QR Bağlantısı (%1)").arg(url.host());
        res.body = clean;
        res.actionUrl = clean;
    } else if (clean.startsWith(QStringLiteral("WIFI:"), Qt::CaseInsensitive)) {
        res.title = QStringLiteral("Wi-Fi QR Kodu");
        res.body = parseWifiQr(clean);
    } else if (clean.startsWith(QStringLiteral("mailto:"), Qt::CaseInsensitive)) {
        res.title = QStringLiteral("E-posta QR Kodu");
        res.body = clean.mid(7);
    } else {
        res.title = QStringLiteral("QR İçeriği");
        res.body = clean;
    }

    return res;
}

std::optional<QString> ContextAnalyzer::lookupLocalGlossary(const QString &term) {
    const QString key = term.trimmed().toLower();
    const auto &g = localGlossary();
    auto it = g.constFind(key);
    if (it != g.constEnd()) {
        return it.value();
    }
    return std::nullopt;
}

std::optional<QString> ContextAnalyzer::lookupLocalTranslation(const QString &word) {
    const QString key = word.trimmed().toLower();
    const auto &d = localEnTrDictionary();
    auto it = d.constFind(key);
    if (it != d.constEnd()) {
        return it.value();
    }
    return std::nullopt;
}

std::optional<LensResult> ContextAnalyzer::analyzeLocalInstant(const QString &input) {
    const QString clean = sanitizeInput(input);
    if (clean.isEmpty()) {
        return std::nullopt;
    }

    // 1. Safe HTTP/HTTPS URL
    if (isSafeHttpUrl(clean)) {
        const QUrl url(clean);
        LensResult res;
        res.kind = ContextKind::Url;
        res.source = ResolveSource::Local;
        res.badge = QStringLiteral("BAĞLANTI");
        res.sourceLabel = QStringLiteral("Yerel");
        res.inputPreview = truncatePreview(clean, 100);
        res.title = url.host();
        res.body = clean;
        res.copyText = clean;
        res.actionUrl = clean;
        return res;
    }

    // 2. Hex Color Code (#RGB or #RRGGBB)
    static const QRegularExpression hexColorRx(QStringLiteral("^#([0-9A-Fa-f]{3}|[0-9A-Fa-f]{6})$"));
    if (hexColorRx.match(clean).hasMatch()) {
        const QColor color(clean);
        if (color.isValid()) {
            LensResult res;
            res.kind = ContextKind::ColorCode;
            res.source = ResolveSource::Local;
            res.badge = QStringLiteral("RENK");
            res.sourceLabel = QStringLiteral("Yerel");
            res.inputPreview = clean.toUpper();
            res.title = QStringLiteral("Renk Kodu: %1").arg(color.name().toUpper());
            res.body = QStringLiteral("RGB(%1, %2, %3)\nHSL(%4°, %5%, %6%)")
                           .arg(color.red())
                           .arg(color.green())
                           .arg(color.blue())
                           .arg(color.hslHue() < 0 ? 0 : color.hslHue())
                           .arg(qRound(color.hslSaturationF() * 100.0))
                           .arg(qRound(color.lightnessF() * 100.0));
            res.copyText = color.name().toUpper();
            return res;
        }
    }

    // 3. Unix Timestamp (10 digits seconds or 13 digits milliseconds)
    static const QRegularExpression tsRx(QStringLiteral("^\\d{10}(\\d{3})?$"));
    if (tsRx.match(clean).hasMatch()) {
        bool ok = false;
        const qint64 rawVal = clean.toLongLong(&ok);
        if (ok) {
            const qint64 ms = (clean.size() == 13) ? rawVal : (rawVal * 1000);
            const QDateTime utc = QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::utc());
            const QDateTime local = utc.toLocalTime();
            LensResult res;
            res.kind = ContextKind::Timestamp;
            res.source = ResolveSource::Local;
            res.badge = QStringLiteral("TARİH");
            res.sourceLabel = QStringLiteral("Yerel");
            res.inputPreview = clean;
            res.title = QStringLiteral("Unix Zaman Damgası");
            res.body = QStringLiteral("Yerel: %1\nUTC: %2")
                           .arg(local.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")),
                                utc.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
            res.copyText = local.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
            return res;
        }
    }

    // 4. Local Glossary (Acronyms & Technical Terms)
    if (const auto def = lookupLocalGlossary(clean); def.has_value()) {
        LensResult res;
        res.kind = ContextKind::Definition;
        res.source = ResolveSource::Local;
        res.badge = QStringLiteral("TANIM");
        res.sourceLabel = QStringLiteral("Yerel Sözlük");
        res.inputPreview = clean;
        res.title = clean;
        res.body = *def;
        res.copyText = *def;
        return res;
    }

    // 5. Local EN->TR quick dictionary (single word)
    if (const auto tr = lookupLocalTranslation(clean); tr.has_value()) {
        LensResult res;
        res.kind = ContextKind::Translation;
        res.source = ResolveSource::Local;
        res.badge = QStringLiteral("ÇEVİRİ");
        res.sourceLabel = QStringLiteral("Yerel Sözlük");
        res.inputPreview = clean;
        res.title = QStringLiteral("EN → TR");
        res.body = *tr;
        res.copyText = *tr;
        return res;
    }

    return std::nullopt;
}

} // namespace zethropol::lens
