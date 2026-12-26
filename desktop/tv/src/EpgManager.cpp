#include "EpgManager.h"
#include "StreamSecurity.h"

#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimeZone>
#include <QVariantMap>
#include <QXmlStreamReader>

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace zethropol::tv {

namespace {

QByteArray maybeDecompressXmltv(const QByteArray &rawBytes, QString *errorOut)
{
    // Detect standard gzip header (0x1f 0x8b) and decompress with a strict 16 MiB output cap
    // to prevent gzip-bomb memory exhaustion.
    if (rawBytes.size() < 2
        || static_cast<unsigned char>(rawBytes[0]) != 0x1f
        || static_cast<unsigned char>(rawBytes[1]) != 0x8b) {
        return rawBytes;
    }

    z_stream zs{};
    zs.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(rawBytes.constData()));
    zs.avail_in = static_cast<uInt>(rawBytes.size());

    if (inflateInit2(&zs, 16 + MAX_WBITS) != Z_OK) {
        if (errorOut) {
            *errorOut = QStringLiteral("Gzip XMLTV akışı başlatılamadı.");
        }
        return {};
    }

    QByteArray out;
    out.reserve(qMin<qint64>(rawBytes.size() * 4, StreamSecurity::kMaxXmltvBytes));
    char chunk[16384];
    int ret = Z_OK;

    while (ret == Z_OK) {
        zs.next_out = reinterpret_cast<Bytef *>(chunk);
        zs.avail_out = static_cast<uInt>(sizeof(chunk));
        ret = inflate(&zs, Z_NO_FLUSH);
        const qint64 produced = static_cast<qint64>(sizeof(chunk) - zs.avail_out);
        if (produced > 0) {
            if (out.size() + produced > StreamSecurity::kMaxXmltvBytes) {
                inflateEnd(&zs);
                if (errorOut) {
                    *errorOut = QStringLiteral("Sıkıştırılmış XMLTV açıldığında 16 MiB güvenlik sınırını aşıyor.");
                }
                return {};
            }
            out.append(chunk, static_cast<qsizetype>(produced));
        }
    }

    inflateEnd(&zs);
    if (ret != Z_STREAM_END) {
        if (errorOut) {
            *errorOut = QStringLiteral("Gzip XMLTV verisi bozuk veya eksik.");
        }
        return {};
    }
    return out;
}

QString formatLocalTimeRange(const QDateTime &startUtc, const QDateTime &stopUtc)
{
    const QDateTime localStart = startUtc.toLocalTime();
    const QDateTime localStop = stopUtc.toLocalTime();
    return QStringLiteral("%1 – %2")
        .arg(localStart.toString(QStringLiteral("HH:mm")),
             localStop.toString(QStringLiteral("HH:mm")));
}

} // namespace

EpgManager::EpgManager(bool loadDemoEpg, QObject *parent)
    : QObject(parent)
{
    m_refreshTimer.setInterval(30000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &EpgManager::refresh);
    m_refreshTimer.start();

    if (loadDemoEpg) {
        loadDemoSchedule();
    }
}

EpgManager::~EpgManager()
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
    }
}

QDateTime EpgManager::parseXmltvTimestamp(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    // Standard XMLTV: YYYYMMDDHHMMSS +HHMM (seconds and timezone optional)
    static const QRegularExpression kPattern(
        QStringLiteral(R"(^(\d{4})(\d{2})(\d{2})(\d{2})(\d{2})(\d{2})?(?:\s*([+-])(\d{2})(\d{2}))?$)"));
    const QRegularExpressionMatch m = kPattern.match(trimmed);
    if (!m.hasMatch()) {
        return {};
    }

    const QDate date(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    const QTime time(m.captured(4).toInt(), m.captured(5).toInt(),
                     m.captured(6).isEmpty() ? 0 : m.captured(6).toInt());
    if (!date.isValid() || !time.isValid()) {
        return {};
    }

    int offsetSecs = 0;
    if (!m.captured(7).isEmpty()) {
        const int sign = (m.captured(7) == QStringLiteral("-")) ? -1 : 1;
        const int tzH = m.captured(8).toInt();
        const int tzM = m.captured(9).toInt();
        if (tzH > 14 || tzM >= 60) {
            return {};
        }
        offsetSecs = sign * (tzH * 3600 + tzM * 60);
    }

    QDateTime dt(date, time, QTimeZone::fromSecondsAheadOfUtc(offsetSecs));
    return dt.isValid() ? dt.toUTC() : QDateTime();
}

EpgParseResult EpgManager::parseXmltvContent(const QByteArray &rawBytes)
{
    EpgParseResult result;
    if (rawBytes.isEmpty()) {
        result.errorMessage = QStringLiteral("XMLTV içeriği boş.");
        return result;
    }
    if (rawBytes.size() > StreamSecurity::kMaxXmltvBytes) {
        result.errorMessage = QStringLiteral("XMLTV içeriği 16 MiB güvenlik sınırını aşıyor.");
        return result;
    }

    QString decompressError;
    const QByteArray xmlBytes = maybeDecompressXmltv(rawBytes, &decompressError);
    if (!decompressError.isEmpty()) {
        result.errorMessage = decompressError;
        return result;
    }

    // QXmlStreamReader never resolves external DTD entities (immune to XXE).
    QXmlStreamReader xml(xmlBytes);
    xml.setEntityExpansionLimit(4096);

    QString currentChannelDefId;
    bool inProgramme = false;
    EpgProgram currentProg;

    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const QStringView tag = xml.name();
            if (tag == QLatin1String("channel")) {
                currentChannelDefId = StreamSecurity::sanitizeDisplayText(
                    xml.attributes().value(QLatin1String("id")).toString(), 128);
            } else if (tag == QLatin1String("display-name") && !currentChannelDefId.isEmpty()) {
                const QString displayName = StreamSecurity::sanitizeDisplayText(
                    xml.readElementText(QXmlStreamReader::SkipChildElements), 120);
                if (!displayName.isEmpty()) {
                    result.displayNameToChannelId.insert(displayName.toLower(), currentChannelDefId);
                }
            } else if (tag == QLatin1String("programme")) {
                if (result.totalPrograms >= StreamSecurity::kMaxEpgPrograms) {
                    continue;
                }
                const auto attrs = xml.attributes();
                currentProg = EpgProgram{};
                currentProg.channelId = StreamSecurity::sanitizeDisplayText(
                    attrs.value(QLatin1String("channel")).toString(), 128);
                currentProg.startUtc = parseXmltvTimestamp(attrs.value(QLatin1String("start")).toString());
                currentProg.stopUtc = parseXmltvTimestamp(attrs.value(QLatin1String("stop")).toString());
                inProgramme = !currentProg.channelId.isEmpty()
                              && currentProg.startUtc.isValid()
                              && currentProg.stopUtc.isValid()
                              && currentProg.stopUtc > currentProg.startUtc;
            } else if (inProgramme && tag == QLatin1String("title")) {
                if (currentProg.title.isEmpty()) {
                    currentProg.title = StreamSecurity::sanitizeDisplayText(
                        xml.readElementText(QXmlStreamReader::SkipChildElements), 140);
                }
            } else if (inProgramme && tag == QLatin1String("desc")) {
                if (currentProg.description.isEmpty()) {
                    currentProg.description = StreamSecurity::sanitizeDisplayText(
                        xml.readElementText(QXmlStreamReader::SkipChildElements), 320);
                }
            } else if (inProgramme && tag == QLatin1String("category")) {
                if (currentProg.category.isEmpty()) {
                    currentProg.category = StreamSecurity::sanitizeDisplayText(
                        xml.readElementText(QXmlStreamReader::SkipChildElements), 64);
                }
            }
        } else if (token == QXmlStreamReader::EndElement) {
            const QStringView tag = xml.name();
            if (tag == QLatin1String("channel")) {
                currentChannelDefId.clear();
            } else if (tag == QLatin1String("programme")) {
                if (inProgramme && !currentProg.title.isEmpty()) {
                    result.programsByChannel[currentProg.channelId].append(currentProg);
                    ++result.totalPrograms;
                }
                inProgramme = false;
            }
        }
    }

    if (xml.hasError() && result.totalPrograms == 0) {
        result.errorMessage = QStringLiteral("XMLTV ayrıştırma hatası: %1").arg(xml.errorString());
        return result;
    }

    for (auto it = result.programsByChannel.begin(); it != result.programsByChannel.end(); ++it) {
        std::sort(it->begin(), it->end(), [](const EpgProgram &a, const EpgProgram &b) {
            return a.startUtc < b.startUtc;
        });
    }

    return result;
}

void EpgManager::setActiveChannel(const QString &tvgId, const QString &channelName)
{
    m_activeTvgId = tvgId.trimmed();
    m_activeChannelName = channelName.trimmed();
    refresh();
}

void EpgManager::refresh()
{
    refreshForTime(QDateTime::currentDateTimeUtc());
}

QString EpgManager::resolveChannelKey(const QString &tvgId, const QString &channelName) const
{
    if (!tvgId.isEmpty()) {
        if (m_programsByChannel.contains(tvgId)) {
            return tvgId;
        }
        const QString mappedById = m_displayNameToChannelId.value(tvgId.toLower());
        if (!mappedById.isEmpty() && m_programsByChannel.contains(mappedById)) {
            return mappedById;
        }
        const int atPos = tvgId.indexOf(QLatin1Char('@'));
        if (atPos > 0) {
            const QString baseId = tvgId.left(atPos);
            if (m_programsByChannel.contains(baseId)) {
                return baseId;
            }
            const QString mappedBase = m_displayNameToChannelId.value(baseId.toLower());
            if (!mappedBase.isEmpty() && m_programsByChannel.contains(mappedBase)) {
                return mappedBase;
            }
        }
        // Official XMLTV alias fallback for known Turkish broadcaster ID variants
        // (e.g., epgshare01 TR1 uses A2.HD.tr / FENERBAHÇE.TV.tr).
        static const QHash<QString, QStringList> kTvgIdAliases = {
            {QStringLiteral("a2.tr"), {QStringLiteral("A2.HD.tr"), QStringLiteral("a2"), QStringLiteral("a2 hd")}},
            {QStringLiteral("fbtv.tr"), {QStringLiteral("FENERBAHÇE.TV.tr"), QStringLiteral("fenerbahçe tv"), QStringLiteral("fenerbahce tv")}},
            {QStringLiteral("now.tr"), {QStringLiteral("FOX.HD.tr"), QStringLiteral("FOX.tr"), QStringLiteral("fox hd"), QStringLiteral("fox")}},
            {QStringLiteral("24tv.tr"), {QStringLiteral("24.TV.HD.tr"), QStringLiteral("24.TV.tr"), QStringLiteral("24 tv hd"), QStringLiteral("24 tv")}},
            {QStringLiteral("powertv.tr"), {QStringLiteral("POWER.TV.HD.tr"), QStringLiteral("power tv hd"), QStringLiteral("power tv")}},
            {QStringLiteral("trtspor2.tr"), {QStringLiteral("TRT.3.-..SPOR.tr"), QStringLiteral("trt 3 -  spor")}},
            {QStringLiteral("eurostar.tr"), {QStringLiteral("EURO.STAR.tr"), QStringLiteral("EuroStar.tr"), QStringLiteral("euro star"), QStringLiteral("eurostar")}},
            {QStringLiteral("eurod.tr"), {QStringLiteral("EURO.D.tr"), QStringLiteral("EuroD.tr"), QStringLiteral("euro d"), QStringLiteral("eurod")}},
            {QStringLiteral("htspor.tr"), {QStringLiteral("HTSporTV.tr"), QStringLiteral("HT.SPOR.tr"), QStringLiteral("ht spor")}},
            {QStringLiteral("showturk.tr"), {QStringLiteral("SHOW.TURK.tr"), QStringLiteral("show türk"), QStringLiteral("show turk")}},
            {QStringLiteral("showmax.tr"), {QStringLiteral("SHOW.MAX.tr"), QStringLiteral("show max"), QStringLiteral("showmax")}},
            {QStringLiteral("atvavrupa.tr"), {QStringLiteral("ATV.AVRUPA.tr"), QStringLiteral("atv avrupa"), QStringLiteral("atvavrupa")}},
            {QStringLiteral("vavtv.tr"), {QStringLiteral("VAV.TV.tr"), QStringLiteral("vav tv"), QStringLiteral("vavtv")}},
            {QStringLiteral("tv4.tr"), {QStringLiteral("TV4.HD.tr"), QStringLiteral("tv4")}},
        };
        const auto aliasIt = kTvgIdAliases.constFind(tvgId.toLower());
        if (aliasIt != kTvgIdAliases.constEnd()) {
            for (const QString &alias : aliasIt.value()) {
                if (m_programsByChannel.contains(alias)) {
                    return alias;
                }
                const QString mappedAlias = m_displayNameToChannelId.value(alias.toLower());
                if (!mappedAlias.isEmpty() && m_programsByChannel.contains(mappedAlias)) {
                    return mappedAlias;
                }
            }
        }
    }
    if (!channelName.isEmpty()) {
        const QString mapped = m_displayNameToChannelId.value(channelName.toLower());
        if (!mapped.isEmpty() && m_programsByChannel.contains(mapped)) {
            return mapped;
        }
        if (m_programsByChannel.contains(channelName)) {
            return channelName;
        }
    }
    return QString();
}

void EpgManager::refreshForTime(const QDateTime &nowUtc)
{
    m_hasEpgData = false;
    m_hasCurrentProgram = false;
    m_currentTitle.clear();
    m_currentDescription.clear();
    m_currentTimeRange.clear();
    m_currentProgress = 0.0;
    m_currentRemainingMinutes = 0;
    m_upcomingPrograms.clear();

    const QDateTime now = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime windowEnd = now.addSecs(kTwoHourWindowSecs);

    const QString key = resolveChannelKey(m_activeTvgId, m_activeChannelName);
    if (key.isEmpty()) {
        emit epgChanged();
        return;
    }

    const QVector<EpgProgram> &programs = m_programsByChannel.value(key);
    if (programs.isEmpty()) {
        emit epgChanged();
        return;
    }

    for (const EpgProgram &prog : programs) {
        if (prog.stopUtc <= now) {
            continue;
        }

        if (prog.startUtc <= now && prog.stopUtc > now) {
            m_hasEpgData = true;
            m_hasCurrentProgram = true;
            m_currentTitle = prog.title;
            m_currentDescription = prog.description;
            m_currentTimeRange = formatLocalTimeRange(prog.startUtc, prog.stopUtc);

            const qint64 totalSecs = prog.startUtc.secsTo(prog.stopUtc);
            const qint64 elapsedSecs = prog.startUtc.secsTo(now);
            const qint64 remainingSecs = now.secsTo(prog.stopUtc);
            m_currentProgress = (totalSecs > 0)
                                    ? std::clamp(static_cast<double>(elapsedSecs) / static_cast<double>(totalSecs), 0.0, 1.0)
                                    : 0.0;
            m_currentRemainingMinutes = static_cast<int>(std::max<qint64>(1, (remainingSecs + 59) / 60));
            continue;
        }

        // Upcoming 2-hour window: startUtc > now && startUtc <= now + 2 hours.
        if (prog.startUtc > now && prog.startUtc <= windowEnd) {
            m_hasEpgData = true;
            const qint64 durationMins = std::max<qint64>(1, prog.startUtc.secsTo(prog.stopUtc) / 60);
            const qint64 startsInMins = std::max<qint64>(1, (now.secsTo(prog.startUtc) + 59) / 60);

            QVariantMap item;
            item.insert(QStringLiteral("title"), prog.title);
            item.insert(QStringLiteral("description"), prog.description);
            item.insert(QStringLiteral("category"), prog.category);
            item.insert(QStringLiteral("timeRange"), formatLocalTimeRange(prog.startUtc, prog.stopUtc));
            item.insert(QStringLiteral("startTime"), prog.startUtc.toLocalTime().toString(QStringLiteral("HH:mm")));
            item.insert(QStringLiteral("durationMinutes"), static_cast<int>(durationMins));
            item.insert(QStringLiteral("startsInMinutes"), static_cast<int>(startsInMins));
            m_upcomingPrograms.append(item);
        }
    }

    emit epgChanged();
}

bool EpgManager::loadXmltvBytes(const QByteArray &rawBytes, const QString &sourceLabel)
{
    const EpgParseResult parsed = parseXmltvContent(rawBytes);
    if (!parsed.errorMessage.isEmpty()) {
        setStatusMessage(parsed.errorMessage);
        return false;
    }

    for (auto it = parsed.programsByChannel.constBegin(); it != parsed.programsByChannel.constEnd(); ++it) {
        m_programsByChannel.insert(it.key(), it.value());
    }
    for (auto it = parsed.displayNameToChannelId.constBegin(); it != parsed.displayNameToChannelId.constEnd(); ++it) {
        m_displayNameToChannelId.insert(it.key(), it.value());
    }

    setStatusMessage(QStringLiteral("%1 üzerinden %2 EPG programı yüklendi.")
                         .arg(sourceLabel)
                         .arg(parsed.totalPrograms));
    refresh();
    return parsed.totalPrograms > 0;
}

bool EpgManager::importXmltvFromFile(const QString &pathOrFileUrl)
{
    QString err;
    const QString safePath = StreamSecurity::resolveSafeLocalImportPath(
        pathOrFileUrl, StreamSecurity::kMaxXmltvBytes, &err);
    if (safePath.isEmpty()) {
        setStatusMessage(QStringLiteral("XMLTV dosyası reddedildi: %1").arg(err));
        return false;
    }

    QFile file(safePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatusMessage(QStringLiteral("XMLTV dosyası açılamadı."));
        return false;
    }
    const QByteArray bytes = file.read(StreamSecurity::kMaxXmltvBytes + 1);
    if (bytes.size() > StreamSecurity::kMaxXmltvBytes) {
        setStatusMessage(QStringLiteral("XMLTV dosyası 16 MiB güvenlik sınırını aşıyor."));
        return false;
    }

    return loadXmltvBytes(bytes, QFileInfo(safePath).fileName());
}

void EpgManager::importXmltvFromUrl(const QString &url)
{
    QString reason;
    if (!StreamSecurity::isAllowedMediaUrl(url, &reason)) {
        setStatusMessage(QStringLiteral("Güvenlik engeli: %1").arg(reason));
        return;
    }
    startRemoteXmltvFetch(url.trimmed(), 0);
}

void EpgManager::startRemoteXmltvFetch(const QString &url, int redirectDepth)
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }

    setLoading(true);
    setStatusMessage(QStringLiteral("XMLTV yayın akışı indiriliyor..."));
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
        if (m_downloadBuffer.size() + chunk.size() > StreamSecurity::kMaxXmltvBytes) {
            m_downloadOverflow = true;
            reply->abort();
            return;
        }
        m_downloadBuffer.append(chunk);
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, redirectDepth]() {
        reply->deleteLater();
        if (m_activeReply != reply) {
            return;
        }
        m_activeReply = nullptr;

        if (m_downloadOverflow) {
            setLoading(false);
            setStatusMessage(QStringLiteral("İndirme durduruldu: XMLTV boyutu 16 MiB sınırını aştı."));
            return;
        }

        const QVariant redirectTarget = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
        if (redirectTarget.isValid()) {
            if (redirectDepth >= StreamSecurity::kMaxRedirects) {
                setLoading(false);
                setStatusMessage(QStringLiteral("Çok fazla yönlendirme nedeniyle XMLTV indirme reddedildi."));
                return;
            }
            const QUrl resolved = reply->url().resolved(redirectTarget.toUrl());
            QString reason;
            if (!StreamSecurity::isAllowedMediaUrl(resolved.toString(), &reason)) {
                setLoading(false);
                setStatusMessage(QStringLiteral("Güvensiz EPG yönlendirmesi engellendi: %1").arg(reason));
                return;
            }
            startRemoteXmltvFetch(resolved.toString(), redirectDepth + 1);
            return;
        }

        setLoading(false);
        if (reply->error() != QNetworkReply::NoError) {
            setStatusMessage(QStringLiteral("XMLTV indirilemedi: %1").arg(reply->errorString()));
            return;
        }

        loadXmltvBytes(m_downloadBuffer, reply->url().host());
    });
}

void EpgManager::loadDemoSchedule()
{
    // Built-in Turkish EPG schedule aligned with all 25 Turkish default channels so users
    // immediately see realistic live + upcoming 2-hour Turkish programming on launch
    // until an external XMLTV feed (e.g. epg_ripper_TR1.xml.gz) is imported.
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QDateTime base = QDateTime(now.date(), QTime(now.time().hour(), (now.time().minute() / 30) * 30, 0), QTimeZone::utc());

    struct SlotDef {
        int startOffsetMin;
        int durationMin;
        const char *title;
        const char *desc;
        const char *cat;
    };

    auto registerChannel = [&](const QString &chId, const QString &displayName,
                               std::initializer_list<SlotDef> slotDefs) {
        m_displayNameToChannelId.insert(displayName.toLower(), chId);
        m_displayNameToChannelId.insert(chId.toLower(), chId);
        for (const SlotDef &s : slotDefs) {
            EpgProgram p;
            p.channelId = chId;
            p.startUtc = base.addSecs(s.startOffsetMin * 60);
            p.stopUtc = p.startUtc.addSecs(s.durationMin * 60);
            p.title = QString::fromUtf8(s.title);
            p.description = QString::fromUtf8(s.desc);
            p.category = QString::fromUtf8(s.cat);
            m_programsByChannel[chId].append(p);
        }
    };

    // --- Ulusal Kanallar (1-10) ---
    registerChannel(QStringLiteral("TRT1.tr"), QStringLiteral("TRT 1"), {
        {0, 45, "TRT 1 Ana Haber", "Türkiye ve dünyadan günün öne çıkan gelişmeleri.", "Haber"},
        {45, 50, "Gönül Dağı Özel", "Anadolu'nun sıcak öyküleri ve yerli yapım kuşağı.", "Dizi"},
        {95, 55, "Teşkilat", "Aksiyon ve gerilim dolu yerli dizi bölümü.", "Dizi"},
        {150, 60, "Gece Sineması", "Türk sinemasından seçkin yapımlar.", "Sinema"},
    });

    registerChannel(QStringLiteral("ATV.tr"), QStringLiteral("ATV"), {
        {0, 45, "ATV Ana Haber", "Günün sıcak başlıkları ve canlı bağlantılar.", "Haber"},
        {45, 50, "Kim Milyoner Olmak İster?", "Bilgi ve genel kültür yarışması.", "Yarışma"},
        {95, 55, "Kuruluş Osman", "Tarihi drama kuşağı özel bölümü.", "Dizi"},
        {150, 60, "Son Durak", "Gece bülteni ve kültür magazin özeti.", "Yaşam"},
    });

    registerChannel(QStringLiteral("ShowTV.tr"), QStringLiteral("Show TV"), {
        {0, 45, "Show Ana Haber", "Günün öne çıkan haberleri ve dosya başlıkları.", "Haber"},
        {45, 50, "Güldür Güldür Show", "Komedi ve sahne skeçleri kuşağı.", "Eğlence"},
        {95, 55, "Kızılcık Şerbeti", "Prime time yerli drama bölümü.", "Dizi"},
        {150, 60, "Show Sinema Kuşağı", "Seçme yerli ve yabancı sinema.", "Sinema"},
    });

    registerChannel(QStringLiteral("StarTV.tr"), QStringLiteral("Star TV"), {
        {0, 45, "Star Haber", "Türkiye gündemi, ekonomi ve yaşam haberleri.", "Haber"},
        {45, 50, "Çok Güzel Hareketler", "Sahne komedisi ve eğlence programı.", "Eğlence"},
        {95, 55, "Yalı Çapkını", "Akşam kuşağı yerli dizi bölümü.", "Dizi"},
        {150, 60, "Gece Kuşağı Sinema", "Aksiyon ve dram sinema seçkisi.", "Sinema"},
    });

    registerChannel(QStringLiteral("KanalD.tr"), QStringLiteral("Kanal D"), {
        {0, 45, "Kanal D Ana Haber", "Gündemden son dakika gelişmeleri ve özel haberler.", "Haber"},
        {45, 50, "Arka Sokaklar", "Polisiye aksiyon dizi kuşağı.", "Dizi"},
        {95, 55, "İnci Taneleri", "Yerli dram kuşağı yeni bölüm.", "Dizi"},
        {150, 60, "Kanal D Sinema", "Gecenin seçme sinema filmi.", "Sinema"},
    });

    registerChannel(QStringLiteral("NOW.tr"), QStringLiteral("NOW"), {
        {0, 45, "NOW Ana Haber", "Günün sıcak başlıkları ve analizler.", "Haber"},
        {45, 50, "En Hamarat Benim", "Yarışma ve yaşam kuşağı özel bölümü.", "Yaşam"},
        {95, 55, "Kızıl Goncalar", "Prime time yerli yapım bölümü.", "Dizi"},
        {150, 60, "NOW Gece Kuşağı", "Sinema ve kültür programı.", "Sinema"},
    });

    registerChannel(QStringLiteral("TV8.tr"), QStringLiteral("TV8"), {
        {0, 45, "MasterChef Türkiye", "Mutfakta kıyasıya lezzet ve şeflik rekabeti.", "Yarışma"},
        {45, 50, "Survivor Panorama", "Yarışma analizleri, stüdyo yorumları ve özetler.", "Yarışma"},
        {95, 55, "O Ses Türkiye Özel", "Müzik ve performans gecesi.", "Eğlence"},
        {150, 60, "TV8 Gece Yarışması", "Tekrar ve özet bölümü.", "Eğlence"},
    });

    registerChannel(QStringLiteral("Kanal7.tr"), QStringLiteral("Kanal 7"), {
        {0, 45, "Kanal 7 Haber Saati", "Yurt içi ve dünyadan güncel gelişmeler.", "Haber"},
        {45, 50, "Dünyayı Geziyorum", "Kültür, coğrafya ve gezi belgeseli.", "Gezi"},
        {95, 55, "Gelin", "Akşam kuşağı yerli aile draması.", "Dizi"},
        {150, 60, "Gündüz Gece", "Anadolu'nun renkleri ve kültür sohbetleri.", "Kültür"},
    });

    registerChannel(QStringLiteral("BeyazTV.tr"), QStringLiteral("Beyaz TV"), {
        {0, 45, "Beyaz Ana Haber", "Günün gelişmeleri ve sıcak dosyalar.", "Haber"},
        {45, 50, "Söylemezsem Olmaz", "Magazin, yaşam ve gündem değerlendirmeleri.", "Yaşam"},
        {95, 55, "Beyaz Futbol", "Haftanın maçları ve spor tartışma programı.", "Spor"},
        {150, 60, "Derin Futbol Özel", "Gece spor analizi.", "Spor"},
    });

    registerChannel(QStringLiteral("TV85.tr"), QStringLiteral("TV8.5"), {
        {0, 45, "Şampiyonlar Özeti", "Avrupa futbolundan günün öne çıkan karşılaşmaları.", "Spor"},
        {45, 50, "Yüzde Yüz Futbol", "Maç analizleri ve istatistik değerlendirmeleri.", "Spor"},
        {95, 55, "TV8.5 Sinema Kuşağı", "Aksiyon ve macera filmi.", "Sinema"},
        {150, 60, "Müzik ve Eğlence", "Gece kuşağı seçme programlar.", "Eğlence"},
    });

    registerChannel(QStringLiteral("A2.tr"), QStringLiteral("a2 TV"), {
        {0, 45, "Efsane Dizi Kuşağı", "ATV arşivinden unutulmaz yerli diziler.", "Dizi"},
        {45, 50, "a2 Polisiye ve Aksiyon", "Klasik aksiyon dizisi özel bölümü.", "Dizi"},
        {95, 55, "Ziraat Türkiye Kupası Özeti", "Kupa karşılaşmalarından öne çıkan anlar.", "Spor"},
        {150, 60, "a2 Gece Kuşağı", "Sevilen yerli dizilerin tekrar bölümleri.", "Dizi"},
    });

    // --- Haber Kanalları (11-20) ---
    registerChannel(QStringLiteral("TRTHaber.tr"), QStringLiteral("TRT Haber"), {
        {0, 40, "Canlı Haber Bülteni", "Türkiye ve dünyadan son dakika gelişmeleri.", "Haber"},
        {40, 45, "Ekonomi ve Teknoloji", "Piyasalar, teknoloji ve bilim gündemi.", "Ekonomi"},
        {85, 50, "Dünya Gündemi", "Uluslararası gelişmeler ve canlı bağlantılar.", "Haber"},
        {135, 60, "Gece Bakışı", "Günün kapsamlı özeti ve konuk analizleri.", "Tartışma"},
    });

    registerChannel(QStringLiteral("NTV.tr"), QStringLiteral("NTV"), {
        {0, 40, "NTV Canlı Haber", "Anlık haber akışı ve canlı saha bağlantıları.", "Haber"},
        {40, 45, "Piyasa Ekranı", "Borsa, döviz ve küresel ekonomi verileri.", "Ekonomi"},
        {85, 50, "Siyasi İşler", "Gündemin kritik başlıkları üzerine stüdyo analizi.", "Tartışma"},
        {135, 60, "NTV Gece Bülteni", "Dünya basını, spor ve hava durumu.", "Haber"},
    });

    registerChannel(QStringLiteral("CNNTurk.tr"), QStringLiteral("CNN Türk"), {
        {0, 40, "CNN Türk Gündem", "Son dakika gelişmeleri ve canlı yayın bağlantıları.", "Haber"},
        {40, 45, "Parametre Ekonomi", "Reel sektör, finans ve piyasa değerlendirmeleri.", "Ekonomi"},
        {85, 50, "Tarafsız Bölge", "Uzman konuklarla Türkiye ve dünya gündemi.", "Tartışma"},
        {135, 60, "Gece Görüşü", "Sıcak başlıkların derinlemesine incelemesi.", "Tartışma"},
    });

    registerChannel(QStringLiteral("Haberturk.tr"), QStringLiteral("Habertürk"), {
        {0, 40, "Habertürk Ana Bülten", "Günün öne çıkan haberleri ve canlı bağlantılar.", "Haber"},
        {40, 45, "Açık ve Net", "Ekonomi, siyaset ve dış politika dosyaları.", "Tartışma"},
        {85, 50, "Teke Tek Bilim", "Bilim, tarih ve teknoloji sohbetleri.", "Bilim"},
        {135, 60, "Gece Raporu", "Günün özeti ve yarının gündemi.", "Haber"},
    });

    registerChannel(QStringLiteral("HalkTV.tr"), QStringLiteral("Halk TV"), {
        {0, 40, "Halk Ana Haber", "Yurttan ve dünyadan günün sıcak gelişmeleri.", "Haber"},
        {40, 45, "Kayda Geçsin", "Araştırmacı gazetecilik ve gündem dosyaları.", "Tartışma"},
        {85, 50, "Sözüm Var", "Canlı stüdyo tartışma ve konuk yorumları.", "Tartışma"},
        {135, 60, "Halk TV Gece Bülteni", "Gece özeti ve yarının manşetleri.", "Haber"},
    });

    registerChannel(QStringLiteral("AHaber.tr"), QStringLiteral("A Haber"), {
        {0, 40, "A Haber Canlı Yayın", "Son dakika haber akışı ve canlı bağlantılar.", "Haber"},
        {40, 45, "Memleket Meselesi", "Günün siyasi ve diplomatik gelişmeleri.", "Tartışma"},
        {85, 50, "Canlı Gündem", "Ekonomi, savunma sanayi ve dış politika.", "Haber"},
        {135, 60, "Gece Ajansı", "Günün özeti ve sıcak gelişmeler.", "Haber"},
    });

    registerChannel(QStringLiteral("HaberGlobal.tr"), QStringLiteral("Haber Global"), {
        {0, 40, "Haber Global Canlı", "Anlık haber bülteni ve küresel bağlantılar.", "Haber"},
        {40, 45, "Kayıt Altında", "Strateji, diplomasi ve güvenlik analizleri.", "Tartışma"},
        {85, 50, "Meseleler", "Konuklarla gündem değerlendirmesi.", "Tartışma"},
        {135, 60, "Gece Haberleri", "Dünya ve Türkiye'den son dakika başlıkları.", "Haber"},
    });

    registerChannel(QStringLiteral("TGRTHaber.tr"), QStringLiteral("TGRT Haber"), {
        {0, 40, "TGRT Ana Haber", "Günün sıcak başlıkları ve yurt bağlantıları.", "Haber"},
        {40, 45, "Taksim Meydanı", "Siyaset, ekonomi ve dış politika masası.", "Tartışma"},
        {85, 50, "Ekonomi Gündemi", "Piyasa analizleri ve uzman görüşleri.", "Ekonomi"},
        {135, 60, "Gece Bülteni", "Günün özeti ve spor haberleri.", "Haber"},
    });

    registerChannel(QStringLiteral("UlkeTV.tr"), QStringLiteral("Ülke TV"), {
        {0, 40, "Ülke Ana Haber", "Türkiye ve dünyadan güncel gelişmeler ve canlı bağlantılar.", "Haber"},
        {40, 45, "Sıradışı Tarih", "Tarih, kültür ve güncel analiz programı.", "Tartışma"},
        {85, 50, "En Sıradışı", "Gündemin öne çıkan başlıkları üzerine stüdyo sohbeti.", "Tartışma"},
        {135, 60, "Gece Bülteni", "Günün kapsamlı haber özeti.", "Haber"},
    });

    registerChannel(QStringLiteral("24TV.tr"), QStringLiteral("Kanal 24"), {
        {0, 40, "24 Ana Haber", "Son dakika gelişmeleri, ekonomi ve dış politika başlıkları.", "Haber"},
        {40, 45, "Günün Manşeti", "Medya ve siyaset gündeminin derinlemesine analizi.", "Tartışma"},
        {85, 50, "Kayıt Dışı", "Tarih, strateji ve küresel gelişmeler dosyası.", "Tartışma"},
        {135, 60, "24 Gece", "Gece haber bülteni ve basın özeti.", "Haber"},
    });

    registerChannel(QStringLiteral("TV100.tr"), QStringLiteral("TV100"), {
        {0, 40, "TV100 Ana Haber", "Türkiye ve dünyadan günün sıcak başlıkları.", "Haber"},
        {40, 45, "Sağlam İrade", "Siyaset, ekonomi ve gündem tartışma programı.", "Tartışma"},
        {85, 50, "Eşit Ağırlık", "Uzman konuklarla derinlemesine gündem analizi.", "Tartışma"},
        {135, 60, "TV100 Gece", "Günün özeti ve yarının manşetleri.", "Haber"},
    });

    // --- Spor (23-24) ---
    registerChannel(QStringLiteral("TRTSpor.tr"), QStringLiteral("TRT Spor"), {
        {0, 40, "Spor Gündemi", "Günün spor haberleri ve canlı bağlantılar.", "Spor"},
        {40, 50, "Maç Analizi", "Haftanın karşılaşmaları ve teknik değerlendirmeler.", "Spor"},
        {90, 55, "Stadyum Özel", "Süper Lig ve Avrupa kupaları özetleri.", "Spor"},
        {145, 60, "Gece Sporu", "Basketbol, voleybol ve transfer gündemi.", "Spor"},
    });

    registerChannel(QStringLiteral("TRTSpor2.tr"), QStringLiteral("TRT Spor Yıldız"), {
        {0, 45, "Olimpik Kuşak", "Voleybol, basketbol ve atletizm karşılaşmaları.", "Spor"},
        {45, 45, "Filede Heyecan", "Lig karşılaşmaları ve saha röportajları.", "Spor"},
        {90, 50, "Avrupa Potaları", "Basketbol özetleri ve teknik analiz.", "Spor"},
        {140, 60, "Motor Sporları Özeti", "Haftanın yarışlarından öne çıkan anlar.", "Spor"},
    });

    registerChannel(QStringLiteral("RedBullTV.int"), QStringLiteral("Red Bull TV"), {
        {0, 45, "Red Bull Live Arena", "Ekstrem sporlar, motor sporları ve canlı etkinlikler.", "Spor"},
        {45, 45, "UCI Mountain Bike Özel", "Dünya Kupası etap özetleri ve sporcu portreleri.", "Spor"},
        {90, 50, "Drift & Rally Günlüğü", "Motor sporları belgesel ve yarış seçkisi.", "Spor"},
        {140, 60, "Macera Belgeseli", "Doğa, tırmanış ve açık hava maceraları.", "Spor"},
    });

    registerChannel(QStringLiteral("FIFAPlus.int"), QStringLiteral("FIFA+"), {
        {0, 45, "FIFA+ Maç Kuşağı", "Uluslararası futbol karşılaşmaları ve canlı yayınlar.", "Spor"},
        {45, 45, "Dünya Kupası Klasikleri", "Unutulmaz turnuva karşılaşmaları ve arşiv özetleri.", "Spor"},
        {90, 50, "FIFA+ Belgesel", "Futbol tarihi ve yıldız oyuncu hikâyeleri.", "Spor"},
        {140, 60, "Haftanın Golleri", "Dünya liglerinden seçme goller ve analizler.", "Spor"},
    });

    registerChannel(QStringLiteral("GSTV.tr"), QStringLiteral("GS TV"), {
        {0, 45, "GS TV Haber", "Galatasaray'dan günün gelişmeleri ve antrenman notları.", "Spor"},
        {45, 45, "Florya Günlüğü", "Futbol, basketbol ve voleybol branşlarından röportajlar.", "Spor"},
        {90, 50, "Maç Önü ve Analiz", "Karşılaşma değerlendirmeleri ve istatistikler.", "Spor"},
        {140, 60, "Tarihte Bugün GS", "Kulüp arşivinden unutulmaz maçlar.", "Spor"},
    });

    registerChannel(QStringLiteral("FBTV.tr"), QStringLiteral("FB TV"), {
        {0, 45, "FB TV Haber", "Fenerbahçe'den son dakika gelişmeleri ve canlı bağlantılar.", "Spor"},
        {45, 45, "Samandıra'dan Canlı", "Antrenman raporları ve oyuncu röportajları.", "Spor"},
        {90, 50, "Maç Analizi", "Futbol ve basketbol karşılaşmaları teknik değerlendirme.", "Spor"},
        {140, 60, "Sarı Lacivert Arşiv", "Unutulmaz maç özetleri ve belgeseller.", "Spor"},
    });

    registerChannel(QStringLiteral("BJKTV.tr"), QStringLiteral("BJK TV"), {
        {0, 45, "BJK TV Haber", "Beşiktaş'tan günün öne çıkan spor haberleri.", "Spor"},
        {45, 45, "Nevzat Demir Günlüğü", "Takım hazırlıkları, röportajlar ve branş haberleri.", "Spor"},
        {90, 50, "Kara Kartal Analiz", "Haftanın maç değerlendirmeleri ve stüdyo yorumları.", "Spor"},
        {140, 60, "Beşiktaş Arşivi", "Tarihi karşılaşmalar ve özel belgeseller.", "Spor"},
    });

    registerChannel(QStringLiteral("TayTV.tr"), QStringLiteral("Tay TV"), {
        {0, 45, "Yarış Gündemi", "Günün koşu programı, pist durumu ve son gelişmeler.", "Spor"},
        {45, 45, "Hipodromdan Canlı", "Canlı koşu bağlantıları ve uzman yorumları.", "Spor"},
        {90, 50, "Analiz ve İstatistik", "At yarışı derece, form ve mesafe analizleri.", "Spor"},
        {140, 60, "Günün Koşu Özeti", "Tamamlanan koşuların özet ve değerlendirmeleri.", "Spor"},
    });

    registerChannel(QStringLiteral("beINSPORTSTurkiye.tr"), QStringLiteral("beIN SPORTS Türkiye"), {
        {0, 45, "beIN SPORTS Haber Canlı", "Süper Lig, Avrupa ligleri ve canlı spor bülteni.", "Spor"},
        {45, 45, "Maç Önü ve Analiz", "Haftanın maç değerlendirmeleri ve istatistikler.", "Spor"},
        {90, 50, "Özetler Kuşağı", "Süper Lig ve Avrupa maç özetleri.", "Spor"},
        {140, 60, "Spor Gecesi", "Günün öne çıkan spor gelişmeleri.", "Spor"},
    });

    // --- Bilim ve Teknoloji (26-30) ---
    registerChannel(QStringLiteral("NASATV.us"), QStringLiteral("NASA TV"), {
        {0, 45, "NASA Live / ISS Yayını", "Uluslararası Uzay İstasyonu ve görev kontrol canlı yayını.", "Bilim ve Teknoloji"},
        {45, 45, "Artemis & Derin Uzay", "Ay, Mars ve derin uzay keşif görevleri bülteni.", "Bilim ve Teknoloji"},
        {90, 50, "James Webb Keşifleri", "Astrofizik, teleskop gözlemleri ve bilim brifingi.", "Bilim ve Teknoloji"},
        {140, 60, "NASA+ Belgesel Kuşağı", "Uzay mühendisliği ve Dünya gözlemi.", "Bilim ve Teknoloji"},
    });

    registerChannel(QStringLiteral("DWPlanetA.de"), QStringLiteral("DW Planet A"), {
        {0, 45, "DW Planet A & Tech", "İklim teknolojileri, enerji inovasyonu ve bilim dosyaları.", "Bilim ve Teknoloji"},
        {45, 45, "DW Tech & Innovation", "Yapay zekâ, mühendislik ve gelecek teknolojileri.", "Bilim ve Teknoloji"},
        {90, 50, "Sürdürülebilir Çözümler", "Temiz enerji ve çevre bilimi araştırmaları.", "Bilim ve Teknoloji"},
        {140, 60, "Bilim ve Dünya", "Küresel bilim haberleri ve derinlemesine analizler.", "Bilim ve Teknoloji"},
    });

    registerChannel(QStringLiteral("TeknoSeyir.tr"), QStringLiteral("TeknoSeyir"), {
        {0, 45, "Haftalık Gündem Değerlendirmesi", "Teknoloji, donanım, yazılım ve bilim gündemi.", "Bilim ve Teknoloji"},
        {45, 45, "Donanım İnceleme", "İşlemci, ekran kartı ve sistem performans testleri.", "Bilim ve Teknoloji"},
        {90, 50, "Oyun ve Yazılım Masası", "Linux, açık kaynak ve oyun teknolojileri.", "Bilim ve Teknoloji"},
        {140, 60, "TeknoSeyir Özel", "Derinlemesine teknik sohbetler.", "Bilim ve Teknoloji"},
    });

    registerChannel(QStringLiteral("HardwarePlus.tr"), QStringLiteral("Hardware Plus (HWP)"), {
        {0, 45, "HWP Cuma Raporu", "Haftanın teknoloji ve mobil gündemi değerlendirmesi.", "Bilim ve Teknoloji"},
        {45, 45, "Donanım & Mobil Test", "Akıllı telefon, dizüstü ve bileşen incelemeleri.", "Bilim ve Teknoloji"},
        {90, 50, "Canlı Soru-Cevap", "Sistem tavsiyeleri ve tüketici elektroniği sohbeti.", "Bilim ve Teknoloji"},
        {140, 60, "Teknoloji Dosyası", "Yeni nesil yonga setleri ve yapay zekâ ürünleri.", "Bilim ve Teknoloji"},
    });

    registerChannel(QStringLiteral("DonanimHaber.tr"), QStringLiteral("DonanımHaber"), {
        {0, 45, "DH Teknoloji Gündemi", "PC donanımı, yarı iletkenler ve güncel teknoloji haberleri.", "Bilim ve Teknoloji"},
        {45, 45, "Performans Laboratuvarı", "CPU/GPU kıyaslama ve teknik ölçüm incelemeleri.", "Bilim ve Teknoloji"},
        {90, 50, "Otomotiv ve İnovasyon", "Elektrikli araçlar ve yeni mühendislik çözümleri.", "Bilim ve Teknoloji"},
        {140, 60, "Editör Seçimi", "Öne çıkan teknoloji incelemeleri.", "Bilim ve Teknoloji"},
    });

    registerChannel(QStringLiteral("TRTBelgesel.tr"), QStringLiteral("TRT Belgesel"), {
        {0, 45, "Anadolu'nun Doğası", "Yaban hayatı ve coğrafya belgeseli.", "Belgesel"},
        {45, 50, "Bilim ve Keşif", "Mühendislik, doğa bilimleri ve tarih dosyaları.", "Belgesel"},
        {95, 45, "Tarihin İzinde", "Arkeoloji ve medeniyetler tarihi.", "Tarih"},
        {140, 60, "Ailenin Yeni Üyesi", "Dünya kültürleri ve insan öyküleri.", "Belgesel"},
    });

    registerChannel(QStringLiteral("DMAX.tr"), QStringLiteral("DMAX"), {
        {0, 45, "Tamirat Tadilat", "Klasik otomobil restorasyonu ve atölye serüveni.", "Belgesel"},
        {45, 50, "Altın Peşinde", "Zorlu doğa koşullarında madencilik ve ekip mücadelesi.", "Belgesel"},
        {95, 45, "Nasıl Yapılmış?", "Modern endüstri ve mühendislik üretim süreçleri.", "Bilim"},
        {140, 60, "Doğada Tek Başına", "Vahşi doğada hayatta kalma belgeseli.", "Belgesel"},
    });

    registerChannel(QStringLiteral("TRTCocuk.tr"), QStringLiteral("TRT Çocuk"), {
        {0, 40, "Rafadan Tayfa", "Mahalle dostluğu ve eğlenceli maceralar.", "Çocuk"},
        {40, 45, "Maysa ve Bulut", "Anadolu kültürü ve doğa sevgisi hikâyeleri.", "Çocuk"},
        {85, 45, "Bilge Çocuk Atölyesi", "Bilim, merak ve eğitici animasyon kuşağı.", "Çocuk"},
        {130, 50, "İbi ve Tosi", "Matematik ve keşif dolu macera.", "Çocuk"},
    });

    registerChannel(QStringLiteral("MinikaGO.tr"), QStringLiteral("MinikaGO"), {
        {0, 40, "Beyblade Burst", "Heyecan dolu turnuva ve dostluk mücadelesi.", "Çocuk"},
        {40, 45, "Maceracı Yüzgeçler", "Boğaz'ın derinliklerinde keşif ve eğlence.", "Çocuk"},
        {85, 45, "Dedektif Çetesi", "Gizemleri çözen genç arkadaşların serüveni.", "Çocuk"},
        {130, 50, "Süper Kanatlar Özel", "Dünyayı gezen uçak kahramanların görevleri.", "Çocuk"},
    });

    registerChannel(QStringLiteral("MinikaCocuk.tr"), QStringLiteral("MinikaÇOCUK"), {
        {0, 40, "Neşeli Dünyam", "Okul öncesi eğitici oyun ve şarkı kuşağı.", "Çocuk"},
        {40, 45, "Masha ve Koca Ayı", "Ormanda eğlenceli dostluk hikâyeleri.", "Çocuk"},
        {85, 45, "Pırıl ve Arkadaşları", "Sayılar, renkler ve keşif dolu maceralar.", "Çocuk"},
        {130, 50, "Küçük Kaşifler", "Hayvanlar ve doğa hakkında eğlenceli bilgiler.", "Çocuk"},
    });

    // --- Müzik (36-40) ---
    registerChannel(QStringLiteral("PowerTurkTV.tr"), QStringLiteral("PowerTürk TV"), {
        {0, 45, "PowerTürk 40xPop", "Türkiye'nin en çok dinlenen güncel Türkçe pop klipleri.", "Müzik"},
        {45, 45, "Taptaze", "Yeni çıkan yerli albümler ve ilk kez yayınlanan klipler.", "Müzik"},
        {90, 50, "PowerTürk Akustik", "Stüdyo canlı performans ve akustik seçkiler.", "Müzik"},
        {140, 60, "Gece Kuşağı Müzik", "Kesintisiz Türkçe pop ve slow hitler.", "Müzik"},
    });

    registerChannel(QStringLiteral("PowerTV.tr"), QStringLiteral("Power TV"), {
        {0, 45, "Power Global Hits", "Dünya listelerinin zirvesindeki uluslararası hit klipler.", "Müzik"},
        {45, 45, "Power Dance", "Elektronik ve dans müziği klip seçkisi.", "Müzik"},
        {90, 50, "Power Top 40", "Haftanın en popüler yabancı şarkıları.", "Müzik"},
        {140, 60, "Power Night Mix", "Gece kuşağı yabancı müzik akışı.", "Müzik"},
    });

    registerChannel(QStringLiteral("KralPopTV.tr"), QStringLiteral("Kral Pop TV"), {
        {0, 45, "Kral Pop Top 20", "Türkiye'nin en sevilen popüler müzik listesi.", "Müzik"},
        {45, 45, "Kral Pop Yeni Klipler", "Haftanın yeni çıkan yerli video klipleri.", "Müzik"},
        {90, 50, "Kral Pop Akustik", "Özel konser ve stüdyo kayıtları.", "Müzik"},
        {140, 60, "Kral Pop Gece", "Kesintisiz Türkçe pop müzik yayını.", "Müzik"},
    });

    registerChannel(QStringLiteral("Number1TurkTV.tr"), QStringLiteral("Number1 Türk TV"), {
        {0, 45, "NR1 Türk Top 40", "En yeni Türkçe pop ve alternatif müzik klipleri.", "Müzik"},
        {45, 45, "NR1 Türk Hit", "Günün öne çıkan yerli şarkıları.", "Müzik"},
        {90, 50, "NR1 Türk Slow", "Duygusal ve akustik Türkçe müzik seçkisi.", "Müzik"},
        {140, 60, "NR1 Türk Gece", "Kesintisiz yerli klip yayını.", "Müzik"},
    });

    registerChannel(QStringLiteral("Number1TV.tr"), QStringLiteral("Number1 TV"), {
        {0, 45, "NR1 World Top 40", "Uluslararası müzik listelerinden en hit klipler.", "Müzik"},
        {45, 45, "NR1 Dance & Club", "Ritim dolu dans ve elektronik müzik kuşağı.", "Müzik"},
        {90, 50, "NR1 New Releases", "Dünya müziğinden yeni çıkan video klipler.", "Müzik"},
        {140, 60, "NR1 Night Hits", "Kesintisiz yabancı müzik yayını.", "Müzik"},
    });

    registerChannel(QStringLiteral("TRT2.tr"), QStringLiteral("TRT 2"), {
        {0, 45, "Kültür Sanat Gündemi", "Sergiler, tiyatro ve edebiyat dünyasından haberler.", "Kültür"},
        {45, 50, "Film Önü ve Sinema", "Dünya sinemasından seçkin yapım ve eleştiri.", "Sinema"},
        {95, 55, "Tarih Söyleşileri", "Medeniyet, mimari ve sanat tarihi üzerine sohbet.", "Kültür"},
        {150, 60, "Klasik Müzik Konseri", "Senfoni orkestrası seçme kayıtları.", "Müzik"},
    });

    // --- Yayın Gruplarındaki Diğer TV Kanalları ---
    registerChannel(QStringLiteral("TRTMuzik.tr"), QStringLiteral("TRT Müzik"), {
        {0, 45, "Akşam Sefası", "Türk sanat müziği ve seçkin fasıl eserleri.", "Müzik"},
        {45, 45, "Yıldızlar Altında", "Anadolu'nun ezgileri ve canlı performanslar.", "Müzik"},
        {90, 50, "Müzik Şöleni", "Türk halk ve pop müziğinden seçkiler.", "Müzik"},
        {140, 60, "Gece Müziği", "Kesintisiz klasik ve modern eserler.", "Müzik"},
    });

    registerChannel(QStringLiteral("TRTTurk.tr"), QStringLiteral("TRT Türk"), {
        {0, 45, "TRT Türk Ana Haber", "Yurt dışı Türk toplumu ve Türkiye'den güncel haberler.", "Haber"},
        {45, 45, "Avrupa Gündemi", "Kültür, ekonomi ve diaspora dosyaları.", "Kültür"},
        {90, 50, "Anadolu'dan Esintiler", "Gezi ve kültür belgeseli.", "Gezi"},
        {140, 60, "Gece Bülteni", "Günün öne çıkan başlıkları.", "Haber"},
    });

    registerChannel(QStringLiteral("TRTAvaz.tr"), QStringLiteral("TRT Avaz"), {
        {0, 45, "Avrasya Gündemi", "Türk dünyasından güncel haberler ve bağlantılar.", "Haber"},
        {45, 45, "Ortak Kültür", "Orta Asya ve Balkanlar kültür belgeseli.", "Kültür"},
        {90, 50, "Türk Dünyasından Ezgiler", "Geleneksel müzik ve sanat programı.", "Müzik"},
        {140, 60, "Avaz Gece", "Günün kültür ve haber özeti.", "Kültür"},
    });

    registerChannel(QStringLiteral("TRTWorld.tr"), QStringLiteral("TRT World"), {
        {0, 40, "TRT World News", "Global headlines and live international reports.", "Haber"},
        {40, 45, "The Newsmakers", "In-depth interviews and geopolitical analysis.", "Tartışma"},
        {85, 50, "Across the Balkans", "Regional documentary and field journalism.", "Belgesel"},
        {135, 60, "World News Tonight", "Comprehensive international news roundup.", "Haber"},
    });

    registerChannel(QStringLiteral("TRTEBA.tr"), QStringLiteral("TRT EBA"), {
        {0, 45, "Bilim ve Keşif Kuşağı", "Öğrenciler için deneysel bilim ve teknoloji.", "Eğitim"},
        {45, 45, "Eğitim ve Kültür", "Tarih, coğrafya ve genel kültür anlatımları.", "Eğitim"},
        {90, 50, "Dijital Okuryazarlık", "Kodlama, bilişim ve güvenli internet.", "Eğitim"},
        {140, 60, "Belgesel Kuşağı", "Doğa ve bilim belgeselleri.", "Belgesel"},
    });

    registerChannel(QStringLiteral("ASpor.tr"), QStringLiteral("A Spor"), {
        {0, 45, "Spor Ajansı", "Transfer gelişmeleri ve günün spor başlıkları.", "Spor"},
        {45, 50, "Takım Oyunu", "Süper Lig ve Avrupa maç analizleri.", "Spor"},
        {95, 55, "90+1", "Stüdyo yorumları ve maç özetleri.", "Spor"},
        {150, 60, "Son Sayfa", "Gece spor gündemi ve yarının programı.", "Spor"},
    });

    registerChannel(QStringLiteral("APara.tr"), QStringLiteral("A Para"), {
        {0, 40, "Piyasa Ekranı", "Borsa İstanbul, döviz ve küresel emtia verileri.", "Ekonomi"},
        {40, 45, "Ekonomi Gündemi", "Finans, bankacılık ve reel sektör analizleri.", "Ekonomi"},
        {85, 50, "Yatırım Rehberi", "Uzman konuklarla portföy ve piyasa değerlendirmesi.", "Ekonomi"},
        {135, 60, "Küresel Piyasalar", "ABD ve Avrupa borsaları kapanış özeti.", "Ekonomi"},
    });

    registerChannel(QStringLiteral("ANews.tr"), QStringLiteral("A News"), {
        {0, 40, "A News Live", "Breaking international news and live updates.", "Haber"},
        {40, 45, "World View", "Diplomacy, energy, and global affairs.", "Tartışma"},
        {85, 50, "Business & Tech", "Global markets and technology briefing.", "Ekonomi"},
        {135, 60, "Night Edition", "International headlines and analysis.", "Haber"},
    });

    registerChannel(QStringLiteral("TLC.tr"), QStringLiteral("TLC"), {
        {0, 45, "Ağır Yaşamlar", "Gerçek yaşam öyküleri ve dönüşüm belgeseli.", "Yaşam"},
        {45, 50, "Ev Avcıları", "Mimari, dekorasyon ve yaşam alanları.", "Yaşam"},
        {95, 55, "Pastacılar Kralı", "Yaratıcı mutfak ve tasarım yarışması.", "Yaşam"},
        {150, 60, "Sıra Dışı Hayatlar", "Gece kuşağı yaşam belgeseli.", "Belgesel"},
    });

    registerChannel(QStringLiteral("EuroStar.tr"), QStringLiteral("Euro Star"), {
        {0, 45, "Star Haber", "Türkiye ve Avrupa gündeminden günün öne çıkan başlıkları.", "Haber"},
        {45, 50, "Avrupa'dan Yaşam", "Yurt dışı Türk toplumu, kültür ve yaşam programı.", "Yaşam"},
        {95, 55, "Euro Star Dizi Kuşağı", "Sevilen yerli dizilerin Avrupa özel bölümü.", "Dizi"},
        {150, 60, "Gece Sineması", "Türk sinemasından seçkin yapımlar.", "Sinema"},
    });

    registerChannel(QStringLiteral("Teve2.tr"), QStringLiteral("Teve2"), {
        {0, 45, "Kelime Oyunu", "Klasik Türkçe kelime ve bilgi yarışması.", "Yarışma"},
        {45, 50, "Çok Gezenti", "Dünya şehirleri ve kültür gezileri.", "Gezi"},
        {95, 55, "Teve2 Sinema Kuşağı", "Yerli ve yabancı seçme sinema.", "Sinema"},
        {150, 60, "Gece Dizisi", "Arşivden sevilen yerli dizi bölümü.", "Dizi"},
    });

    registerChannel(QStringLiteral("DreamTurk.tr"), QStringLiteral("Dream Türk"), {
        {0, 45, "Dream Türk Top 40", "En güncel Türkçe pop ve rock klipleri.", "Müzik"},
        {45, 45, "50 Fifty", "Müzik dünyasından haberler ve röportajlar.", "Müzik"},
        {90, 50, "Akustik Sahne", "Yerli sanatçılardan canlı stüdyo kayıtları.", "Müzik"},
        {140, 60, "Dream Gece", "Kesintisiz Türkçe müzik yayını.", "Müzik"},
    });

    registerChannel(QStringLiteral("BloombergHT.tr"), QStringLiteral("Bloomberg HT"), {
        {0, 40, "Piyasa Hattı", "Canlı borsa, faiz ve döviz piyasaları.", "Ekonomi"},
        {40, 45, "Yatırım Kulübü", "Ekonomistler ve fon yöneticileriyle analiz.", "Ekonomi"},
        {85, 50, "Küresel Piyasalar", "Wall Street ve Avrupa piyasaları özeti.", "Ekonomi"},
        {135, 60, "HT Ekonomi Gece", "Günün finans ve iş dünyası özeti.", "Ekonomi"},
    });

    registerChannel(QStringLiteral("360TV.tr"), QStringLiteral("360 TV"), {
        {0, 45, "360 Ana Haber", "Günün sıcak gelişmeleri ve yaşam haberleri.", "Haber"},
        {45, 50, "Ben Bilirim", "Genel kültür ve bilgi yarışması.", "Yarışma"},
        {95, 55, "Tarihin İzinde", "Kültür, tarih ve belgesel kuşağı.", "Belgesel"},
        {150, 60, "360 Sinema", "Gece kuşağı sinema filmi.", "Sinema"},
    });

    registerChannel(QStringLiteral("TGRTBelgesel.tr"), QStringLiteral("TGRT Belgesel"), {
        {0, 45, "Doğa ve Yaban Hayatı", "Dünyanın dört bir yanından yaban hayatı.", "Belgesel"},
        {45, 50, "Tarih Atlası", "Anadolu ve dünya medeniyetleri belgeseli.", "Belgesel"},
        {95, 55, "Bilim ve Keşif", "Uzay, mühendislik ve teknoloji belgeselleri.", "Belgesel"},
        {150, 60, "Gece Belgeseli", "Seçkin coğrafya ve kültür yapımları.", "Belgesel"},
    });

    registerChannel(QStringLiteral("EuroD.tr"), QStringLiteral("Euro D"), {
        {0, 45, "Kanal D Ana Haber", "Türkiye ve Avrupa'dan günün öne çıkan başlıkları.", "Haber"},
        {45, 50, "Arka Sokaklar", "Polisiye aksiyon dizi kuşağı Avrupa yayını.", "Dizi"},
        {95, 55, "Euro D Dizi Kuşağı", "Sevilen yerli dizilerin özel bölümleri.", "Dizi"},
        {150, 60, "Euro D Sinema", "Gecenin seçme sinema kuşağı.", "Sinema"},
    });

    registerChannel(QStringLiteral("HTSpor.tr"), QStringLiteral("HT Spor"), {
        {0, 45, "HT Spor Gündemi", "Süper Lig, Avrupa ligleri ve son dakika spor haberleri.", "Spor"},
        {45, 50, "Maç Analizi ve Stüdyo", "Uzman yorumcularla haftanın karşılaşmaları.", "Spor"},
        {95, 55, "Transfer ve Futbol Dosyası", "Güncel transfer haberleri ve teknik analiz.", "Spor"},
        {150, 60, "HT Spor Gece", "Günün spor özeti ve maç istatistikleri.", "Spor"},
    });

    registerChannel(QStringLiteral("ShowTurk.tr"), QStringLiteral("Show Türk"), {
        {0, 45, "Show Ana Haber", "Türkiye ve Avrupa'dan günün sıcak gelişmeleri.", "Haber"},
        {45, 50, "Avrupa'da Yaşam", "Yurt dışı Türk toplumu, kültür ve ekonomi dosyaları.", "Yaşam"},
        {95, 55, "Show Türk Dizi Kuşağı", "Sevilen yerli dizilerin özel bölümleri.", "Dizi"},
        {150, 60, "Gece Sineması", "Türk sinemasından seçkin yapımlar.", "Sinema"},
    });

    registerChannel(QStringLiteral("ShowMax.tr"), QStringLiteral("Show Max"), {
        {0, 45, "Güldür Güldür Show Özel", "Komedi ve sahne skeçlerinden seçme bölümler.", "Eğlence"},
        {45, 50, "Efsane Dizi Kuşağı", "Show TV arşivinden unutulmaz yerli diziler.", "Dizi"},
        {95, 55, "Show Max Drama", "Aksiyon ve dram dizisi özel bölümü.", "Dizi"},
        {150, 60, "Gece Eğlencesi", "Kesintisiz dizi ve eğlence kuşağı.", "Eğlence"},
    });

    registerChannel(QStringLiteral("ATVAvrupa.tr"), QStringLiteral("ATV Avrupa"), {
        {0, 45, "ATV Ana Haber", "Türkiye ve Avrupa'dan günün öne çıkan başlıkları.", "Haber"},
        {45, 50, "Kim Milyoner Olmak İster?", "Bilgi ve genel kültür yarışması Avrupa yayını.", "Yarışma"},
        {95, 55, "ATV Avrupa Dizi Kuşağı", "Sevilen yerli dizilerin özel bölümleri.", "Dizi"},
        {150, 60, "Gece Kuşağı", "Kültür, yaşam ve sinema seçkisi.", "Yaşam"},
    });

    registerChannel(QStringLiteral("VAVTV.tr"), QStringLiteral("VAV TV"), {
        {0, 45, "Kur'an-ı Kerim ve Meal", "Seçkin hafızlardan tilavet ve tefsir sohbeti.", "Kültür"},
        {45, 50, "İslam Medeniyeti ve Tarih", "Tarih, edebiyat ve kültür-sanat söyleşileri.", "Kültür"},
        {95, 55, "Gönül Coğrafyamız", "Anadolu ve İslam dünyasından kültür belgeselleri.", "Belgesel"},
        {150, 60, "VAV Gece Kuşağı", "Tasavvuf musikisi ve manevi sohbetler.", "Kültür"},
    });

    registerChannel(QStringLiteral("TV4.tr"), QStringLiteral("TV4"), {
        {0, 45, "Aile ve Yaşam Kuşağı", "Kültür, sağlık ve aile yaşamı programları.", "Yaşam"},
        {45, 50, "TV4 Belgesel Seçkisi", "Doğa, tarih ve gezi belgeselleri.", "Belgesel"},
        {95, 55, "TV4 Sinema", "Ailece izlenebilecek seçkin sinema kuşağı.", "Sinema"},
        {150, 60, "Gece Kuşağı", "Kültür ve söyleşi programı.", "Kültür"},
    });

    // --- Radyo Kanalları Yayın Akışları (2 Saatlik Pencere) ---
    registerChannel(QStringLiteral("JoyTurk.tr"), QStringLiteral("Joy Türk"), {
        {0, 60, "Joy Türk Akşam Kuşağı", "En sevilen Türkçe slow ve akustik şarkılar.", "Radyo"},
        {60, 60, "Joy Türk Gece", "Kesintisiz yumuşak Türkçe müzik seçkisi.", "Radyo"},
        {120, 60, "Joy Türk Slow Hits", "Gece yarısı seçme Türkçe klasikler.", "Radyo"},
    });

    registerChannel(QStringLiteral("SuperFM.tr"), QStringLiteral("Süper FM"), {
        {0, 60, "Süper FM Hit Kuşağı", "Türkiye'nin en çok dinlenen pop hitleri.", "Radyo"},
        {60, 60, "Süper Top 20", "Haftanın zirvedeki Türkçe pop şarkıları.", "Radyo"},
        {120, 60, "Süper Gece Mix", "Kesintisiz yüksek tempolu müzik.", "Radyo"},
    });

    registerChannel(QStringLiteral("PopTR.tr"), QStringLiteral("Pop TR"), {
        {0, 60, "Pop TR Yeni Çıkanlar", "Güncel Türkçe pop listeleri.", "Radyo"},
        {60, 60, "Pop TR Kesintisiz", "Günün en popüler yerli parçaları.", "Radyo"},
        {120, 60, "Pop TR Gece Akışı", "Seçme Türkçe pop seçkisi.", "Radyo"},
    });

    registerChannel(QStringLiteral("MydonoseTurk.tr"), QStringLiteral("Mydonose Türk"), {
        {0, 60, "Mydonose Türk Hit", "Dinamik Türkçe pop ve dans remixleri.", "Radyo"},
        {60, 60, "Mydonose Club TR", "Yerli dans ve elektronik ritimler.", "Radyo"},
        {120, 60, "Mydonose Gece", "Kesintisiz Türkçe hit müzik.", "Radyo"},
    });

    registerChannel(QStringLiteral("RadioMydonose.tr"), QStringLiteral("Radio Mydonose"), {
        {0, 60, "Mydonose Global Hits", "Dünya listelerinin en popüler yabancı şarkıları.", "Radyo"},
        {60, 60, "Mydonose Dance Mix", "Elektronik ve dans müziği seçkisi.", "Radyo"},
        {120, 60, "Mydonose Night", "Kesintisiz uluslararası hit akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("DanceHits.tr"), QStringLiteral("Dance Hits"), {
        {0, 60, "Dance Hits Non-Stop", "Yüksek tempolu dans ve house parçaları.", "Radyo"},
        {60, 60, "Club Energy", "DJ setleri ve elektronik hitler.", "Radyo"},
        {120, 60, "Late Night Dance", "Gece kuşağı dans müziği.", "Radyo"},
    });

    registerChannel(QStringLiteral("AlemFM.tr"), QStringLiteral("Alem FM"), {
        {0, 60, "Alem FM Canlı Yayın", "Sohbet, gündem ve Türkçe pop müzik.", "Radyo"},
        {60, 60, "Alem Top 30", "En çok istek alan yerli şarkılar.", "Radyo"},
        {120, 60, "Alem Gece", "Kesintisiz Türkçe müzik kuşağı.", "Radyo"},
    });

    registerChannel(QStringLiteral("RadyoViva.tr"), QStringLiteral("Radyo Viva"), {
        {0, 60, "Radyo Viva Türkçe Müzik", "Türkçe pop ve nostalji seçkisi.", "Radyo"},
        {60, 60, "Viva Akşam Kuşağı", "Günün öne çıkan şarkıları.", "Radyo"},
        {120, 60, "Viva Gece", "Kesintisiz yerli müzik yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("PalStation.tr"), QStringLiteral("Pal Station"), {
        {0, 60, "Pal Station Top 40", "Yabancı hit müzik ve dans listeleri.", "Radyo"},
        {60, 60, "Pal Station Mix", "Kesintisiz uluslararası pop & R&B.", "Radyo"},
        {120, 60, "Pal Station Night", "Gece kuşağı yabancı hitler.", "Radyo"},
    });

    registerChannel(QStringLiteral("PalFM.tr"), QStringLiteral("Pal FM"), {
        {0, 60, "Pal FM Türkçe Pop", "Günün en sevilen Türkçe şarkıları.", "Radyo"},
        {60, 60, "Pal FM İstek Saati", "Dinleyici seçkileri ve hit parçalar.", "Radyo"},
        {120, 60, "Pal FM Gece", "Kesintisiz Türkçe müzik.", "Radyo"},
    });

    registerChannel(QStringLiteral("PalNostalji.tr"), QStringLiteral("Pal Nostalji"), {
        {0, 60, "80'ler & 90'lar Türkçe", "Unutulmayan klasik Türkçe pop eserleri.", "Radyo"},
        {60, 60, "Nostalji Kuşağı", "Geçmişten günümüze efsane şarkılar.", "Radyo"},
        {120, 60, "Gece Nostaljisi", "Kesintisiz nostaljik seçkiler.", "Radyo"},
    });

    registerChannel(QStringLiteral("MetroFM.tr"), QStringLiteral("Metro FM"), {
        {0, 60, "Metro FM Top 40", "Dünya listelerinin zirvesindeki yabancı hitler.", "Radyo"},
        {60, 60, "Metro FM Drive Time", "Yüksek enerjili yabancı pop ve dans.", "Radyo"},
        {120, 60, "Metro FM Night Mix", "Kesintisiz uluslararası hit akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("VirginRadioTR.tr"), QStringLiteral("Virgin Radio Türkiye"), {
        {0, 60, "Virgin Radio Hits", "Modern pop, indie ve dans seçkisi.", "Radyo"},
        {60, 60, "Virgin Radio Live Mix", "Haftanın en yeni yabancı şarkıları.", "Radyo"},
        {120, 60, "Virgin Night Session", "Gece kuşağı uluslararası müzik.", "Radyo"},
    });

    registerChannel(QStringLiteral("JoyFM.tr"), QStringLiteral("Joy FM"), {
        {0, 60, "Joy FM Lounge & Soft", "Yabancı slow, caz ve akustik seçkiler.", "Radyo"},
        {60, 60, "Joy FM Classics", "Zamansız uluslararası soft rock klasikleri.", "Radyo"},
        {120, 60, "Joy FM Midnight", "Huzurlu gece müziği akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("JoyTurkAkustik.tr"), QStringLiteral("Joy Türk Akustik"), {
        {0, 60, "Akustik Performanslar", "Yerli sanatçılardan canlı akustik kayıtlar.", "Radyo"},
        {60, 60, "Unplugged Türkçe", "Sade ve doğal enstrümantal düzenlemeler.", "Radyo"},
        {120, 60, "Gece Akustik", "Kesintisiz Türkçe akustik seçkiler.", "Radyo"},
    });

    registerChannel(QStringLiteral("JoyTurkRock.tr"), QStringLiteral("Joy Türk Rock"), {
        {0, 60, "Türkçe Rock Klasikleri", "Anadolu rock ve modern Türkçe rock hitleri.", "Radyo"},
        {60, 60, "Alternatif Sahne", "Yeni nesil yerli rock grupları.", "Radyo"},
        {120, 60, "Rock Gece Kuşağı", "Kesintisiz Türkçe rock yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("PalDoga.tr"), QStringLiteral("Pal Doğa"), {
        {0, 60, "Anadolu'dan Türküler", "Seçkin Türk halk müziği eserleri.", "Radyo"},
        {60, 60, "Yörelerimizden Ezgiler", "Geleneksel bağlama ve halk ezgileri.", "Radyo"},
        {120, 60, "Gece Türküleri", "Kesintisiz halk müziği yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("PalSlow.tr"), QStringLiteral("Pal Slow"), {
        {0, 60, "Pal Slow Akşam", "Duygusal Türkçe slow şarkılar.", "Radyo"},
        {60, 60, "Aşk Şarkıları Kuşağı", "Seçkin yerli slow klasikler.", "Radyo"},
        {120, 60, "Pal Slow Gece", "Kesintisiz sakin müzik akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("LigRadyo.tr"), QStringLiteral("Lig Radyo"), {
        {0, 60, "Spor Gündemi Canlı", "Süper Lig, transfer ve canlı maç analizleri.", "Spor"},
        {60, 60, "Stüdyo Futbol", "Uzman yorumcularla günün spor başlıkları.", "Spor"},
        {120, 60, "Gece Spor Bülteni", "Avrupa futbolu ve günün özeti.", "Spor"},
    });

    registerChannel(QStringLiteral("TRTFM.tr"), QStringLiteral("TRT FM"), {
        {0, 60, "TRT FM Akşam Kuşağı", "Türkçe pop, sohbet ve güncel müzik.", "Radyo"},
        {60, 60, "Gecenin İçinden", "Kültür, edebiyat ve seçkin yerli şarkılar.", "Radyo"},
        {120, 60, "TRT FM Gece Yolculuğu", "Kesintisiz Türkçe müzik ve kısa haberler.", "Radyo"},
    });

    registerChannel(QStringLiteral("TRTRadyo1.tr"), QStringLiteral("TRT Radyo 1"), {
        {0, 60, "Haber ve Gündem", "Saat başı haber bülteni ve kültür-sanat.", "Haber"},
        {60, 60, "Hayatın İçinden", "Bilim, eğitim ve toplum programları.", "Kültür"},
        {120, 60, "Gece Haberleri", "Günün kapsamlı haber özeti.", "Haber"},
    });

    registerChannel(QStringLiteral("TRTRadyo3.tr"), QStringLiteral("TRT Radyo 3"), {
        {0, 60, "Klasik Müzik Akşamı", "Senfoni, oda müziği ve opera seçkileri.", "Müzik"},
        {60, 60, "Caz ve Dünya Müziği", "Seçkin caz albümleri ve konser kayıtları.", "Müzik"},
        {120, 60, "Gece Konseri", "Çok sesli klasik müzik yayını.", "Müzik"},
    });

    registerChannel(QStringLiteral("TRTNagme.tr"), QStringLiteral("TRT Nağme"), {
        {0, 60, "Türk Sanat Müziği", "Klasik fasıl ve seçkin makam eserleri.", "Müzik"},
        {60, 60, "Nağmelerle Akşam", "TRT arşivinden unutulmaz kayıtlar.", "Müzik"},
        {120, 60, "Gece Faslı", "Kesintisiz Türk sanat müziği.", "Müzik"},
    });

    registerChannel(QStringLiteral("TRTTurku.tr"), QStringLiteral("TRT Türkü"), {
        {0, 60, "Yurttan Sesler", "Anadolu'nun her yöresinden derleme türküler.", "Müzik"},
        {60, 60, "Türkü Diyarı", "TRT halk müziği sanatçılarından seçkiler.", "Müzik"},
        {120, 60, "Gece Türküleri", "Kesintisiz Türk halk müziği.", "Müzik"},
    });

    registerChannel(QStringLiteral("KralFM.tr"), QStringLiteral("Kral FM"), {
        {0, 60, "Kral FM Canlı Yayın", "En sevilen arabesk ve fantezi şarkılar.", "Radyo"},
        {60, 60, "Kral İstek Saati", "Dinleyici seçkileri ve klasikler.", "Radyo"},
        {120, 60, "Kral Gece", "Kesintisiz müzik yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("KralPopRadyo.tr"), QStringLiteral("Kral Pop Radyo"), {
        {0, 60, "Kral Pop Top 20", "Türkiye'nin en popüler Türkçe pop listesi.", "Radyo"},
        {60, 60, "Kral Pop Hit", "Günün en çok çalınan yerli şarkıları.", "Radyo"},
        {120, 60, "Kral Pop Gece", "Kesintisiz Türkçe pop yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("NTVRadyo.tr"), QStringLiteral("NTV Radyo"), {
        {0, 60, "NTV Radyo Haber Kuşağı", "Saat başı haber bülteni, ekonomi ve güncel yorumlar.", "Haber"},
        {60, 60, "Kültür ve Sanat Ajandası", "Kitap, sinema, müzik ve söyleşi programları.", "Kültür"},
        {120, 60, "NTV Radyo Gece", "Günün özeti ve kaliteli müzik seçkisi.", "Radyo"},
    });

    registerChannel(QStringLiteral("RadyoEksen.tr"), QStringLiteral("Radyo Eksen"), {
        {0, 60, "Eksen Alternatif", "Indie, alternatif rock ve bağımsız müzik seçkisi.", "Radyo"},
        {60, 60, "Eksen Live & Rock", "Dünya rock sahnesinden güncel ve klasik parçalar.", "Radyo"},
        {120, 60, "Eksen Gece", "Kesintisiz alternatif ve elektronik müzik.", "Radyo"},
    });

    registerChannel(QStringLiteral("RadyoVoyage.tr"), QStringLiteral("Radyo Voyage"), {
        {0, 60, "Voyage World & Lounge", "Dünya müziği, caz ve new age seçkileri.", "Radyo"},
        {60, 60, "Enstrümantal Yolculuk", "Sakin ve atmosferik enstrümantal eserler.", "Radyo"},
        {120, 60, "Voyage Midnight", "Kesintisiz gece dinlenme müziği akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("RadyoD.tr"), QStringLiteral("Radyo D"), {
        {0, 60, "Radyo D Türkçe Pop", "En sevilen güncel Türkçe pop ve hit şarkılar.", "Radyo"},
        {60, 60, "Radyo D Top 40", "Haftanın en çok dinlenen yerli listesi.", "Radyo"},
        {120, 60, "Radyo D Gece", "Kesintisiz Türkçe müzik yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("CNNTurkRadyo.tr"), QStringLiteral("CNN Türk Radyo"), {
        {0, 60, "CNN Türk Radyo Haber", "Saat başı haber bülteni ve canlı bağlantılar.", "Haber"},
        {60, 60, "Ekonomi ve Gündem", "Piyasalar, siyaset ve uzman yorumları.", "Ekonomi"},
        {120, 60, "CNN Türk Gece Bülteni", "Günün kapsamlı haber ve spor özeti.", "Haber"},
    });

    registerChannel(QStringLiteral("HaberturkRadyo.tr"), QStringLiteral("Habertürk Radyo"), {
        {0, 60, "Habertürk Radyo Gündem", "Anlık haber akışı, siyaset ve dosya başlıkları.", "Haber"},
        {60, 60, "Dünya ve Ekonomi", "Küresel gelişmeler, piyasa yorumları ve analizler.", "Haber"},
        {120, 60, "Habertürk Gece Yayını", "Günün özeti ve kültür-tarih sohbetleri.", "Haber"},
    });

    registerChannel(QStringLiteral("BloombergHTRadyo.tr"), QStringLiteral("Bloomberg HT Radyo"), {
        {0, 60, "Piyasa ve Finans Hattı", "Borsa İstanbul, döviz, faiz ve emtia analizleri.", "Ekonomi"},
        {60, 60, "İş Dünyası ve Yatırım", "Reel sektör, girişimcilik ve portföy stratejileri.", "Ekonomi"},
        {120, 60, "Küresel Piyasalar Gece", "ABD ve Avrupa piyasaları kapanış değerlendirmesi.", "Ekonomi"},
    });

    registerChannel(QStringLiteral("RadyoTurkuvaz.tr"), QStringLiteral("Radyo Turkuvaz"), {
        {0, 60, "Radyo Turkuvaz Türkçe Pop", "Türkiye'nin en çok dinlenen güncel Türkçe pop hitleri.", "Radyo"},
        {60, 60, "Turkuvaz Top 20", "Haftanın zirvedeki yerli şarkıları ve sohbet.", "Radyo"},
        {120, 60, "Turkuvaz Gece Kuşağı", "Kesintisiz Türkçe müzik yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("AHaberRadyo.tr"), QStringLiteral("A Haber Radyo"), {
        {0, 60, "A Haber Radyo Canlı", "Anlık haber bülteni ve canlı saha bağlantıları.", "Haber"},
        {60, 60, "Gündem ve Analiz", "Siyaset, diplomasi ve ekonomi değerlendirmeleri.", "Haber"},
        {120, 60, "Gece Bülteni", "Günün özeti ve yarının başlıkları.", "Haber"},
    });

    registerChannel(QStringLiteral("ASporRadyo.tr"), QStringLiteral("A Spor Radyo"), {
        {0, 60, "A Spor Radyo Canlı", "Süper Lig, transfer ve canlı maç anlatımları.", "Spor"},
        {60, 60, "Stüdyo Spor", "Uzman yorumcularla günün spor gündemi.", "Spor"},
        {120, 60, "Gece Spor Bülteni", "Avrupa futbolu ve maç özetleri.", "Spor"},
    });

    registerChannel(QStringLiteral("AParaRadyo.tr"), QStringLiteral("A Para Radyo"), {
        {0, 60, "Piyasa ve Borsa Hattı", "Borsa İstanbul, döviz ve emtia gelişmeleri.", "Ekonomi"},
        {60, 60, "Ekonomi Gündemi", "Finans, reel sektör ve yatırım analizleri.", "Ekonomi"},
        {120, 60, "Küresel Piyasalar", "Uluslararası borsa kapanış özeti.", "Ekonomi"},
    });

    registerChannel(QStringLiteral("ANewsRadio.tr"), QStringLiteral("A News Radio"), {
        {0, 60, "A News Radio Live", "Breaking international headlines and analysis.", "Haber"},
        {60, 60, "Global Briefing", "Diplomacy, business, and world affairs.", "Haber"},
        {120, 60, "World Night Edition", "Comprehensive international news roundup.", "Haber"},
    });

    registerChannel(QStringLiteral("VAVRadyo.tr"), QStringLiteral("VAV Radyo"), {
        {0, 60, "Kur'an-ı Kerim Tilaveti", "Seçkin hafızlardan kesintisiz tilavet ve meal.", "Kültür"},
        {60, 60, "Kültür ve Maneviyat", "Tarih, edebiyat ve sohbet programları.", "Kültür"},
        {120, 60, "Gece Tilaveti", "Huzurlu gece kuşağı yayını.", "Kültür"},
    });

    registerChannel(QStringLiteral("TurkuvazRomantik.tr"), QStringLiteral("Turkuvaz Romantik"), {
        {0, 60, "Romantik Türkçe Slow", "En sevilen duygusal ve akustik yerli şarkılar.", "Radyo"},
        {60, 60, "Aşk Şarkıları", "Zamansız Türkçe slow klasikler.", "Radyo"},
        {120, 60, "Gece Slow", "Kesintisiz romantik müzik akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("TurkuvazNostalji.tr"), QStringLiteral("Turkuvaz Nostalji"), {
        {0, 60, "Zamansız Klasikler", "70'ler, 80'ler ve 90'lardan unutulmaz şarkılar.", "Radyo"},
        {60, 60, "Nostalji Kuşağı", "Türkçe pop tarihinin efsane kayıtları.", "Radyo"},
        {120, 60, "Gece Nostaljisi", "Kesintisiz nostaljik müzik yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("TurkuvazEfsane.tr"), QStringLiteral("Turkuvaz Efsane"), {
        {0, 60, "Müziğin Efsaneleri", "Usta sanatçılardan unutulmaz arabesk ve fantezi eserler.", "Radyo"},
        {60, 60, "Efsane Şarkılar", "Yıllara meydan okuyan klasik seçkiler.", "Radyo"},
        {120, 60, "Efsane Gece", "Kesintisiz efsane parçalar.", "Radyo"},
    });

    registerChannel(QStringLiteral("TurkuvazAnadolu.tr"), QStringLiteral("Turkuvaz Anadolu"), {
        {0, 60, "Anadolu'dan Türküler", "Yurdun dört bir yanından seçkin halk müziği.", "Radyo"},
        {60, 60, "Bozlak ve Bağlama", "Geleneksel Anadolu ezgileri.", "Radyo"},
        {120, 60, "Gece Türküleri", "Kesintisiz Türk halk müziği yayını.", "Radyo"},
    });

    registerChannel(QStringLiteral("TurkuvazMusiki.tr"), QStringLiteral("Turkuvaz Musiki"), {
        {0, 60, "Gönülden Nağmeler", "Klasik Türk sanat müziği ve fasıl eserleri.", "Müzik"},
        {60, 60, "Makamlar ve Besteler", "Usta bestekârlardan seçkin kayıtlar.", "Müzik"},
        {120, 60, "Gece Faslı", "Kesintisiz Türk sanat müziği yayını.", "Müzik"},
    });

    registerChannel(QStringLiteral("RadyoEnerji.tr"), QStringLiteral("Radyo Enerji"), {
        {0, 60, "Enerji Hits", "Yüksek tempolu dans, pop ve club parçaları.", "Radyo"},
        {60, 60, "Non-Stop Energy Mix", "Kesintisiz hareketli müzik seçkisi.", "Radyo"},
        {120, 60, "Night Energy", "Gece kuşağı ritmik müzik akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("RadyoSoft.tr"), QStringLiteral("Radyo Soft"), {
        {0, 60, "Soft & Acoustic", "Yabancı soft pop, akustik ve lounge seçkiler.", "Radyo"},
        {60, 60, "Evrensel Klasikler", "Sakin ve dinlendirici dünya müzikleri.", "Radyo"},
        {120, 60, "Midnight Soft", "Huzurlu gece müziği akışı.", "Radyo"},
    });

    registerChannel(QStringLiteral("24Radyo.tr"), QStringLiteral("24 Radyo"), {
        {0, 60, "24 Radyo Haber", "Saat başı haber bülteni ve canlı bağlantılar.", "Haber"},
        {60, 60, "Günün Analizi", "Siyaset, ekonomi ve dış politika değerlendirmeleri.", "Haber"},
        {120, 60, "24 Gece Bülteni", "Günün özeti ve yarının manşetleri.", "Haber"},
    });
}

void EpgManager::setLoading(bool loading)
{
    if (m_loading != loading) {
        m_loading = loading;
        emit loadingChanged();
    }
}

void EpgManager::setStatusMessage(const QString &msg)
{
    if (m_statusMessage != msg) {
        m_statusMessage = msg;
        emit statusMessageChanged();
    }
}

} // namespace zethropol::tv
