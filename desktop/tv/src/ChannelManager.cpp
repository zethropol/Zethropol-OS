#include "ChannelManager.h"
#include "StreamResolver.h"
#include "StreamSecurity.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <iterator>

namespace zethropol::tv {

namespace {

QString makeStableChannelId(const QString &tvgId, const QString &name, const QString &streamUrl)
{
    const QByteArray material = (tvgId + QLatin1Char('|') + name + QLatin1Char('|') + streamUrl).toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(material, QCryptographicHash::Sha256).toHex().left(16));
}

QString extractM3uAttribute(const QString &extinfHeader, const QString &attrName)
{
    static const QHash<QString, QRegularExpression> kPatterns = {
        {QStringLiteral("tvg-id"), QRegularExpression(QStringLiteral(R"re(tvg-id="([^"]*)")re"), QRegularExpression::CaseInsensitiveOption)},
        {QStringLiteral("tvg-name"), QRegularExpression(QStringLiteral(R"re(tvg-name="([^"]*)")re"), QRegularExpression::CaseInsensitiveOption)},
        {QStringLiteral("tvg-logo"), QRegularExpression(QStringLiteral(R"re(tvg-logo="([^"]*)")re"), QRegularExpression::CaseInsensitiveOption)},
        {QStringLiteral("group-title"), QRegularExpression(QStringLiteral(R"re(group-title="([^"]*)")re"), QRegularExpression::CaseInsensitiveOption)},
        {QStringLiteral("radio"), QRegularExpression(QStringLiteral(R"re(radio="([^"]*)")re"), QRegularExpression::CaseInsensitiveOption)},
    };
    const auto it = kPatterns.find(attrName);
    if (it == kPatterns.end()) {
        return QString();
    }
    const QRegularExpressionMatch match = it->match(extinfHeader);
    return match.hasMatch() ? match.captured(1) : QString();
}

constexpr int kStateSchemaVersion = 23;

QString inferMediaType(const QString &explicitType, const QString &group, const QString &streamUrl)
{
    const QString t = explicitType.trimmed().toLower();
    if (t == QStringLiteral("radio")) {
        return QStringLiteral("radio");
    }
    if (t == QStringLiteral("tv")) {
        return QStringLiteral("tv");
    }
    const QString g = group.toLower();
    if (g.contains(QStringLiteral("radyo")) || g.contains(QStringLiteral("radio"))) {
        return QStringLiteral("radio");
    }
    const QUrl parsed(streamUrl.trimmed());
    const QString pathLower = parsed.path().toLower();
    if (pathLower.endsWith(QStringLiteral(".aac"))
        || pathLower.endsWith(QStringLiteral(".mp3"))
        || pathLower.endsWith(QStringLiteral(".ogg"))
        || pathLower.endsWith(QStringLiteral(".opus"))
        || pathLower.endsWith(QStringLiteral(".flac"))) {
        return QStringLiteral("radio");
    }
    return QStringLiteral("tv");
}

bool isLegacyPhase1Default(const ChannelEntry &ch)
{
    return ch.tvgId.startsWith(QStringLiteral("zethropol.demo."));
}

bool isLegacyPhase2Default(const ChannelEntry &ch)
{
    struct LegacySeed {
        const char *tvgId;
        const char *streamUrl;
        const char *sourcePageUrl;
    };
    static const LegacySeed kPhase2Seeds[] = {
        {"TRT1.tr", "https://tv-trt1.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-1"},
        {"TRTCocuk.tr", "https://tv-trtcocuk.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-cocuk"},
        {"TRTHaber.tr", "https://tv-trthaber.medya.trt.com.tr/master.m3u8", "https://www.trthaber.com/canli-yayin"},
        {"TRTWorld.tr", "https://tv-trtworld.live.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-world"},
        {"AlJazeeraEnglish.qa", "https://live-hls-web-aje-fa.thehlive.com/AJE/index.m3u8", "https://www.aljazeera.com/live"},
        {"France24English.fr", "https://live.france24.com/hls/live/2037218/F24_EN_HI_HLS/master_5000.m3u8", "https://www.france24.com/en/live"},
        {"TRTBelgesel.tr", "https://tv-trtbelgesel.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-belgesel"},
        {"NHKWorldJapan.jp", "https://nhkwlive-xjp.akamaized.net/hls/live/2003458/nhkwlive-xjp-en/index_4M.m3u8", "https://www3.nhk.or.jp/nhkworld/en/live/"},
        {"TRTSpor.tr", "https://tv-trtspor1.medya.trt.com.tr/master.m3u8", "https://www.trtspor.com.tr/canli-yayin"},
        {"TRTSpor2.tr", "https://tv-trtspor2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-spor-yildiz"},
        {"TRT2.tr", "https://tv-trt2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-2"},
        {"TRTMuzik.tr", "https://tv-trtmuzik.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-muzik"},
    };
    for (const LegacySeed &seed : kPhase2Seeds) {
        if (ch.tvgId == QLatin1String(seed.tvgId)) {
            if (ch.streamUrl == QLatin1String(seed.streamUrl)
                || ch.sourcePageUrl == QLatin1String(seed.sourcePageUrl)) {
                return true;
            }
        }
    }
    return false;
}

bool isLegacyPhase3Default(const ChannelEntry &ch)
{
    struct LegacyV3Seed {
        const char *tvgId;
        const char *streamUrl;
        const char *sourcePageUrl;
    };
    static const LegacyV3Seed kPhase3Seeds[] = {
        {"TRT1.tr", "https://tv-trt1.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-1"},
        {"ATV.tr", "https://trkvz-live.daioncdn.net/atv/atv.m3u8", "https://www.atv.com.tr/canli-yayin"},
        {"ShowTV.tr", "https://ciner-live.daioncdn.net/showtv/showtv.m3u8", "https://www.showtv.com.tr/canli-yayin"},
        {"StarTV.tr", "https://dogus-live.daioncdn.net/startv/startv.m3u8", "https://www.startv.com.tr/canli-yayin"},
        {"KanalD.tr", "https://demiroren-live.daioncdn.net/kanald/kanald.m3u8", "https://www.kanald.com.tr/canli-yayin"},
        {"NOW.tr", "", "https://www.nowtv.com.tr/canli-yayin"},
        {"TV8.tr", "https://tv8-live.daioncdn.net/tv8/tv8.m3u8", "https://www.tv8.com.tr/canli-yayin"},
        {"Kanal7.tr", "https://kanal7-live.daioncdn.net/kanal7/kanal7.m3u8", "https://www.kanal7.com/canli-yayin"},
        {"BeyazTV.tr", "https://beyaztv-live.daioncdn.net/beyaztv/beyaztv.m3u8", "https://www.beyaztv.com.tr/canli-yayin/"},
        {"TV85.tr", "https://tv8.daioncdn.net/tv8bucuk/tv8bucuk.m3u8", "https://www.tv8bucuk.com/canli-yayin"},
        {"TRTHaber.tr", "https://tv-trthaber.medya.trt.com.tr/master.m3u8", "https://www.trthaber.com/canli-yayin"},
        {"NTV.tr", "https://dogus-live.daioncdn.net/ntv/ntv.m3u8", "https://www.ntv.com.tr/canli-yayin/ntv"},
        {"CNNTurk.tr", "https://demiroren-live.daioncdn.net/cnnturk/cnnturk.m3u8", "https://www.cnnturk.com/canli-yayin"},
        {"Haberturk.tr", "https://ciner-live.daioncdn.net/haberturktv/haberturktv.m3u8", "https://www.haberturk.com/canliyayin"},
        {"HalkTV.tr", "https://halktv-live.daioncdn.net/halktv/halktv.m3u8", "https://halktv.com.tr/canli-yayin"},
        {"SozcuTV.tr", "", "https://www.szctv.com.tr/canli-yayin"},
        {"AHaber.tr", "https://trkvz-live.daioncdn.net/ahaber/ahaber.m3u8", "https://www.ahaber.com.tr/canli-yayin"},
        {"Tele1.tr", "", "https://tele1.com.tr/canli-yayin/"},
        {"HaberGlobal.tr", "https://haberglobal-live.daioncdn.net/haberglobal/haberglobal.m3u8", "https://haberglobal.com.tr/canli-yayin"},
        {"TGRTHaber.tr", "https://tgrthaber-live.daioncdn.net/tgrthaber/tgrthaber.m3u8", "https://www.tgrthaber.com/canli-yayin"},
        {"TRTSpor.tr", "https://tv-trtspor1.medya.trt.com.tr/master.m3u8", "https://www.trtspor.com.tr/canli-yayin"},
        {"TRTSpor2.tr", "https://tv-trtspor2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-spor-yildiz"},
        {"TRTBelgesel.tr", "https://tv-trtbelgesel.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-belgesel"},
        {"TRTCocuk.tr", "https://tv-trtcocuk.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-cocuk"},
        {"TRT2.tr", "https://tv-trt2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-2"},
    };
    for (const LegacyV3Seed &seed : kPhase3Seeds) {
        if (ch.tvgId == QLatin1String(seed.tvgId)) {
            const bool streamMatches = (seed.streamUrl[0] != '\0' && ch.streamUrl == QLatin1String(seed.streamUrl));
            const bool pageMatches = (ch.sourcePageUrl == QLatin1String(seed.sourcePageUrl));
            if (streamMatches || pageMatches) {
                return true;
            }
        }
    }
    return false;
}

bool isLegacyPhase4Default(const ChannelEntry &ch)
{
    struct LegacyV4Seed {
        const char *tvgId;
        const char *streamUrl;
        const char *sourcePageUrl;
    };
    static const LegacyV4Seed kPhase4Seeds[] = {
        {"TRT1.tr", "https://tv-trt1.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-1"},
        {"ATV.tr", "", "https://www.atv.com.tr/canli-yayin"},
        {"ShowTV.tr", "https://ciner.daioncdn.net/showtv/showtv.m3u8?ce=3&app=4bc856ef-4c68-4a94-bc87-37dfaaa66558", "https://www.showtv.com.tr/canli-yayin"},
        {"StarTV.tr", "https://dogus.daioncdn.net/startv/startv.m3u8?app=startv_web&ce=3", "https://www.startv.com.tr/canli-yayin"},
        {"KanalD.tr", "https://demiroren.daioncdn.net/kanald/kanald.m3u8?app=kanald_web&ce=3", "https://www.kanald.com.tr/canli-yayin"},
        {"NOW.tr", "", "https://www.nowtv.com.tr/canli-yayin"},
        {"TV8.tr", "https://tv8.daioncdn.net/tv8/tv8.m3u8?app=7ddc255a-ef47-4e81-ab14-c0e5f2949788&ce=3", "https://www.tv8.com.tr/canli-yayin"},
        {"Kanal7.tr", "https://kanal7-live.daioncdn.net/kanal7/kanal7.m3u8", "https://www.kanal7.com/canli-izle"},
        {"BeyazTV.tr", "https://beyaztv-live.daioncdn.net/beyaztv/beyaztv.m3u8", "https://www.beyaztv.com.tr/canli-yayin/"},
        {"TV85.tr", "https://tv8.daioncdn.net/tv8bucuk/tv8bucuk.m3u8?app=tv8bucuk_web&ce=3", "https://www.tv8bucuk.com/tv8-5-canli-yayin"},
        {"TRTHaber.tr", "https://tv-trthaber.medya.trt.com.tr/master.m3u8", "https://www.tabii.com/tr/watch/live/trthaber"},
        {"NTV.tr", "https://dogus.daioncdn.net/ntv/ntv.m3u8?app=ntv_web&ce=3", "https://www.ntv.com.tr/canli-yayin/ntv"},
        {"CNNTurk.tr", "", "https://www.cnnturk.com/action/media/62d6814670380e2cdc7c124c"},
        {"Haberturk.tr", "https://ciner.daioncdn.net/haberturktv/haberturktv.m3u8?app=c98ab0b0-50cc-495b-bb37-778e91f5ff5b&ce=3", "https://www.haberturk.com/canliyayin"},
        {"HalkTV.tr", "https://halktv-live.daioncdn.net/halktv/halktv.m3u8", "https://halktv.com.tr/canli-yayin"},
        {"SozcuTV.tr", "", "https://www.youtube.com/@Sozcutelevizyonu/live"},
        {"AHaber.tr", "https://trkvz-live.ercdn.net/ahaberhd/ahaberhd.m3u8", "https://www.ahaber.com.tr/video/canli-yayin"},
        {"Tele1.tr", "", "https://www.tele1.com.tr/canli-yayin/"},
        {"HaberGlobal.tr", "https://tv.ensonhaber.com/haberglobal/haberglobal.m3u8", "https://haberglobal.com/canli-yayin"},
        {"TGRTHaber.tr", "https://tgrthaber-live.daioncdn.net/tgrthaber/tgrthaber.m3u8", "https://www.tgrthaber.com/canli-yayin"},
        {"TRTSpor.tr", "https://tv-trtspor1.medya.trt.com.tr/master.m3u8", "https://www.trtspor.com.tr/canli-yayin-izle/trt-spor"},
        {"TRTSpor2.tr", "https://tv-trtspor2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-spor-yildiz"},
        {"TRTBelgesel.tr", "https://tv-trtbelgesel.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-belgesel"},
        {"TRTCocuk.tr", "https://tv-trtcocuk.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-cocuk"},
        {"TRT2.tr", "https://tv-trt2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-2"},
    };
    for (const LegacyV4Seed &seed : kPhase4Seeds) {
        if (ch.tvgId == QLatin1String(seed.tvgId)) {
            const bool streamMatches = (seed.streamUrl[0] != '\0' && ch.streamUrl == QLatin1String(seed.streamUrl));
            const bool pageMatches = (ch.sourcePageUrl == QLatin1String(seed.sourcePageUrl));
            if (streamMatches || pageMatches) {
                return true;
            }
        }
    }
    return false;
}

bool isLegacyPhase5Default(const ChannelEntry &ch)
{
    struct LegacyV5Seed {
        const char *tvgId;
        const char *streamUrl;
        const char *sourcePageUrl;
    };
    static const LegacyV5Seed kPhase5Seeds[] = {
        {"TRT1.tr", "https://tv-trt1.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-1"},
        {"ATV.tr", "", "https://www.atv.com.tr/canli-yayin"},
        {"ShowTV.tr", "https://ciner.daioncdn.net/showtv/showtv.m3u8?ce=3&app=4bc856ef-4c68-4a94-bc87-37dfaaa66558", "https://www.showtv.com.tr/canli-yayin"},
        {"StarTV.tr", "https://dogus.daioncdn.net/startv/startv.m3u8?app=startv_web&ce=3", "https://www.startv.com.tr/canli-yayin"},
        {"KanalD.tr", "https://demiroren.daioncdn.net/kanald/kanald.m3u8?app=kanald_web&ce=3", "https://www.kanald.com.tr/canli-yayin"},
        {"NOW.tr", "", "https://www.nowtv.com.tr/canli-yayin"},
        {"TV8.tr", "https://tv8.daioncdn.net/tv8/tv8.m3u8?app=7ddc255a-ef47-4e81-ab14-c0e5f2949788&ce=3", "https://www.tv8.com.tr/canli-yayin"},
        {"Kanal7.tr", "https://kanal7-live.daioncdn.net/kanal7/kanal7.m3u8", "https://www.kanal7.com/canli-izle"},
        {"BeyazTV.tr", "https://beyaztv-live.daioncdn.net/beyaztv/beyaztv.m3u8", "https://www.beyaztv.com.tr/canli-yayin/"},
        {"TV85.tr", "https://tv8.daioncdn.net/tv8bucuk/tv8bucuk.m3u8?app=tv8bucuk_web&ce=3", "https://www.tv8bucuk.com/tv8-5-canli-yayin"},
        {"TRTHaber.tr", "https://tv-trthaber.medya.trt.com.tr/master.m3u8", "https://www.tabii.com/tr/watch/live/trthaber"},
        {"NTV.tr", "https://dogus.daioncdn.net/ntv/ntv.m3u8?app=ntv_web&ce=3", "https://www.ntv.com.tr/canli-yayin/ntv"},
        {"CNNTurk.tr", "", "https://www.cnnturk.com/action/media/62d6814670380e2cdc7c124c"},
        {"Haberturk.tr", "https://ciner.daioncdn.net/haberturktv/haberturktv.m3u8?app=c98ab0b0-50cc-495b-bb37-778e91f5ff5b&ce=3", "https://www.haberturk.com/canliyayin"},
        {"HalkTV.tr", "https://halktv-live.daioncdn.net/halktv/halktv.m3u8", "https://halktv.com.tr/canli-yayin"},
        {"SozcuTV.tr", "", "https://www.youtube.com/@Sozcutelevizyonu/live"},
        {"AHaber.tr", "https://trkvz-live.ercdn.net/ahaberhd/ahaberhd.m3u8", "https://www.ahaber.com.tr/video/canli-yayin"},
        {"Tele1.tr", "", "https://www.tele1.com.tr/canli-yayin/"},
        {"HaberGlobal.tr", "https://tv.ensonhaber.com/haberglobal/haberglobal.m3u8", "https://haberglobal.com/canli-yayin"},
        {"TGRTHaber.tr", "https://tgrthaber-live.daioncdn.net/tgrthaber/tgrthaber.m3u8", "https://www.tgrthaber.com/canli-yayin"},
        {"UlkeTV.tr", "https://livetv.radyotvonline.net/kanal7live/ulketv/playlist.m3u8", "https://www.ulketv.com/"},
        {"24TV.tr", "https://kanal24-live.lg.mncdn.com/kanal24_turkmedya/live.m3u8", "https://www.yirmidort.tv/canli-yayin"},
        {"TRTSpor.tr", "https://tv-trtspor1.medya.trt.com.tr/master.m3u8", "https://www.trtspor.com.tr/canli-yayin-izle/trt-spor"},
        {"TRTSpor2.tr", "https://tv-trtspor2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-spor-yildiz"},
        {"TRTBelgesel.tr", "https://tv-trtbelgesel.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-belgesel"},
        {"DMAX.tr", "https://dogus.daioncdn.net/dmax/dmax.m3u8?app=dmax_web&ce=3", "https://www.dmax.com.tr/canli-izle"},
        {"TRTCocuk.tr", "https://tv-trtcocuk.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-cocuk"},
        {"CartoonNetwork.tr", "", "https://www.cartoonnetwork.com.tr/canli-yayin"},
        {"MinikaGO.tr", "", "https://www.minikago.com.tr/webtv/canli-yayin"},
        {"MinikaCocuk.tr", "", "https://www.minikacocuk.com.tr/webtv/canli-yayin"},
        {"TRT2.tr", "https://tv-trt2.medya.trt.com.tr/master.m3u8", "https://www.trtizle.com/canli/tv/trt-2"},
    };
    for (const LegacyV5Seed &seed : kPhase5Seeds) {
        if (ch.tvgId == QLatin1String(seed.tvgId)) {
            const bool streamMatches = (seed.streamUrl[0] != '\0' && ch.streamUrl == QLatin1String(seed.streamUrl));
            const bool pageMatches = (ch.sourcePageUrl == QLatin1String(seed.sourcePageUrl));
            if (streamMatches || pageMatches) {
                return true;
            }
        }
    }
    return false;
}

QVector<ChannelEntry> buildLegalDefaultChannels()
{
    // Curated official open-access broadcast lineup (v6 — 41 channels, live-verified HTTPS endpoints):
    // 1-10 Ulusal, 11-20 Haber, 21-25 Spor, 26-30 Bilim ve Teknoloji,
    // 31-32 Belgesel, 33-35 Çocuk, 36-40 Müzik, 41 Kültür.
    // Every streamUrl, sourcePageUrl, and fallbackUrl passes StreamSecurity::isAllowedMediaUrl().
    struct Seed {
        const char *tvgId;
        const char *name;
        const char *group;
        const char *streamUrl;
        const char *sourcePageUrl;
        const char *fallback1;
        const char *fallback2;
        const char *fallback3;
    };
    static const Seed kSeeds[] = {
        // --- Ulusal Kanallar (1-10) ---
        {
            "TRT1.tr",
            "TRT 1",
            "Ulusal",
            "https://tv-trt1.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-1",
            "https://trt.daioncdn.net/trt-1/master.m3u8?app=clean",
            "",
            "",
        },
        {
            "ATV.tr",
            "ATV",
            "Ulusal",
            "",
            "https://www.atv.com.tr/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fatvhd%2Fatvhd.m3u8",
            "https://www.youtube.com/@atvturkiye/live",
            "",
        },
        {
            "ShowTV.tr",
            "Show TV",
            "Ulusal",
            "https://ciner.daioncdn.net/showtv/showtv.m3u8?ce=3&app=4bc856ef-4c68-4a94-bc87-37dfaaa66558",
            "https://www.showtv.com.tr/canli-yayin",
            "https://www.youtube.com/@showtv/live",
            "",
            "",
        },
        {
            "StarTV.tr",
            "Star TV",
            "Ulusal",
            "https://dogus.daioncdn.net/startv/startv.m3u8?app=startv_web&ce=3",
            "https://www.startv.com.tr/canli-yayin",
            "https://www.youtube.com/@StarTVResmi/live",
            "",
            "",
        },
        {
            "KanalD.tr",
            "Kanal D",
            "Ulusal",
            "https://demiroren.daioncdn.net/kanald/kanald.m3u8?app=kanald_web&ce=3",
            "https://www.kanald.com.tr/canli-yayin",
            "https://kdlive.duhnet.tv/S2/HLS_LIVE/kanalddainp/playlist.m3u8",
            "https://www.youtube.com/@kanald/live",
            "",
        },
        {
            "NOW.tr",
            "NOW",
            "Ulusal",
            "",
            "https://www.nowtv.com.tr/canli-yayin",
            "https://www.youtube.com/@nowtvturkiye/live",
            "",
            "",
        },
        {
            "TV8.tr",
            "TV8",
            "Ulusal",
            "https://tv8.daioncdn.net/tv8/tv8.m3u8?app=7ddc255a-ef47-4e81-ab14-c0e5f2949788&ce=3",
            "https://www.tv8.com.tr/canli-yayin",
            "",
            "",
            "",
        },
        {
            "Kanal7.tr",
            "Kanal 7",
            "Ulusal",
            "https://kanal7-live.daioncdn.net/kanal7/kanal7.m3u8",
            "https://www.kanal7.com/canli-izle",
            "https://www.youtube.com/@Kanal7/live",
            "",
            "",
        },
        {
            "BeyazTV.tr",
            "Beyaz TV",
            "Ulusal",
            "https://beyaztv-live.daioncdn.net/beyaztv/beyaztv.m3u8",
            "https://www.beyaztv.com.tr/canli-yayin/",
            "https://www.youtube.com/@beyaztv/live",
            "",
            "",
        },
        {
            "TV85.tr",
            "TV8.5",
            "Ulusal",
            "https://tv8.daioncdn.net/tv8bucuk/tv8bucuk.m3u8?app=tv8bucuk_web&ce=3",
            "https://www.tv8bucuk.com/tv8-5-canli-yayin",
            "",
            "",
            "",
        },
        {
            "A2.tr",
            "a2 TV",
            "Ulusal",
            "",
            "https://www.atv.com.tr/a2tv/livebroadcast",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fa2tv%2Fa2tv.m3u8",
            "",
            "",
        },
        // --- Haber Kanalları (11-20) ---
        {
            "TRTHaber.tr",
            "TRT Haber",
            "Haber",
            "https://tv-trthaber.medya.trt.com.tr/master.m3u8",
            "https://www.tabii.com/tr/watch/live/trthaber",
            "https://www.youtube.com/@trthaber/live",
            "",
            "",
        },
        {
            "NTV.tr",
            "NTV",
            "Haber",
            "https://dogus.daioncdn.net/ntv/ntv.m3u8?app=ntv_web&ce=3",
            "https://www.ntv.com.tr/canli-yayin/ntv",
            "https://www.youtube.com/@NTV/live",
            "",
            "",
        },
        {
            "CNNTurk.tr",
            "CNN Türk",
            "Haber",
            "",
            "https://www.cnnturk.com/action/media/62d6814670380e2cdc7c124c",
            "https://www.cnnturk.com/canli-yayin",
            "https://www.youtube.com/@cnnturk/live",
            "",
        },
        {
            "Haberturk.tr",
            "Habertürk",
            "Haber",
            "https://ciner.daioncdn.net/haberturktv/haberturktv.m3u8?app=c98ab0b0-50cc-495b-bb37-778e91f5ff5b&ce=3",
            "https://www.haberturk.com/canliyayin",
            "https://www.youtube.com/@HaberturkTV/live",
            "",
            "",
        },
        {
            "HalkTV.tr",
            "Halk TV",
            "Haber",
            "https://halktv-live.daioncdn.net/halktv/halktv.m3u8",
            "https://halktv.com.tr/canli-yayin",
            "https://www.youtube.com/@halktvcomtr/live",
            "",
            "",
        },
        {
            "AHaber.tr",
            "A Haber",
            "Haber",
            "https://trkvz-live.ercdn.net/ahaberhd/ahaberhd.m3u8",
            "https://www.ahaber.com.tr/video/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fahaberhd%2Fahaberhd.m3u8",
            "https://rnttwmjcin.turknet.ercdn.net/lcpmvefbyo/ahaber/ahaber.m3u8",
            "https://www.youtube.com/@Ahaber/live",
        },
        {
            "HaberGlobal.tr",
            "Haber Global",
            "Haber",
            "https://tv.ensonhaber.com/haberglobal/haberglobal.m3u8",
            "https://haberglobal.com/canli-yayin",
            "https://www.youtube.com/@HaberGlobal/live",
            "",
            "",
        },
        {
            "TGRTHaber.tr",
            "TGRT Haber",
            "Haber",
            "https://tgrthaber-live.daioncdn.net/tgrthaber/tgrthaber.m3u8",
            "https://www.tgrthaber.com/canli-yayin",
            "https://canli.tgrthaber.com/tgrt.m3u8",
            "https://www.youtube.com/@tgrthaber/live",
            "",
        },
        {
            "UlkeTV.tr",
            "Ülke TV",
            "Haber",
            "https://livetv.radyotvonline.net/kanal7live/ulketv/playlist.m3u8",
            "https://www.ulketv.com/",
            "https://www.youtube.com/@ulketv/live",
            "",
            "",
        },
        {
            "24TV.tr",
            "Kanal 24",
            "Haber",
            "https://kanal24-live.lg.mncdn.com/kanal24_turkmedya/live.m3u8",
            "https://www.yirmidort.tv/canli-yayin",
            "https://www.youtube.com/channel/UCN7VYCsI4Lx1-J4_BtjoWUA/live",
            "",
            "",
        },
        {
            "TV100.tr",
            "TV100",
            "Haber",
            "",
            "https://www.youtube.com/@tv100/live",
            "https://www.tv100.com/canli-yayin",
            "",
            "",
        },
        // --- Spor (21-25) ---
        {
            "TRTSpor.tr",
            "TRT Spor",
            "Spor",
            "https://tv-trtspor1.medya.trt.com.tr/master.m3u8",
            "https://www.trtspor.com.tr/canli-yayin-izle/trt-spor",
            "https://trt.daioncdn.net/trtspor/master.m3u8?app=web&platform=trtspor",
            "",
            "",
        },
        {
            "TRTSpor2.tr",
            "TRT Spor Yıldız",
            "Spor",
            "https://tv-trtspor2.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-spor-yildiz",
            "https://trt.daioncdn.net/trtspor-yildiz/master.m3u8?app=web&platform=trtspor",
            "",
            "",
        },
        {
            "RedBullTV.int",
            "Red Bull TV",
            "Spor",
            "https://3ea22335.wurl.com/master/f36d25e7e52f1ba8d7e56eb859c636563214f541/UmFrdXRlblRWLWdiX1JlZEJ1bGxUVl9ITFM/playlist.m3u8",
            "https://www.redbull.com/int-en/live",
            "",
            "",
            "",
        },
        {
            "FIFAPlus.int",
            "FIFA+",
            "Spor",
            "https://95cedebd.wurl.com/master/f36d25e7e52f1ba8d7e56eb859c636563214f541/Vml6aW9fRklGQVBsdXNFbmdsaXNoX0hMUw/playlist.m3u8",
            "https://www.plus.fifa.com/",
            "https://a62dad94.wurl.com/master/f36d25e7e52f1ba8d7e56eb859c636563214f541/UmFrdXRlblRWLWV1X0ZJRkFQbHVzRW5nbGlzaF9ITFM/playlist.m3u8",
            "https://d2w9q46ikgrcwx.cloudfront.net/v1/master/3722c60a815c199d9c0ef36c5b73da68a62b09d1/cc-of5cbk3sav3w5/v1/sysdata_s_p_a_fifa_7/samsungheadend_us/latest/main/hls/playlist.m3u8",
            "",
        },
        {
            "GSTV.tr",
            "GS TV",
            "Spor",
            "",
            "https://www.youtube.com/@GSTV1905/live",
            "https://www.youtube.com/@Galatasaray/live",
            "",
            "",
        },
        {
            "FBTV.tr",
            "FB TV",
            "Spor",
            "https://fbtv.fenerbahce.org/fenerbahcetv.stream/playlist.m3u8",
            "https://www.fenerbahce.org/fbtv",
            "https://www.youtube.com/@fbtv/live",
            "",
            "",
        },
        {
            "BJKTV.tr",
            "BJK TV",
            "Spor",
            "",
            "https://www.youtube.com/@Besiktas/live",
            "",
            "",
            "",
        },
        {
            "TayTV.tr",
            "Tay TV",
            "Spor",
            "",
            "https://www.taytv.com/canli-yayin",
            "https://www.youtube.com/@TayTvOfficial/live",
            "",
            "",
        },
        {
            "SifirTV.tr",
            "Sıfır TV",
            "Spor",
            "",
            "https://www.youtube.com/@sifirtv/live",
            "https://www.youtube.com/@sifirtv/streams",
            "https://www.youtube.com/@sifirtv/videos",
            "",
        },
        {
            "BiKanal.tr",
            "Bi Kanal",
            "Ulusal",
            "",
            "https://www.bikanal.com",
            "https://www.youtube.com/@BiKanaltv/live",
            "https://www.youtube.com/@BiKanaltv/streams",
            "",
        },
        // --- Bilim ve Teknoloji ---
        {
            "DWPlanetA.de",
            "DW Planet A",
            "Bilim ve Teknoloji",
            "",
            "https://www.youtube.com/@DWPlanetA/live",
            "https://www.youtube.com/@DWPlanetA/videos",
            "https://dwamdstream102.akamaized.net/hls/live/2015525/dwstream102/index.m3u8",
            "",
        },
        {
            "TeknoSeyir.tr",
            "TeknoSeyir",
            "Bilim ve Teknoloji",
            "",
            "https://www.youtube.com/@teknoseyir/live",
            "https://www.youtube.com/@teknoseyir/streams",
            "https://www.youtube.com/@teknoseyir/videos",
            "",
        },
        {
            "HardwarePlus.tr",
            "Hardware Plus (HWP)",
            "Bilim ve Teknoloji",
            "",
            "https://www.youtube.com/@EnYeniTeknoloji/live",
            "https://www.youtube.com/@EnYeniTeknoloji/videos",
            "",
            "",
        },
        {
            "DonanimHaber.tr",
            "DonanımHaber",
            "Bilim ve Teknoloji",
            "",
            "https://www.youtube.com/@donanimhabertv/live",
            "https://www.youtube.com/@donanimhabertv/videos",
            "",
            "",
        },
        // --- Belgesel (31-32) ---
        {
            "TRTBelgesel.tr",
            "TRT Belgesel",
            "Belgesel",
            "https://tv-trtbelgesel.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-belgesel",
            "",
            "",
            "",
        },
        {
            "DMAX.tr",
            "DMAX",
            "Belgesel",
            "https://dogus.daioncdn.net/dmax/dmax.m3u8?app=dmax_web&ce=3",
            "https://www.dmax.com.tr/canli-izle",
            "",
            "",
            "",
        },
        // --- Çocuk (33-35) ---
        {
            "TRTCocuk.tr",
            "TRT Çocuk",
            "Çocuk",
            "https://tv-trtcocuk.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-cocuk",
            "",
            "",
            "",
        },
        {
            "MinikaGO.tr",
            "MinikaGO",
            "Çocuk",
            "",
            "https://www.minikago.com.tr/webtv/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fminikago%2Fminikago.m3u8",
            "https://rnttwmjcin.turknet.ercdn.net/lcpmvefbyo/minikago/minikago.m3u8",
            "",
        },
        {
            "MinikaCocuk.tr",
            "MinikaÇOCUK",
            "Çocuk",
            "",
            "https://www.minikacocuk.com.tr/webtv/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fminikagococuk%2Fminikagococuk.m3u8",
            "https://rnttwmjcin.turknet.ercdn.net/lcpmvefbyo/minikago_cocuk/minikago_cocuk.m3u8",
            "",
        },
        // --- Müzik (36-40) ---
        {
            "PowerTurkTV.tr",
            "PowerTürk TV",
            "Müzik",
            "https://livetv.powerapp.com.tr/powerturkTV/powerturkhd.smil/playlist.m3u8",
            "https://www.powerapp.com.tr/",
            "https://livetv.powerapp.com.tr/powerturkTV/powerturkhd.smil/master.m3u8",
            "https://live.artidijitalmedya.com/artidijital_powerturktv/powerturktv/playlist.m3u8",
            "",
        },
        {
            "PowerTV.tr",
            "Power TV",
            "Müzik",
            "https://livetv.powerapp.com.tr/powerTV/powerhd.smil/playlist.m3u8",
            "https://www.powerapp.com.tr/",
            "https://livetv.powerapp.com.tr/powerTV/powerhd.smil/master.m3u8",
            "",
            "",
        },
        {
            "KralPopTV.tr",
            "Kral Pop TV",
            "Müzik",
            "https://dogus.daioncdn.net/kralpoptv/kralpoptv.m3u8?app=kralpoptv_web&ce=3",
            "https://www.kralmuzik.com.tr/tv/kral-pop-tv",
            "https://dogus-live.daioncdn.net/kralpoptv/playlist.m3u8",
            "https://dygedge.radyotvonline.net/kralpop/playlist.m3u8",
            "https://www.youtube.com/@KralMuzik/live",
        },
        {
            "Number1TurkTV.tr",
            "Number1 Türk TV",
            "Müzik",
            "https://number1.radyotvonline.net/hls/play/number1_turk_tv.m3u8",
            "https://www.numberone.com.tr/tv/number1-turk-tv",
            "https://b01c02nl.mediatriple.net/videoonlylive/mtkgeuihrlfwlive/broadcast_5c9e187770143.smil/playlist.m3u8",
            "",
            "",
        },
        {
            "Number1TV.tr",
            "Number1 TV",
            "Müzik",
            "https://b01c02nl.mediatriple.net/videoonlylive/mtkgeuihrlfwlive/broadcast_5c9e17cd59e8b.smil/playlist.m3u8",
            "https://www.numberone.com.tr/tv/number1-tv",
            "",
            "",
            "",
        },
        // --- Kültür (45) ---
        {
            "TRT2.tr",
            "TRT 2",
            "Kültür",
            "https://tv-trt2.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-2",
            "",
            "",
            "",
        },
        // --- Yayın Gruplarındaki Diğer TV Kanalları (46-60) ---
        {
            "TRTMuzik.tr",
            "TRT Müzik",
            "Müzik",
            "https://tv-trtmuzik.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-muzik",
            "",
            "",
            "",
        },
        {
            "TRTTurk.tr",
            "TRT Türk",
            "Ulusal",
            "https://tv-trtturk.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-turk",
            "",
            "",
            "",
        },
        {
            "TRTAvaz.tr",
            "TRT Avaz",
            "Kültür",
            "https://tv-trtavaz.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-avaz",
            "",
            "",
            "",
        },
        {
            "TRTWorld.tr",
            "TRT World",
            "Haber",
            "https://tv-trtworld.medya.trt.com.tr/master.m3u8",
            "https://www.trtworld.com/live",
            "",
            "",
            "",
        },
        {
            "TRTEBA.tr",
            "TRT EBA",
            "Kültür",
            "https://tv-e-okul01.medya.trt.com.tr/master.m3u8",
            "https://www.trtizle.com/canli/tv/trt-eba-ilkokul",
            "",
            "",
            "",
        },
        {
            "ASpor.tr",
            "A Spor",
            "Spor",
            "https://trkvz-live.ercdn.net/asporhd/asporhd.m3u8",
            "https://www.aspor.com.tr/webtv/canli-yayin",
            "",
            "",
            "",
        },
        {
            "APara.tr",
            "A Para",
            "Haber",
            "",
            "https://www.apara.com.tr/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Faparahd%2Faparahd.m3u8",
            "",
            "",
        },
        {
            "ANews.tr",
            "A News",
            "Haber",
            "",
            "https://www.anews.com.tr/webtv/live-broadcast",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fanewshd%2Fanewshd.m3u8",
            "",
            "",
        },
        {
            "TLC.tr",
            "TLC",
            "Belgesel",
            "https://dogus.daioncdn.net/tlc/tlc.m3u8?app=tlc_web&ce=3",
            "https://www.tlctv.com.tr/canli-izle",
            "",
            "",
            "",
        },
        {
            "EuroStar.tr",
            "Euro Star",
            "Ulusal",
            "",
            "https://www.eurostartv.com.tr/canli-izle",
            "",
            "",
            "",
        },
        {
            "Teve2.tr",
            "Teve2",
            "Ulusal",
            "https://live.duhnet.tv/S2/HLS_LIVE/teve2np/playlist.m3u8",
            "https://www.teve2.com.tr/canli-yayin",
            "",
            "",
            "",
        },
        {
            "DreamTurk.tr",
            "Dream Türk",
            "Müzik",
            "https://live.duhnet.tv/S2/HLS_LIVE/dreamturknp/playlist.m3u8",
            "https://www.dreamturk.com.tr/canli-yayin",
            "",
            "",
            "",
        },
        {
            "BloombergHT.tr",
            "Bloomberg HT",
            "Haber",
            "https://tv.ensonhaber.com/bloomberght/bloomberght.m3u8",
            "https://www.bloomberght.com/tv",
            "",
            "",
            "",
        },
        {
            "360TV.tr",
            "360 TV",
            "Ulusal",
            "https://360tv-live.lg.mncdn.com/tv360_turkmedya/live.m3u8",
            "https://www.tv360.com.tr/canli-yayin",
            "",
            "",
            "",
        },
        {
            "TGRTBelgesel.tr",
            "TGRT Belgesel",
            "Belgesel",
            "",
            "https://www.tgrtbelgesel.com.tr/canli-yayin",
            "",
            "",
            "",
        },
        {
            "EuroD.tr",
            "Euro D",
            "Ulusal",
            "https://live.duhnet.tv/S2/HLS_LIVE/eurodnp/playlist.m3u8",
            "https://www.eurod.tv/",
            "",
            "",
            "",
        },
        {
            "HTSpor.tr",
            "HT Spor",
            "Spor",
            "https://ciner.daioncdn.net/ht-spor/ht-spor.m3u8?app=web",
            "https://www.htspor.com/canli-yayin",
            "",
            "",
            "",
        },
        {
            "ShowTurk.tr",
            "Show Türk",
            "Ulusal",
            "https://ciner.daioncdn.net/showturk/showturk.m3u8?app=web",
            "https://www.showturk.com.tr/canli-yayin/showturk",
            "",
            "",
            "",
        },
        {
            "ShowMax.tr",
            "Show Max",
            "Ulusal",
            "https://rmtftbjlne.turknet.ercdn.net/bpeytmnqyp/showmax/showmax.m3u8",
            "https://www.showmax.com.tr/canliyayin",
            "",
            "",
            "",
        },
        {
            "ATVAvrupa.tr",
            "ATV Avrupa",
            "Ulusal",
            "",
            "https://www.atvavrupa.tv/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fatvavrupa%2Fatvavrupa.m3u8",
            "",
            "",
        },
        {
            "VAVTV.tr",
            "VAV TV",
            "Kültür",
            "",
            "https://www.vavtv.com.tr/canli-yayin",
            "https://securevideotoken.tmgrup.com.tr/webtv/secure?url=https%3A%2F%2Ftrkvz-live.ercdn.net%2Fvavtv%2Fvavtv.m3u8",
            "",
            "",
        },
        {
            "TV4.tr",
            "TV4",
            "Ulusal",
            "https://tv4-live.lg.mncdn.com/tv4_turkmedya/live.m3u8",
            "https://www.tv4.com.tr/canli-yayin",
            "",
            "",
            "",
        },
        // --- Radyo Kanalları (61-86, canlı doğrulanmış HTTPS uçları) ---
        {
            "JoyTurk.tr",
            "Joy Türk",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOY_TURK128AAC.aac",
            "https://karnaval.com/radyolar/joyturk",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOY_TURKAAC.aac",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOY_TURK.mp3",
            "",
        },
        {
            "SuperFM.tr",
            "Süper FM",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/SUPER_FM128AAC.aac",
            "https://karnaval.com/radyolar/superfm",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/SUPER_FMAAC.aac",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/SUPER_FM.mp3",
            "",
        },
        {
            "PopTR.tr",
            "Pop TR",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/POP_TR128AAC.aac",
            "https://karnaval.com/radyolar/poptr",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/POP_TRAAC.aac",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/POP_TR.mp3",
            "",
        },
        {
            "MydonoseTurk.tr",
            "Mydonose Türk",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/MYDONOSE_TURK128AAC.aac",
            "https://karnaval.com/radyolar/mydonoseturk",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/MYDONOSE_TURKAAC.aac",
            "",
            "",
        },
        {
            "RadioMydonose.tr",
            "Radio Mydonose",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/RADIO_MYDONOSE128AAC.aac",
            "https://karnaval.com/radyolar/radiomydonose",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/RADIO_MYDONOSEAAC.aac",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/RADIO_MYDONOSE.mp3",
            "",
        },
        {
            "DanceHits.tr",
            "Dance Hits",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/SC019_SO1AAC.aac",
            "https://karnaval.com/radyolar/dancehits",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/SC019_SO1.mp3",
            "",
            "",
        },
        {
            "AlemFM.tr",
            "Alem FM",
            "Radyo",
            "https://turkmedya.radyotvonline.net/alemfmaac",
            "https://www.alemfm.com/canli-dinle",
            "",
            "",
            "",
        },
        {
            "RadyoViva.tr",
            "Radyo Viva",
            "Radyo",
            "https://moondigitaledge2.radyotvonline.net/radyoviva/playlist.m3u8",
            "https://www.radyoviva.com.tr/",
            "https://moondigitalmaster.radyotvonline.net/radyoviva/playlist.m3u8",
            "",
            "",
        },
        {
            "PalStation.tr",
            "Pal Station",
            "Radyo",
            "https://moondigitaledge.radyotvonline.net/palstation/playlist.m3u8",
            "https://www.palstation106.com/",
            "",
            "",
            "",
        },
        {
            "PalFM.tr",
            "Pal FM",
            "Radyo",
            "https://moondigitaledge.radyotvonline.net/palfm/playlist.m3u8",
            "https://www.palfm.com.tr/",
            "",
            "",
            "",
        },
        {
            "PalNostalji.tr",
            "Pal Nostalji",
            "Radyo",
            "https://moondigitaledge.radyotvonline.net/palnostalji/playlist.m3u8",
            "https://www.palnostalji.com.tr/",
            "",
            "",
            "",
        },
        // --- Yayın Gruplarındaki Diğer Radyo Kanalları (Karnaval, Pal, TürkMedya, TRT, Doğuş) ---
        {
            "MetroFM.tr",
            "Metro FM",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/METRO_FM128AAC.aac",
            "https://karnaval.com/radyolar/metrofm",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/METRO_FMAAC.aac",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/METRO_FM.mp3",
            "",
        },
        {
            "VirginRadioTR.tr",
            "Virgin Radio Türkiye",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/VIRGIN_RADIO128AAC.aac",
            "https://karnaval.com/radyolar/virginradio",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/VIRGIN_RADIOAAC.aac",
            "",
            "",
        },
        {
            "JoyFM.tr",
            "Joy FM",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOY_FM128AAC.aac",
            "https://karnaval.com/radyolar/joyfm",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOY_FMAAC.aac",
            "",
            "",
        },
        {
            "JoyTurkAkustik.tr",
            "Joy Türk Akustik",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOYTURK_AKUSTIKAAC.aac",
            "https://karnaval.com/radyolar/joyturkakustik",
            "",
            "",
            "",
        },
        {
            "JoyTurkRock.tr",
            "Joy Türk Rock",
            "Radyo",
            "https://playerservices.streamtheworld.com/api/livestream-redirect/JOYTURK_ROCKAAC.aac",
            "https://karnaval.com/radyolar/joyturkrock",
            "",
            "",
            "",
        },
        {
            "PalDoga.tr",
            "Pal Doğa",
            "Radyo",
            "https://moondigitaledge.radyotvonline.net/paldoga/playlist.m3u8",
            "https://www.paldoga.com/",
            "",
            "",
            "",
        },
        {
            "PalSlow.tr",
            "Pal Slow",
            "Radyo",
            "https://moondigitaledge2.radyotvonline.net/palslow/playlist.m3u8",
            "https://www.palslow.com/",
            "https://moondigitalmaster.radyotvonline.net/palslow/playlist.m3u8",
            "",
            "",
        },
        {
            "LigRadyo.tr",
            "Lig Radyo",
            "Radyo",
            "https://ligradyo.radyotvonline.net/ligradyo",
            "https://www.ligradyo.com.tr/canli-dinle",
            "",
            "",
            "",
        },
        {
            "TRTFM.tr",
            "TRT FM",
            "Radyo",
            "https://rd-trtfm.medya.trt.com.tr/master.m3u8",
            "https://radyo.trt.net.tr/kanallar/trt-fm",
            "",
            "",
            "",
        },
        {
            "TRTRadyo1.tr",
            "TRT Radyo 1",
            "Radyo",
            "https://rd-trtradyo1.medya.trt.com.tr/master.m3u8",
            "https://radyo.trt.net.tr/kanallar/radyo-1",
            "",
            "",
            "",
        },
        {
            "TRTRadyo3.tr",
            "TRT Radyo 3",
            "Radyo",
            "https://rd-trtradyo3.medya.trt.com.tr/master.m3u8",
            "https://radyo.trt.net.tr/kanallar/radyo-3",
            "",
            "",
            "",
        },
        {
            "TRTNagme.tr",
            "TRT Nağme",
            "Radyo",
            "https://rd-trtnagme.medya.trt.com.tr/master.m3u8",
            "https://radyo.trt.net.tr/kanallar/trt-nagme",
            "",
            "",
            "",
        },
        {
            "TRTTurku.tr",
            "TRT Türkü",
            "Radyo",
            "https://rd-trtturku.medya.trt.com.tr/master.m3u8",
            "https://radyo.trt.net.tr/kanallar/trt-turku",
            "",
            "",
            "",
        },
        {
            "KralFM.tr",
            "Kral FM",
            "Radyo",
            "https://ssldyg.radyotvonline.com/smil/smil:kralfm.smil/playlist.m3u8",
            "https://www.kralmuzik.com.tr/radyo/kral-fm",
            "",
            "",
            "",
        },
        {
            "KralPopRadyo.tr",
            "Kral Pop Radyo",
            "Radyo",
            "https://ssldyg.radyotvonline.com/smil/smil:kralpop.smil/playlist.m3u8",
            "https://www.kralmuzik.com.tr/radyo/kral-pop",
            "",
            "",
            "",
        },
        {
            "NTVRadyo.tr",
            "NTV Radyo",
            "Radyo",
            "https://ssldyg.radyotvonline.com/smil/smil:ntvradyo.smil/playlist.m3u8",
            "https://www.ntvradyo.com.tr/",
            "https://dygedge.radyotvonline.net/ntvradyo/playlist.m3u8",
            "",
            "",
        },
        {
            "RadyoEksen.tr",
            "Radyo Eksen",
            "Radyo",
            "https://ssldyg.radyotvonline.com/pozitif/smil:eksen.smil/playlist.m3u8",
            "https://radioeksen.com/",
            "https://ssldyg.radyotvonline.com/smil/smil:eksen.smil/playlist.m3u8",
            "",
            "",
        },
        {
            "RadyoVoyage.tr",
            "Radyo Voyage",
            "Radyo",
            "https://ssldyg.radyotvonline.com/pozitif/smil:voyage.smil/playlist.m3u8",
            "https://www.radyovoyage.com/",
            "https://ssldyg.radyotvonline.com/smil/smil:voyage.smil/playlist.m3u8",
            "",
            "",
        },
        {
            "RadyoD.tr",
            "Radyo D",
            "Radyo",
            "https://moondigitaledge2.radyotvonline.net/radyod/playlist.m3u8",
            "https://www.radyod.com/",
            "https://radyo.duhnet.tv/radyod",
            "",
            "",
        },
        {
            "CNNTurkRadyo.tr",
            "CNN Türk Radyo",
            "Radyo",
            "https://moondigitaledge2.radyotvonline.net/cnnturk/playlist.m3u8",
            "https://www.cnnturk.com/radyo",
            "https://moondigitaledge2.radyotvonline.net/cnnturkradyo/playlist.m3u8",
            "",
            "",
        },
        {
            "HaberturkRadyo.tr",
            "Habertürk Radyo",
            "Radyo",
            "https://haberturkradyo.radyotvonline.net/haberturkradyoaac",
            "https://www.haberturkradyo.com.tr/",
            "https://haberturkradyo.radyotvonline.net/haberturkradyo",
            "",
            "",
        },
        {
            "BloombergHTRadyo.tr",
            "Bloomberg HT Radyo",
            "Radyo",
            "https://ciner-live.ercdn.net/bloombergradyo/bloombergradyo.m3u8",
            "https://www.bloomberght.com/tv",
            "https://ciner-live.ercdn.net/bloombergradyo/bloombergradyo_1.m3u8",
            "",
            "",
        },
        {
            "RadyoTurkuvaz.tr",
            "Radyo Turkuvaz",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/radyoturkuvaz/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "AHaberRadyo.tr",
            "A Haber Radyo",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/ahaberradyo/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "ASporRadyo.tr",
            "A Spor Radyo",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/asporradyo/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "AParaRadyo.tr",
            "A Para Radyo",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/apararadyo/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "ANewsRadio.tr",
            "A News Radio",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/anewsradyo/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "VAVRadyo.tr",
            "VAV Radyo",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/radyovav/playlist.m3u8",
            "https://www.vavtv.com.tr/",
            "",
            "",
            "",
        },
        {
            "TurkuvazRomantik.tr",
            "Turkuvaz Romantik",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/turkuvazromantik/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "TurkuvazNostalji.tr",
            "Turkuvaz Nostalji",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/turkuvaznostalji/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "TurkuvazEfsane.tr",
            "Turkuvaz Efsane",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/turkuvazefsane/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "TurkuvazAnadolu.tr",
            "Turkuvaz Anadolu",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/turkuvazanadolu/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "TurkuvazMusiki.tr",
            "Turkuvaz Musiki",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/turkuvazmusiki/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "RadyoEnerji.tr",
            "Radyo Enerji",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/radyoenergy/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "RadyoSoft.tr",
            "Radyo Soft",
            "Radyo",
            "https://trkvz-radyolar.ercdn.net/radyosoft/playlist.m3u8",
            "https://www.turkuvazradyolar.com/",
            "",
            "",
            "",
        },
        {
            "24Radyo.tr",
            "24 Radyo",
            "Radyo",
            "https://radyo24.radyotvonline.net/radyo24",
            "https://www.24radyo.com/",
            "",
            "",
            "",
        },
    };

    QVector<ChannelEntry> out;
    out.reserve(static_cast<qsizetype>(std::size(kSeeds)));
    int num = 1;
    for (const Seed &seed : kSeeds) {
        const QString rawStream = QString::fromUtf8(seed.streamUrl).trimmed();
        const QString rawPage = QString::fromUtf8(seed.sourcePageUrl).trimmed();
        const QString validStream = StreamSecurity::isAllowedMediaUrl(rawStream) ? rawStream : QString();
        const QString validPage = StreamSecurity::isAllowedMediaUrl(rawPage) ? rawPage : QString();
        if (validStream.isEmpty() && validPage.isEmpty()) {
            continue;
        }
        ChannelEntry ch;
        ch.number = num++;
        ch.tvgId = QString::fromUtf8(seed.tvgId);
        ch.name = QString::fromUtf8(seed.name);
        ch.group = QString::fromUtf8(seed.group);
        ch.mediaType = (ch.group == QStringLiteral("Radyo")) ? QStringLiteral("radio") : QStringLiteral("tv");
        ch.streamUrl = validStream;
        ch.sourcePageUrl = validPage;
        for (const char *fbRaw : {seed.fallback1, seed.fallback2, seed.fallback3}) {
            const QString fb = QString::fromUtf8(fbRaw).trimmed();
            if (!fb.isEmpty() && StreamSecurity::isAllowedMediaUrl(fb) && !ch.fallbackUrls.contains(fb)) {
                ch.fallbackUrls.append(fb);
            }
        }
        ch.id = makeStableChannelId(ch.tvgId, ch.name,
                                    ch.streamUrl.isEmpty() ? ch.sourcePageUrl : ch.streamUrl);
        out.append(ch);
    }
    return out;
}

bool isBuiltInDefaultChannel(const ChannelEntry &ch, const QVector<ChannelEntry> &defaults)
{
    for (const ChannelEntry &def : defaults) {
        if (ch.id == def.id) {
            return true;
        }
        if (!ch.tvgId.isEmpty() && ch.tvgId == def.tvgId) {
            const bool streamMatch = !def.streamUrl.isEmpty() && ch.streamUrl == def.streamUrl;
            const bool pageMatch = !def.sourcePageUrl.isEmpty() && ch.sourcePageUrl == def.sourcePageUrl;
            if (streamMatch || pageMatch) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

ChannelManager::ChannelManager(const QString &configDirOverride, QObject *parent)
    : QAbstractListModel(parent)
{
    if (!configDirOverride.isEmpty()) {
        m_configDir = configDirOverride;
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        m_configDir = base + QStringLiteral("/zethropol/tv");
    }

    QSettings themeSettings(QStringLiteral("Zethropol"), QStringLiteral("TV"));
    m_themeIndex = qBound(0, themeSettings.value(QStringLiteral("themeIndex"), 0).toInt(), 2);

    loadPersistedState();
    if (!m_hasPersistedState && m_allChannels.isEmpty()) {
        loadDefaultChannels();
    } else {
        rebuildCategories();
        rebuildFilter();
    }
}

void ChannelManager::setThemeIndex(int idx)
{
    const int clamped = qBound(0, idx, 2);
    if (m_themeIndex == clamped) {
        return;
    }
    m_themeIndex = clamped;
    QSettings themeSettings(QStringLiteral("Zethropol"), QStringLiteral("TV"));
    themeSettings.setValue(QStringLiteral("themeIndex"), m_themeIndex);
    emit themeIndexChanged();
}

ChannelManager::~ChannelManager()
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
    }
}

int ChannelManager::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_filteredIndices.size();
}

QVariant ChannelManager::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredIndices.size()) {
        return {};
    }
    const ChannelEntry &ch = m_allChannels[m_filteredIndices[index.row()]];
    switch (role) {
    case ChannelIdRole:
        return ch.id;
    case NumberRole:
        return ch.number;
    case NameRole:
        return ch.name;
    case GroupRole:
        return ch.group;
    case MediaTypeRole:
        return ch.mediaType;
    case IsRadioRole:
        return ch.mediaType == QStringLiteral("radio");
    case LogoUrlRole:
        return ch.logoUrl;
    case StreamUrlRole:
        return ch.streamUrl;
    case SourcePageUrlRole:
        return ch.sourcePageUrl;
    case FallbackUrlsRole:
        return ch.fallbackUrls;
    case TvgIdRole:
        return ch.tvgId;
    case FavoriteRole:
        return ch.favorite;
    case ActiveRole:
        return ch.id == m_currentChannelId;
    default:
        return {};
    }
}

QHash<int, QByteArray> ChannelManager::roleNames() const
{
    return {
        {ChannelIdRole, "channelId"},
        {NumberRole, "channelNumber"},
        {NameRole, "channelName"},
        {GroupRole, "channelGroup"},
        {MediaTypeRole, "mediaType"},
        {IsRadioRole, "isRadio"},
        {LogoUrlRole, "logoUrl"},
        {StreamUrlRole, "streamUrl"},
        {SourcePageUrlRole, "sourcePageUrl"},
        {FallbackUrlsRole, "fallbackUrls"},
        {TvgIdRole, "tvgId"},
        {FavoriteRole, "favorite"},
        {ActiveRole, "active"},
    };
}

M3uParseResult ChannelManager::parseM3uContent(const QByteArray &rawBytes)
{
    M3uParseResult result;
    if (rawBytes.isEmpty()) {
        result.errorMessage = QStringLiteral("M3U içeriği boş.");
        return result;
    }
    if (rawBytes.size() > StreamSecurity::kMaxM3uBytes) {
        result.errorMessage = QStringLiteral("M3U içeriği 4 MiB güvenlik sınırını aşıyor.");
        return result;
    }

    const QString text = QString::fromUtf8(rawBytes);
    const QStringList lines = text.split(QLatin1Char('\n'));

    bool pendingMeta = false;
    QString pendingName;
    QString pendingGroup;
    QString pendingLogo;
    QString pendingTvgId;
    QString pendingRadioAttr;
    QSet<QString> seenUrls;

    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        if (line.startsWith(QStringLiteral("#EXTM3U"), Qt::CaseInsensitive)) {
            continue;
        }
        if (line.startsWith(QStringLiteral("#EXTINF:"), Qt::CaseInsensitive)) {
            pendingMeta = true;
            const int commaPos = line.indexOf(QLatin1Char(','));
            const QString header = (commaPos >= 0) ? line.left(commaPos) : line;
            const QString titleAfterComma = (commaPos >= 0) ? line.mid(commaPos + 1) : QString();

            const QString tvgName = extractM3uAttribute(header, QStringLiteral("tvg-name"));
            pendingName = StreamSecurity::sanitizeDisplayText(
                titleAfterComma.trimmed().isEmpty() ? tvgName : titleAfterComma, 120);
            pendingGroup = StreamSecurity::sanitizeDisplayText(
                extractM3uAttribute(header, QStringLiteral("group-title")), 64);
            if (pendingGroup.isEmpty()) {
                pendingGroup = QStringLiteral("Genel");
            }
            const QString rawLogo = extractM3uAttribute(header, QStringLiteral("tvg-logo")).trimmed();
            pendingLogo = StreamSecurity::isAllowedLogoUrl(rawLogo) ? rawLogo : QString();
            pendingTvgId = StreamSecurity::sanitizeDisplayText(
                extractM3uAttribute(header, QStringLiteral("tvg-id")), 128);
            pendingRadioAttr = extractM3uAttribute(header, QStringLiteral("radio")).trimmed().toLower();
            continue;
        }
        if (line.startsWith(QLatin1Char('#'))) {
            // Ignore unknown/untrusted M3U directives (including #EXTVLCOPT / #KODIPROP injection).
            continue;
        }

        // Media or resolver URL line — strictly enforce http/https allowlist (optional resolve://).
        bool wasResolveScheme = false;
        const QString validatedUrl = StreamSecurity::unwrapResolverUrl(line, &wasResolveScheme);
        if (validatedUrl.isEmpty()) {
            ++result.rejectedCount;
            pendingMeta = false;
            pendingName.clear();
            pendingGroup.clear();
            pendingLogo.clear();
            pendingTvgId.clear();
            pendingRadioAttr.clear();
            continue;
        }

        const QString dedupKey = (wasResolveScheme ? QStringLiteral("resolve://") : QString()) + validatedUrl;
        if (seenUrls.contains(dedupKey)) {
            pendingMeta = false;
            continue;
        }
        if (result.channels.size() >= StreamSecurity::kMaxChannels) {
            break;
        }
        seenUrls.insert(dedupKey);

        ChannelEntry ch;
        ch.number = result.channels.size() + 1;
        if (wasResolveScheme) {
            ch.sourcePageUrl = validatedUrl;
        } else {
            ch.streamUrl = validatedUrl;
        }
        if (pendingMeta && !pendingName.isEmpty()) {
            ch.name = pendingName;
            ch.group = pendingGroup.isEmpty() ? QStringLiteral("Genel") : pendingGroup;
            ch.logoUrl = pendingLogo;
            ch.tvgId = pendingTvgId;
        } else {
            const QUrl u(validatedUrl);
            ch.name = StreamSecurity::sanitizeDisplayText(
                u.fileName().isEmpty() ? u.host() : u.fileName(), 120);
            ch.group = QStringLiteral("Genel");
        }
        const QString explicitType = (pendingRadioAttr == QStringLiteral("true") || pendingRadioAttr == QStringLiteral("1"))
            ? QStringLiteral("radio")
            : QString();
        ch.mediaType = inferMediaType(explicitType, ch.group, ch.streamUrl);
        ch.id = makeStableChannelId(ch.tvgId, ch.name, ch.streamUrl.isEmpty() ? ch.sourcePageUrl : ch.streamUrl);
        result.channels.append(ch);

        pendingMeta = false;
        pendingName.clear();
        pendingGroup.clear();
        pendingLogo.clear();
        pendingTvgId.clear();
        pendingRadioAttr.clear();
    }

    return result;
}

void ChannelManager::setSearchQuery(const QString &query)
{
    const QString cleaned = StreamSecurity::sanitizeDisplayText(query, 80);
    if (m_searchQuery == cleaned) {
        return;
    }
    m_searchQuery = cleaned;
    emit searchQueryChanged();
    rebuildFilter();
}

void ChannelManager::setSelectedCategory(const QString &category)
{
    const QString next = category.trimmed().isEmpty() ? QStringLiteral("Tümü") : category.trimmed();
    if (m_selectedCategory == next) {
        return;
    }
    m_selectedCategory = next;
    emit selectedCategoryChanged();
    rebuildFilter();
}

void ChannelManager::setSelectedMediaType(const QString &mediaType)
{
    const QString raw = mediaType.trimmed().toLower();
    QString next = QStringLiteral("all");
    if (raw == QStringLiteral("tv")) {
        next = QStringLiteral("tv");
    } else if (raw == QStringLiteral("radio")) {
        next = QStringLiteral("radio");
    }
    if (m_selectedMediaType == next) {
        return;
    }
    m_selectedMediaType = next;
    emit selectedMediaTypeChanged();
    rebuildCategories();
    rebuildFilter();
}

int ChannelManager::tvChannelCount() const
{
    int count = 0;
    for (const ChannelEntry &ch : m_allChannels) {
        if (ch.mediaType != QStringLiteral("radio")) {
            ++count;
        }
    }
    return count;
}

int ChannelManager::radioChannelCount() const
{
    int count = 0;
    for (const ChannelEntry &ch : m_allChannels) {
        if (ch.mediaType == QStringLiteral("radio")) {
            ++count;
        }
    }
    return count;
}

int ChannelManager::findAllIndexById(const QString &id) const
{
    if (id.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < m_allChannels.size(); ++i) {
        if (m_allChannels[i].id == id) {
            return i;
        }
    }
    return -1;
}

QString ChannelManager::currentChannelId() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].id : QString();
}

int ChannelManager::currentChannelNumber() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].number : 0;
}

QString ChannelManager::currentChannelName() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].name : QString();
}

QString ChannelManager::currentChannelGroup() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].group : QString();
}

QString ChannelManager::currentChannelMediaType() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].mediaType : QStringLiteral("tv");
}

bool ChannelManager::currentChannelIsRadio() const
{
    return currentChannelMediaType() == QStringLiteral("radio");
}

QString ChannelManager::currentChannelStreamUrl() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].streamUrl : QString();
}

QString ChannelManager::currentChannelSourcePageUrl() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].sourcePageUrl : QString();
}

QStringList ChannelManager::currentChannelFallbackUrls() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].fallbackUrls : QStringList();
}

QString ChannelManager::currentChannelLogoUrl() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].logoUrl : QString();
}

QString ChannelManager::currentChannelTvgId() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].tvgId : QString();
}

bool ChannelManager::currentChannelFavorite() const
{
    const int idx = findAllIndexById(m_currentChannelId);
    return (idx >= 0) ? m_allChannels[idx].favorite : false;
}

bool ChannelManager::selectChannel(int filteredIndex)
{
    if (filteredIndex < 0 || filteredIndex >= m_filteredIndices.size()) {
        return false;
    }
    const ChannelEntry &ch = m_allChannels[m_filteredIndices[filteredIndex]];
    return selectChannelById(ch.id);
}

bool ChannelManager::selectChannelById(const QString &channelId)
{
    const int allIdx = findAllIndexById(channelId);
    if (allIdx < 0) {
        return false;
    }
    const ChannelEntry &ch = m_allChannels[allIdx];
    const QString previousId = m_currentChannelId;
    m_currentChannelId = ch.id;

    if (!m_filteredIndices.isEmpty()) {
        emit dataChanged(index(0, 0), index(m_filteredIndices.size() - 1, 0), {ActiveRole});
    }
    if (previousId != m_currentChannelId) {
        emit currentChannelChanged();
        savePersistedState();
    }
    emit channelSelected(ch.streamUrl, ch.name, ch.tvgId);
    return true;
}

bool ChannelManager::nextChannel()
{
    if (m_filteredIndices.isEmpty()) {
        return false;
    }
    int curFiltered = -1;
    for (int i = 0; i < m_filteredIndices.size(); ++i) {
        if (m_allChannels[m_filteredIndices[i]].id == m_currentChannelId) {
            curFiltered = i;
            break;
        }
    }
    const int nextIdx = (curFiltered + 1) % m_filteredIndices.size();
    return selectChannel(nextIdx);
}

bool ChannelManager::previousChannel()
{
    if (m_filteredIndices.isEmpty()) {
        return false;
    }
    int curFiltered = 0;
    for (int i = 0; i < m_filteredIndices.size(); ++i) {
        if (m_allChannels[m_filteredIndices[i]].id == m_currentChannelId) {
            curFiltered = i;
            break;
        }
    }
    const int prevIdx = (curFiltered - 1 + m_filteredIndices.size()) % m_filteredIndices.size();
    return selectChannel(prevIdx);
}

bool ChannelManager::nextRadioChannel()
{
    QVector<int> radioIndices;
    for (int i = 0; i < m_allChannels.size(); ++i) {
        if (m_allChannels[i].mediaType == QStringLiteral("radio")) {
            radioIndices.append(i);
        }
    }
    if (radioIndices.isEmpty()) {
        return false;
    }
    int curPos = -1;
    for (int i = 0; i < radioIndices.size(); ++i) {
        if (m_allChannels[radioIndices[i]].id == m_currentChannelId) {
            curPos = i;
            break;
        }
    }
    const int nextPos = (curPos + 1) % radioIndices.size();
    return selectChannelById(m_allChannels[radioIndices[nextPos]].id);
}

bool ChannelManager::previousRadioChannel()
{
    QVector<int> radioIndices;
    for (int i = 0; i < m_allChannels.size(); ++i) {
        if (m_allChannels[i].mediaType == QStringLiteral("radio")) {
            radioIndices.append(i);
        }
    }
    if (radioIndices.isEmpty()) {
        return false;
    }
    int curPos = 0;
    for (int i = 0; i < radioIndices.size(); ++i) {
        if (m_allChannels[radioIndices[i]].id == m_currentChannelId) {
            curPos = i;
            break;
        }
    }
    const int prevPos = (curPos - 1 + radioIndices.size()) % radioIndices.size();
    return selectChannelById(m_allChannels[radioIndices[prevPos]].id);
}

void ChannelManager::renumberChannels()
{
    for (int i = 0; i < m_allChannels.size(); ++i) {
        m_allChannels[i].number = i + 1;
    }
}

bool ChannelManager::removeChannel(const QString &channelId)
{
    const int allIdx = findAllIndexById(channelId);
    if (allIdx < 0) {
        return false;
    }

    const ChannelEntry removed = m_allChannels.takeAt(allIdx);
    m_favoriteIds.remove(removed.id);

    const QVector<ChannelEntry> defaults = buildLegalDefaultChannels();
    bool hiddenChanged = false;
    if (isBuiltInDefaultChannel(removed, defaults)) {
        if (!m_hiddenDefaultIds.contains(removed.id)) {
            m_hiddenDefaultIds.insert(removed.id);
            hiddenChanged = true;
        }
    }

    const bool wasCurrent = (removed.id == m_currentChannelId);
    if (wasCurrent) {
        m_currentChannelId.clear();
    }

    renumberChannels();
    m_hasPersistedState = true;

    emit totalChannelCountChanged();
    if (hiddenChanged) {
        emit hiddenChannelCountChanged();
    }
    rebuildCategories();
    rebuildFilter();
    if (wasCurrent) {
        emit currentChannelChanged();
    }
    savePersistedState();

    setStatusMessage(QStringLiteral("Kanal listeden çıkarıldı: %1").arg(removed.name));
    return true;
}

void ChannelManager::restoreHiddenChannels()
{
    if (m_hiddenDefaultIds.isEmpty()) {
        return;
    }
    const QVector<ChannelEntry> defaults = buildLegalDefaultChannels();
    QSet<QString> existingIds;
    for (const ChannelEntry &ch : m_allChannels) {
        existingIds.insert(ch.id);
    }

    int restored = 0;
    for (ChannelEntry def : defaults) {
        if (m_hiddenDefaultIds.contains(def.id) && !existingIds.contains(def.id)) {
            def.favorite = m_favoriteIds.contains(def.id);
            m_allChannels.append(def);
            existingIds.insert(def.id);
            ++restored;
        }
    }
    m_hiddenDefaultIds.clear();
    renumberChannels();

    emit hiddenChannelCountChanged();
    emit totalChannelCountChanged();
    rebuildCategories();
    rebuildFilter();
    savePersistedState();

    setStatusMessage(QStringLiteral("Gizlenen %1 varsayılan kanal geri yüklendi.").arg(restored));
}

void ChannelManager::toggleFavorite(const QString &channelId)
{
    const int allIdx = findAllIndexById(channelId);
    if (allIdx < 0) {
        return;
    }
    const bool nextFav = !m_allChannels[allIdx].favorite;
    m_allChannels[allIdx].favorite = nextFav;
    if (nextFav) {
        m_favoriteIds.insert(channelId);
    } else {
        m_favoriteIds.remove(channelId);
    }
    savePersistedState();

    if (channelId == m_currentChannelId) {
        emit currentChannelChanged();
    }
    if (m_selectedCategory == QStringLiteral("Favoriler")) {
        rebuildFilter();
    } else {
        for (int row = 0; row < m_filteredIndices.size(); ++row) {
            if (m_filteredIndices[row] == allIdx) {
                emit dataChanged(index(row, 0), index(row, 0), {FavoriteRole});
                break;
            }
        }
    }
}

bool ChannelManager::importM3uFromFile(const QString &pathOrFileUrl, bool replaceExisting)
{
    QString err;
    const QString safePath = StreamSecurity::resolveSafeLocalImportPath(
        pathOrFileUrl, StreamSecurity::kMaxM3uBytes, &err);
    if (safePath.isEmpty()) {
        setStatusMessage(QStringLiteral("M3U dosyası reddedildi: %1").arg(err));
        return false;
    }

    QFile file(safePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatusMessage(QStringLiteral("M3U dosyası açılamadı."));
        return false;
    }
    const QByteArray bytes = file.read(StreamSecurity::kMaxM3uBytes + 1);
    if (bytes.size() > StreamSecurity::kMaxM3uBytes) {
        setStatusMessage(QStringLiteral("M3U dosyası 4 MiB güvenlik sınırını aşıyor."));
        return false;
    }

    const M3uParseResult parsed = parseM3uContent(bytes);
    if (!parsed.errorMessage.isEmpty()) {
        setStatusMessage(parsed.errorMessage);
        return false;
    }
    applyParsedChannels(parsed, replaceExisting, QFileInfo(safePath).fileName());
    return !parsed.channels.isEmpty();
}

void ChannelManager::importM3uFromUrl(const QString &url, bool replaceExisting)
{
    QString reason;
    if (!StreamSecurity::isAllowedMediaUrl(url, &reason)) {
        setStatusMessage(QStringLiteral("Güvenlik engeli: %1").arg(reason));
        return;
    }
    startRemoteM3uFetch(url.trimmed(), replaceExisting, 0);
}

bool ChannelManager::addSingleChannel(const QString &name,
                                      const QString &urlOrPage,
                                      const QString &group,
                                      const QString &logoUrl)
{
    bool wasResolveScheme = false;
    QString reason;
    const QString validated = StreamSecurity::unwrapResolverUrl(urlOrPage, &wasResolveScheme, &reason);
    if (validated.isEmpty()) {
        setStatusMessage(QStringLiteral("Güvenlik engeli: %1").arg(reason));
        return false;
    }

    if (m_allChannels.size() >= StreamSecurity::kMaxChannels) {
        setStatusMessage(QStringLiteral("Maksimum kanal sınırına (%1) ulaşıldı.").arg(StreamSecurity::kMaxChannels));
        return false;
    }

    const bool isDirect = !wasResolveScheme && StreamResolver::isDirectStreamUrl(validated);
    for (const ChannelEntry &existing : m_allChannels) {
        if ((isDirect && existing.streamUrl == validated)
            || (!isDirect && existing.sourcePageUrl == validated)) {
            selectChannelById(existing.id);
            setStatusMessage(QStringLiteral("Kanal zaten listede: %1").arg(existing.name));
            return true;
        }
    }

    ChannelEntry ch;
    ch.number = m_allChannels.size() + 1;
    const QString cleanedName = StreamSecurity::sanitizeDisplayText(name, 120);
    if (!cleanedName.isEmpty()) {
        ch.name = cleanedName;
    } else {
        const QUrl parsed(validated);
        ch.name = StreamSecurity::sanitizeDisplayText(parsed.host(), 120);
    }
    const QString cleanedGroup = StreamSecurity::sanitizeDisplayText(group, 64);
    ch.group = cleanedGroup.isEmpty() ? QStringLiteral("Özel") : cleanedGroup;
    ch.logoUrl = StreamSecurity::isAllowedLogoUrl(logoUrl) ? logoUrl.trimmed() : QString();

    if (isDirect) {
        ch.streamUrl = validated;
    } else {
        ch.sourcePageUrl = validated;
    }
    ch.mediaType = inferMediaType(QString(), ch.group, ch.streamUrl);
    ch.id = makeStableChannelId(ch.tvgId, ch.name, validated);
    ch.favorite = m_favoriteIds.contains(ch.id);

    m_allChannels.append(ch);
    m_hasPersistedState = true;
    emit totalChannelCountChanged();
    rebuildCategories();
    rebuildFilter();
    savePersistedState();

    setStatusMessage(isDirect
                         ? QStringLiteral("Doğrudan yayın eklendi: %1").arg(ch.name)
                         : QStringLiteral("Resmi yayın sayfası eklendi: %1").arg(ch.name));
    selectChannelById(ch.id);
    return true;
}

void ChannelManager::startRemoteM3uFetch(const QString &url, bool replaceExisting, int redirectDepth)
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }

    setLoading(true);
    setStatusMessage(QStringLiteral("M3U kanal listesi indiriliyor..."));
    m_downloadBuffer.clear();
    m_downloadOverflow = false;

    QNetworkRequest req{QUrl(url)};
    req.setTransferTimeout(StreamSecurity::kNetworkTimeoutMs);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zethropol-TV/0.1"));

    QNetworkReply *reply = m_network.get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        if (m_activeReply != reply) {
            return;
        }
        const QByteArray chunk = reply->readAll();
        if (m_downloadBuffer.size() + chunk.size() > StreamSecurity::kMaxM3uBytes) {
            m_downloadOverflow = true;
            reply->abort();
            return;
        }
        m_downloadBuffer.append(chunk);
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, replaceExisting, redirectDepth]() {
        reply->deleteLater();
        if (m_activeReply != reply) {
            return;
        }
        m_activeReply = nullptr;

        if (m_downloadOverflow) {
            setLoading(false);
            setStatusMessage(QStringLiteral("İndirme durduruldu: M3U boyutu 4 MiB sınırını aştı."));
            return;
        }

        const QVariant redirectTarget = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
        if (redirectTarget.isValid()) {
            if (redirectDepth >= StreamSecurity::kMaxRedirects) {
                setLoading(false);
                setStatusMessage(QStringLiteral("Çok fazla yönlendirme nedeniyle M3U indirme reddedildi."));
                return;
            }
            const QUrl resolved = reply->url().resolved(redirectTarget.toUrl());
            QString reason;
            if (!StreamSecurity::isAllowedMediaUrl(resolved.toString(), &reason)) {
                setLoading(false);
                setStatusMessage(QStringLiteral("Güvensiz yönlendirme engellendi: %1").arg(reason));
                return;
            }
            startRemoteM3uFetch(resolved.toString(), replaceExisting, redirectDepth + 1);
            return;
        }

        setLoading(false);
        if (reply->error() != QNetworkReply::NoError) {
            setStatusMessage(QStringLiteral("M3U indirilemedi: %1").arg(reply->errorString()));
            return;
        }

        const M3uParseResult parsed = parseM3uContent(m_downloadBuffer);
        if (!parsed.errorMessage.isEmpty()) {
            setStatusMessage(parsed.errorMessage);
            return;
        }
        applyParsedChannels(parsed, replaceExisting, reply->url().host());
    });
}

void ChannelManager::applyParsedChannels(const M3uParseResult &parsed,
                                         bool replaceExisting,
                                         const QString &sourceLabel)
{
    m_lastRejectedUrlCount = parsed.rejectedCount;
    emit lastRejectedUrlCountChanged();

    if (parsed.channels.isEmpty()) {
        setStatusMessage(parsed.rejectedCount > 0
                             ? QStringLiteral("Geçerli kanal bulunamadı (%1 güvensiz URL reddedildi).").arg(parsed.rejectedCount)
                             : QStringLiteral("Kaynakta geçerli http/https kanalı bulunamadı."));
        return;
    }

    if (replaceExisting) {
        m_allChannels.clear();
    }

    QSet<QString> existingUrls;
    for (const ChannelEntry &existing : m_allChannels) {
        if (!existing.streamUrl.isEmpty()) {
            existingUrls.insert(existing.streamUrl);
        }
        if (!existing.sourcePageUrl.isEmpty()) {
            existingUrls.insert(QStringLiteral("page:") + existing.sourcePageUrl);
        }
    }

    int added = 0;
    for (ChannelEntry ch : parsed.channels) {
        const QString key = ch.streamUrl.isEmpty()
            ? (QStringLiteral("page:") + ch.sourcePageUrl)
            : ch.streamUrl;
        if (existingUrls.contains(key)) {
            continue;
        }
        if (m_allChannels.size() >= StreamSecurity::kMaxChannels) {
            break;
        }
        existingUrls.insert(key);
        ch.number = m_allChannels.size() + 1;
        ch.favorite = m_favoriteIds.contains(ch.id);
        m_allChannels.append(ch);
        ++added;
    }

    emit totalChannelCountChanged();
    rebuildCategories();
    rebuildFilter();
    savePersistedState();

    QString summary = QStringLiteral("%1 kaynağından %2 kanal eklendi.").arg(sourceLabel).arg(added);
    if (parsed.rejectedCount > 0) {
        summary += QStringLiteral(" (%1 güvensiz adres engellendi)").arg(parsed.rejectedCount);
    }
    setStatusMessage(summary);
}

void ChannelManager::loadDefaultChannels()
{
    m_allChannels = buildLegalDefaultChannels();
    for (ChannelEntry &ch : m_allChannels) {
        ch.favorite = m_favoriteIds.contains(ch.id);
    }
    emit totalChannelCountChanged();
    rebuildCategories();
    rebuildFilter();
    setStatusMessage(QStringLiteral("116 kanallı (69 TV + 47 Radyo) resmi açık yayın listesi yüklendi."));
}

void ChannelManager::resetToDefaultChannels()
{
    const bool hadHidden = !m_hiddenDefaultIds.isEmpty();
    m_hiddenDefaultIds.clear();
    m_currentChannelId.clear();
    m_hasPersistedState = true;
    loadDefaultChannels();
    if (hadHidden) {
        emit hiddenChannelCountChanged();
    }
    emit currentChannelChanged();
    savePersistedState();
}

QString ChannelManager::stateFilePath() const
{
    return m_configDir + QStringLiteral("/state.json");
}

void ChannelManager::loadPersistedState()
{
    QFile file(stateFilePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray bytes = file.read(StreamSecurity::kMaxM3uBytes);
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject()) {
        return;
    }

    const QJsonObject root = doc.object();
    if (root.contains(QStringLiteral("channels"))) {
        m_hasPersistedState = true;
    }
    const int schemaVersion = root.value(QStringLiteral("version")).toInt(1);
    const QString lastId = root.value(QStringLiteral("lastChannelId")).toString().trimmed();

    const QJsonArray favs = root.value(QStringLiteral("favorites")).toArray();
    for (const QJsonValue &val : favs) {
        const QString id = val.toString().trimmed();
        if (!id.isEmpty()) {
            m_favoriteIds.insert(id);
        }
    }

    const QJsonArray hiddenArr = root.value(QStringLiteral("hiddenChannelIds")).toArray();
    for (const QJsonValue &val : hiddenArr) {
        const QString id = val.toString().trimmed();
        if (!id.isEmpty()) {
            m_hiddenDefaultIds.insert(id);
        }
    }

    const QVector<ChannelEntry> builtInDefaults = buildLegalDefaultChannels();
    const QJsonArray chArr = root.value(QStringLiteral("channels")).toArray();
    QSet<QString> seenKeys;
    bool hasLegacyDefaults = chArr.isEmpty() && m_hiddenDefaultIds.isEmpty();
    QVector<ChannelEntry> customChannels;
    QSet<QString> favoriteTvgIds;
    QSet<QString> legacyIdsToDrop;
    QString remappedLastId = lastId;
    QString lastSelectedTvgId;

    for (const QJsonValue &val : chArr) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString rawStream = obj.value(QStringLiteral("streamUrl")).toString().trimmed();
        const QString rawPage = obj.value(QStringLiteral("sourcePageUrl")).toString().trimmed();

        const QString validStream = StreamSecurity::isAllowedMediaUrl(rawStream) ? rawStream : QString();
        const QString validPage = StreamSecurity::isAllowedMediaUrl(rawPage) ? rawPage : QString();
        if (validStream.isEmpty() && validPage.isEmpty()) {
            continue;
        }

        const QString dedupKey = validStream.isEmpty()
            ? (QStringLiteral("page:") + validPage)
            : validStream;
        if (seenKeys.contains(dedupKey)) {
            continue;
        }
        if (m_allChannels.size() >= StreamSecurity::kMaxChannels) {
            break;
        }
        seenKeys.insert(dedupKey);

        ChannelEntry ch;
        ch.number = m_allChannels.size() + 1;
        ch.name = StreamSecurity::sanitizeDisplayText(obj.value(QStringLiteral("name")).toString(), 120);
        if (ch.name.isEmpty()) {
            ch.name = QStringLiteral("Kanal %1").arg(ch.number);
        }
        ch.group = StreamSecurity::sanitizeDisplayText(obj.value(QStringLiteral("group")).toString(), 64);
        if (ch.group.isEmpty()) {
            ch.group = QStringLiteral("Genel");
        }
        const QString logo = obj.value(QStringLiteral("logoUrl")).toString().trimmed();
        ch.logoUrl = StreamSecurity::isAllowedLogoUrl(logo) ? logo : QString();
        ch.streamUrl = validStream;
        ch.sourcePageUrl = validPage;
        ch.mediaType = inferMediaType(obj.value(QStringLiteral("mediaType")).toString(), ch.group, ch.streamUrl);
        const QJsonArray fbArr = obj.value(QStringLiteral("fallbackUrls")).toArray();
        for (const QJsonValue &fbVal : fbArr) {
            const QString fb = fbVal.toString().trimmed();
            if (StreamSecurity::isAllowedMediaUrl(fb) && !ch.fallbackUrls.contains(fb)) {
                ch.fallbackUrls.append(fb);
            }
        }
        ch.tvgId = StreamSecurity::sanitizeDisplayText(obj.value(QStringLiteral("tvgId")).toString(), 128);

        const QString persistedId = obj.value(QStringLiteral("id")).toString().trimmed();
        ch.id = makeStableChannelId(ch.tvgId, ch.name,
                                    ch.streamUrl.isEmpty() ? ch.sourcePageUrl : ch.streamUrl);

        const bool wasFavorited = m_favoriteIds.contains(ch.id)
                                  || (!persistedId.isEmpty() && m_favoriteIds.contains(persistedId));
        if (wasFavorited) {
            m_favoriteIds.insert(ch.id);
            if (!persistedId.isEmpty() && persistedId != ch.id) {
                m_favoriteIds.remove(persistedId);
            }
            if (!ch.tvgId.isEmpty()) {
                favoriteTvgIds.insert(ch.tvgId);
            }
        }
        ch.favorite = wasFavorited;

        if (!lastId.isEmpty() && (lastId == ch.id || (!persistedId.isEmpty() && lastId == persistedId))) {
            remappedLastId = ch.id;
            lastSelectedTvgId = ch.tvgId;
        }

        const bool matchesBuiltInTvgId = !ch.tvgId.isEmpty() && std::any_of(
            builtInDefaults.cbegin(), builtInDefaults.cend(),
            [&ch](const ChannelEntry &b) {
                return !b.tvgId.isEmpty()
                       && b.tvgId.compare(ch.tvgId, Qt::CaseInsensitive) == 0;
            });
        const bool isDuplicateA2Custom = ch.tvgId.isEmpty()
                                         && ch.name.trimmed().compare(QStringLiteral("a2 TV"), Qt::CaseInsensitive) == 0
                                         && ch.sourcePageUrl.contains(QStringLiteral("atv.com.tr"), Qt::CaseInsensitive);
        if (isDuplicateA2Custom && wasFavorited) {
            favoriteTvgIds.insert(QStringLiteral("A2.tr"));
        }
        const bool isRemovedBuiltIn = ch.tvgId == QLatin1String("beINSPORTSTurkiye.tr")
                                      || ch.tvgId == QLatin1String("NASATV.us")
                                      || ch.tvgId == QLatin1String("TJKTV.tr")
                                      || ch.tvgId == QLatin1String("KralTV.tr")
                                      || ch.tvgId.compare(QStringLiteral("A2.HD.tr"), Qt::CaseInsensitive) == 0
                                      || isDuplicateA2Custom;
        const bool isLegacy = isLegacyPhase1Default(ch)
                              || isLegacyPhase2Default(ch)
                              || isLegacyPhase3Default(ch)
                              || isLegacyPhase4Default(ch)
                              || isLegacyPhase5Default(ch)
                              || isRemovedBuiltIn
                              || matchesBuiltInTvgId
                              || isBuiltInDefaultChannel(ch, builtInDefaults);
        if (isLegacy) {
            hasLegacyDefaults = true;
            legacyIdsToDrop.insert(ch.id);
            if (!persistedId.isEmpty()) {
                legacyIdsToDrop.insert(persistedId);
            }
        } else {
            customChannels.append(ch);
        }
        m_allChannels.append(ch);
    }

    // Automatically upgrade v1-v6 state.json files to the v7 (41 TV + 10 Radio) lineup
    // while preserving user-added custom channels, favorites, and hidden default channels.
    if (schemaVersion < kStateSchemaVersion) {
        if (hasLegacyDefaults) {
            QVector<ChannelEntry> upgraded;
            upgraded.reserve(builtInDefaults.size() + customChannels.size());
            QSet<QString> upgradedKeys;
            QSet<QString> keptIds;

            for (ChannelEntry ch : builtInDefaults) {
                if (m_hiddenDefaultIds.contains(ch.id)) {
                    continue;
                }
                if (!ch.streamUrl.isEmpty()) {
                    upgradedKeys.insert(ch.streamUrl);
                }
                if (!ch.sourcePageUrl.isEmpty()) {
                    upgradedKeys.insert(QStringLiteral("page:") + ch.sourcePageUrl);
                }
                const bool favMatch = m_favoriteIds.contains(ch.id)
                                      || (!ch.tvgId.isEmpty() && favoriteTvgIds.contains(ch.tvgId))
                                      || (ch.tvgId == QLatin1String("A2.tr") && favoriteTvgIds.contains(QStringLiteral("A2.HD.tr")));
                if (favMatch) {
                    ch.favorite = true;
                    m_favoriteIds.insert(ch.id);
                    keptIds.insert(ch.id);
                }
                ch.number = upgraded.size() + 1;
                upgraded.append(ch);
            }

            // Drop favorite IDs that belonged strictly to removed legacy demo/foreign channels.
            for (const QString &oldLegacyId : legacyIdsToDrop) {
                if (!keptIds.contains(oldLegacyId)) {
                    m_favoriteIds.remove(oldLegacyId);
                }
            }

            // Append user-added custom channels after built-in defaults.
            for (ChannelEntry custom : customChannels) {
                if (upgraded.size() >= StreamSecurity::kMaxChannels) {
                    break;
                }
                const QString streamKey = custom.streamUrl;
                const QString pageKey = custom.sourcePageUrl.isEmpty()
                    ? QString()
                    : (QStringLiteral("page:") + custom.sourcePageUrl);
                const bool duplicateA2 = custom.tvgId.compare(QStringLiteral("A2.tr"), Qt::CaseInsensitive) == 0
                                         || custom.tvgId.compare(QStringLiteral("A2.HD.tr"), Qt::CaseInsensitive) == 0;
                if (duplicateA2
                    || (!streamKey.isEmpty() && upgradedKeys.contains(streamKey))
                    || (!pageKey.isEmpty() && upgradedKeys.contains(pageKey))) {
                    continue;
                }
                if (!streamKey.isEmpty()) {
                    upgradedKeys.insert(streamKey);
                }
                if (!pageKey.isEmpty()) {
                    upgradedKeys.insert(pageKey);
                }
                custom.number = upgraded.size() + 1;
                custom.favorite = m_favoriteIds.contains(custom.id);
                upgraded.append(custom);
            }

            m_allChannels = upgraded;
            m_currentChannelId.clear();
            if (!remappedLastId.isEmpty() && findAllIndexById(remappedLastId) >= 0) {
                m_currentChannelId = remappedLastId;
            } else if (!lastSelectedTvgId.isEmpty()) {
                for (const ChannelEntry &ch : m_allChannels) {
                    if (ch.tvgId == lastSelectedTvgId) {
                        m_currentChannelId = ch.id;
                        break;
                    }
                }
            }
            setStatusMessage(QStringLiteral("116 kanallı (69 TV + 47 Radyo) varsayılan listeye yükseltildi."));
            savePersistedState();
            return;
        }

        // User replaced the entire list with custom channels: preserve as-is and bump schema.
        if (!remappedLastId.isEmpty() && findAllIndexById(remappedLastId) >= 0) {
            m_currentChannelId = remappedLastId;
        }
        savePersistedState();
        return;
    }

    if (!remappedLastId.isEmpty() && findAllIndexById(remappedLastId) >= 0) {
        m_currentChannelId = remappedLastId;
    }
}

void ChannelManager::savePersistedState() const
{
    QDir dir(m_configDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return;
    }

    QJsonArray favArr;
    for (const QString &id : m_favoriteIds) {
        favArr.append(id);
    }

    QJsonArray hiddenArr;
    for (const QString &id : m_hiddenDefaultIds) {
        hiddenArr.append(id);
    }

    QJsonArray chArr;
    for (const ChannelEntry &ch : m_allChannels) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), ch.id);
        obj.insert(QStringLiteral("name"), ch.name);
        obj.insert(QStringLiteral("group"), ch.group);
        obj.insert(QStringLiteral("mediaType"), ch.mediaType);
        obj.insert(QStringLiteral("logoUrl"), ch.logoUrl);
        obj.insert(QStringLiteral("streamUrl"), ch.streamUrl);
        obj.insert(QStringLiteral("sourcePageUrl"), ch.sourcePageUrl);
        QJsonArray fbArr;
        for (const QString &fb : ch.fallbackUrls) {
            fbArr.append(fb);
        }
        obj.insert(QStringLiteral("fallbackUrls"), fbArr);
        obj.insert(QStringLiteral("tvgId"), ch.tvgId);
        chArr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), kStateSchemaVersion);
    root.insert(QStringLiteral("favorites"), favArr);
    root.insert(QStringLiteral("hiddenChannelIds"), hiddenArr);
    root.insert(QStringLiteral("lastChannelId"), m_currentChannelId);
    root.insert(QStringLiteral("channels"), chArr);

    QSaveFile saveFile(stateFilePath());
    if (!saveFile.open(QIODevice::WriteOnly)) {
        return;
    }
    saveFile.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    saveFile.commit();
}

void ChannelManager::rebuildCategories()
{
    QStringList cats;
    cats << QStringLiteral("Tümü") << QStringLiteral("Favoriler");

    QSet<QString> seen;
    for (const ChannelEntry &ch : m_allChannels) {
        if (m_selectedMediaType == QStringLiteral("tv") && ch.mediaType == QStringLiteral("radio")) {
            continue;
        }
        if (m_selectedMediaType == QStringLiteral("radio") && ch.mediaType != QStringLiteral("radio")) {
            continue;
        }
        const QString grp = ch.group.isEmpty() ? QStringLiteral("Genel") : ch.group;
        if (!seen.contains(grp) && grp != QStringLiteral("Tümü") && grp != QStringLiteral("Favoriler")) {
            seen.insert(grp);
            cats.append(grp);
        }
    }

    if (m_categories != cats) {
        m_categories = cats;
        emit categoriesChanged();
    }
    if (!m_categories.contains(m_selectedCategory)) {
        m_selectedCategory = QStringLiteral("Tümü");
        emit selectedCategoryChanged();
    }
}

void ChannelManager::rebuildFilter()
{
    beginResetModel();
    m_filteredIndices.clear();

    const QString needle = m_searchQuery.toLower();
    for (int i = 0; i < m_allChannels.size(); ++i) {
        const ChannelEntry &ch = m_allChannels[i];
        if (m_selectedMediaType == QStringLiteral("tv") && ch.mediaType == QStringLiteral("radio")) {
            continue;
        }
        if (m_selectedMediaType == QStringLiteral("radio") && ch.mediaType != QStringLiteral("radio")) {
            continue;
        }
        if (m_selectedCategory == QStringLiteral("Favoriler")) {
            if (!ch.favorite) {
                continue;
            }
        } else if (m_selectedCategory != QStringLiteral("Tümü")) {
            if (ch.group != m_selectedCategory) {
                continue;
            }
        }

        if (!needle.isEmpty()) {
            const bool matchName = ch.name.toLower().contains(needle);
            const bool matchGroup = ch.group.toLower().contains(needle);
            const bool matchNum = QString::number(ch.number).contains(needle);
            if (!matchName && !matchGroup && !matchNum) {
                continue;
            }
        }
        m_filteredIndices.append(i);
    }
    endResetModel();
    emit filteredChannelCountChanged();
}

void ChannelManager::setLoading(bool loading)
{
    if (m_loading != loading) {
        m_loading = loading;
        emit loadingChanged();
    }
}

void ChannelManager::setStatusMessage(const QString &msg)
{
    if (m_statusMessage != msg) {
        m_statusMessage = msg;
        emit statusMessageChanged();
    }
}

} // namespace zethropol::tv
