#include "ZetoneEngine.h"

#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QRandomGenerator>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace zethropol::zetone {

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

QString formatLyricsDocument(const CompositionRecord &rec, const LyricsProsodyReport &prosody)
{
    QString out;
    out += QStringLiteral("# %1\n").arg(rec.title);
    out += QStringLiteral("# Tür: %1 | Vokal: %2 | Ton: %3 | Tempo: %4 BPM | Seed: %5\n\n")
               .arg(rec.genreName, rec.vocalProfileName, rec.musicalKey)
               .arg(rec.tempoBpm)
               .arg(rec.seed);
    out += rec.lyrics + QStringLiteral("\n\n--- Türkçe Telaffuz & Heceleme Dökümü ---\n");
    out += QStringLiteral("Toplam Hece: %1 | Ortalama Hece/Satır: %2 | Ünlü Uyumu: %%3\n\n")
               .arg(prosody.totalSyllables)
               .arg(QString::number(prosody.averageSyllablesPerLine, 'f', 1))
               .arg(QString::number(prosody.vowelHarmonyRatio * 100.0, 'f', 1));
    for (const LineProsody &lp : prosody.lines) {
        out += QStringLiteral("[%1 hece] %2\n   Hece: %3\n   IPA : %4\n")
                   .arg(lp.syllableCount)
                   .arg(lp.originalLine, lp.syllabifiedLine, lp.phoneticLine);
    }
    return out;
}

} // namespace

ZetoneEngine::ZetoneEngine(const QString &baseDataDir)
    : m_store(baseDataDir)
{
}

ZetoneStore &ZetoneEngine::store()
{
    return m_store;
}

const ZetoneStore &ZetoneEngine::store() const
{
    return m_store;
}

QString ZetoneEngine::generateTurkishLyrics(const CompositionRequest &request,
                                            const MusicProfile &music,
                                            qint64 resolvedSeed)
{
    const QString topic = request.topic.trimmed();
    const QString sample = request.sampleVerse.trimmed();
    const QString coreTheme = !topic.isEmpty() ? topic : QStringLiteral("gece ve umut");
    const QString mood = request.mood.trimmed().toLower();
    const QString genre = music.id.trimmed().toLower();

    QString moodAtmosphere = QStringLiteral("sessiz gecede");
    QString moodClosing = QStringLiteral("Yeni güne uzanır bu sıcak ezgi");
    if (mood == QStringLiteral("melancholic")) {
        moodAtmosphere = QStringLiteral("yağmurlu akşamda");
        moodClosing = QStringLiteral("Yavaşça dağılır içimdeki hüzünlü sis");
    } else if (mood == QStringLiteral("energetic")) {
        moodAtmosphere = QStringLiteral("parlak ritimlerle");
        moodClosing = QStringLiteral("Hiç durmadan yükselir içimizdeki bu coşku");
    } else if (mood == QStringLiteral("epic")) {
        moodAtmosphere = QStringLiteral("geniş ufuklarda");
        moodClosing = QStringLiteral("Dağların ardında yankılanır özgür sesimiz");
    } else if (mood == QStringLiteral("calm")) {
        moodAtmosphere = QStringLiteral("sakin bir rüzgârda");
        moodClosing = QStringLiteral("Huzurla diner dalgalar sabahın ilk ışığında");
    }

    QString genreBridge = QStringLiteral("Kalbin ritmi karışır derin mavi dalgalara");
    if (genre == QStringLiteral("turkish-rock")) {
        genreBridge = QStringLiteral("Gitar telleri titrer rüzgârlı tepelerde");
    } else if (genre == QStringLiteral("turkish-pop")) {
        genreBridge = QStringLiteral("Şehrin ışıkları dans eder her adımda");
    } else if (genre == QStringLiteral("cinematic-epic")) {
        genreBridge = QStringLiteral("Yaylılar yükselir zamanın ötesine doğru");
    } else if (genre == QStringLiteral("lofi-chill")) {
        genreBridge = QStringLiteral("Pencere kenarında süzülür yumuşak bir melodi");
    } else if (genre == QStringLiteral("rap-trap")) {
        genreBridge = QStringLiteral("Hece hece akar sözler keskin bir ritimle");
    }

    QStringList lines;
    lines << QStringLiteral("[Giriş — %1 | %2 BPM]").arg(music.musicalKey).arg(request.tempoBpm);

    lines << QStringLiteral("\n[Kıta 1]");
    if (!sample.isEmpty()) {
        const QStringList sampleLines = sample.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &s : sampleLines) {
            lines << s.trimmed();
        }
        lines << QStringLiteral("Yankılanır %1 %2 izi").arg(moodAtmosphere, coreTheme);
    } else {
        lines << QStringLiteral("Karanlık gökyüzünde parlar %1 ışığı").arg(coreTheme);
        lines << QStringLiteral("Rüzgâr taşır uzaklardan eski bir ezgiyi");
        lines << QStringLiteral("Adım adım yürürüz bilinmeyen yollara");
        lines << genreBridge;
    }

    lines << QStringLiteral("\n[Nakarat]");
    lines << QStringLiteral("Duy sesimi gece boyunca, sönmesin bu ateş");
    lines << QStringLiteral("Her hecede saklı umut, doğacak yeni güneş");
    lines << QStringLiteral("%1 yankılanır göğün en derininde").arg(coreTheme);
    lines << QStringLiteral("Birlikte söyleriz bu şarkıyı her nefeste");

    lines << QStringLiteral("\n[Kıta 2]");
    if ((resolvedSeed % 2) == 0) {
        lines << QStringLiteral("Şehrin ışıkları titreşir uzak ufukta");
        lines << QStringLiteral("Zaman durur bir an için bu uzun yolculukta");
    } else {
        lines << QStringLiteral("Dalgalar vurur kıyıya sabaha karşı sessizce");
        lines << QStringLiteral("Bir melodi yükselir gökyüzüne incelikle");
    }
    lines << QStringLiteral("Sözler akar hece hece yüreğin derininden");
    lines << QStringLiteral("Hiç eksilmez bu nefes %1 izinden").arg(coreTheme);

    lines << QStringLiteral("\n[Çıkış]");
    lines << QStringLiteral("Sönmesin ışıklar, sürsün bu ezgi");
    lines << moodClosing;

    return lines.join(QLatin1Char('\n'));
}

QByteArray ZetoneEngine::synthesizeLocalDevWav(const CompositionRequest &request,
                                               const MusicProfile &music,
                                               qint64 resolvedSeed)
{
    // Cap local-dev preview synthesis to 16 seconds to stay snappy on CPU-only dev-pc
    const int renderSecs = std::clamp(request.durationSeconds, 4, 16);
    const quint32 sampleRate = 22050;
    const quint16 numChannels = 1;
    const quint16 bitsPerSample = 16;
    const quint32 totalSamples = sampleRate * static_cast<quint32>(renderSecs);
    const quint32 dataSize = totalSamples * numChannels * (bitsPerSample / 8);

    QByteArray wav;
    wav.reserve(static_cast<int>(44 + dataSize));
    QDataStream ds(&wav, QIODevice::WriteOnly);
    ds.setByteOrder(QDataStream::LittleEndian);

    // Standard RIFF/WAVE header
    ds.writeRawData("RIFF", 4);
    ds << static_cast<quint32>(36 + dataSize);
    ds.writeRawData("WAVE", 4);
    ds.writeRawData("fmt ", 4);
    ds << static_cast<quint32>(16); // PCM chunk size
    ds << static_cast<quint16>(1);  // PCM format
    ds << numChannels;
    ds << sampleRate;
    ds << static_cast<quint32>(sampleRate * numChannels * (bitsPerSample / 8));
    ds << static_cast<quint16>(numChannels * (bitsPerSample / 8));
    ds << bitsPerSample;
    ds.writeRawData("data", 4);
    ds << dataSize;

    const double beatDur = 60.0 / static_cast<double>(request.tempoBpm);
    const QVector<double> &scale = music.scaleHz;
    const int scaleSize = std::max(1, static_cast<int>(scale.size()));
    QRandomGenerator rng(static_cast<quint32>(resolvedSeed & 0xFFFFFFFFu));

    // Pre-generate deterministic melody pattern for 32 beats
    QVector<int> melodyNotes(32);
    for (int i = 0; i < 32; ++i) {
        melodyNotes[i] = static_cast<int>(rng.bounded(scaleSize));
    }

    for (quint32 i = 0; i < totalSamples; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(sampleRate);
        const int beatIdx = static_cast<int>(t / beatDur);
        const double beatFrac = std::fmod(t, beatDur) / beatDur;

        // Soft ADSR envelope per beat
        const double env = (beatFrac < 0.08)
            ? (beatFrac / 0.08)
            : std::exp(-2.8 * (beatFrac - 0.08));

        const double rootHz = scale.at((beatIdx / 4) % scaleSize) * 0.5;
        const double chordThirdHz = scale.at(((beatIdx / 4) + 2) % scaleSize);
        const double melodyHz = scale.at(melodyNotes.at(beatIdx % melodyNotes.size()));

        const double bass = 0.28 * std::sin(kTwoPi * rootHz * t);
        const double pad = 0.16 * std::sin(kTwoPi * chordThirdHz * t);
        const double lead = 0.24 * env * std::sin(kTwoPi * melodyHz * t);

        // Fade in/out at track boundaries
        double masterFade = 1.0;
        if (t < 0.15) masterFade = t / 0.15;
        else if (t > renderSecs - 0.25) masterFade = std::max(0.0, (renderSecs - t) / 0.25);

        const double sample = std::clamp((bass + pad + lead) * masterFade, -0.95, 0.95);
        ds << static_cast<qint16>(sample * 32767.0);
    }

    return wav;
}

bool ZetoneEngine::compose(const CompositionRequest &request,
                           CompositionRecord &outRecord,
                           QString *errorOut)
{
    if (!validateCompositionRequest(request, errorOut)) {
        return false;
    }

    const MusicProfile music = resolveMusicProfile(request.genreId);
    const VocalProfile vocal = resolveVocalProfile(request.vocalProfileId);
    const qint64 resolvedSeed = (request.seed >= 0)
        ? request.seed
        : static_cast<qint64>(QRandomGenerator::global()->bounded(1, 2147483647));

    const QString lyrics = vocal.instrumental
        ? QStringLiteral("[Enstrümantal Beste — %1 | %2 | %3 BPM]").arg(music.displayName, music.musicalKey).arg(request.tempoBpm)
        : generateTurkishLyrics(request, music, resolvedSeed);
    const LyricsProsodyReport prosody = analyzeLyricsProsody(lyrics);

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const QString uid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString shortId = uid.left(8);
    const QString stamp = nowUtc.toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString baseName = QStringLiteral("%1_%2_%3_%4")
                                 .arg(stamp, music.id)
                                 .arg(resolvedSeed)
                                 .arg(shortId);

    outRecord = CompositionRecord{};
    outRecord.id = uid;
    outRecord.createdAt = nowUtc.toString(Qt::ISODate);
    outRecord.title = !request.topic.trimmed().isEmpty()
        ? request.topic.trimmed().left(60)
        : (music.displayName + QStringLiteral(" #") + shortId);
    outRecord.topic = request.topic.trimmed();
    outRecord.sampleVerse = request.sampleVerse.trimmed();
    outRecord.genreId = music.id;
    outRecord.genreName = music.displayName;
    outRecord.vocalProfileId = vocal.id;
    outRecord.vocalProfileName = vocal.displayName;
    outRecord.mood = request.mood.trimmed();
    outRecord.musicalKey = music.musicalKey;
    outRecord.tempoBpm = request.tempoBpm;
    outRecord.durationSeconds = request.durationSeconds;
    outRecord.seed = resolvedSeed;
    outRecord.backend = request.backend;
    outRecord.lyrics = lyrics;
    outRecord.totalSyllables = prosody.totalSyllables;
    outRecord.vowelHarmonyRatio = prosody.vowelHarmonyRatio;
    outRecord.audioPath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".wav"));
    outRecord.lyricsPath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".lyrics.txt"));
    outRecord.metadataPath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".json"));

    const QByteArray lyricsBytes = formatLyricsDocument(outRecord, prosody).toUtf8();
    if (!m_store.saveBytesAtomic(outRecord.lyricsPath, lyricsBytes, nullptr, errorOut)) {
        return false;
    }

    if (request.backend == BackendKind::AnchaRemote) {
        outRecord.status = QStringLiteral("queued_ancha");
        if (!m_store.saveMetadataAtomic(outRecord, prosody, errorOut)) {
            return false;
        }
    } else {
        const QByteArray wavBytes = synthesizeLocalDevWav(request, music, resolvedSeed);
        QString sha256;
        if (!m_store.saveBytesAtomic(outRecord.audioPath, wavBytes, &sha256, errorOut)) {
            return false;
        }
        outRecord.sha256 = sha256;
        outRecord.status = QStringLiteral("completed");
        if (!m_store.saveMetadataAtomic(outRecord, prosody, errorOut)) {
            return false;
        }
    }

    QVector<CompositionRecord> history;
    m_store.loadHistory(history);
    history.prepend(outRecord);
    if (!m_store.saveHistory(history, errorOut)) {
        return false;
    }

    if (errorOut) errorOut->clear();
    return true;
}

bool ZetoneEngine::executeAnchaEnvelope(const QJsonObject &envelope,
                                        CompositionRecord &outRecord,
                                        QJsonObject *anchaResultOut,
                                        QString *errorOut)
{
    const QString schema = envelope.value(QStringLiteral("schema")).toString().trimmed();
    const QString subsystem = envelope.value(QStringLiteral("subsystem")).toString().trimmed().toUpper();
    if (schema != QStringLiteral("zethropol.zetone.ancha-job.v1") || subsystem != QStringLiteral("ZETONE")) {
        if (errorOut) {
            *errorOut = QStringLiteral("Geçersiz ZETONE ANCHA iş paketi şeması veya alt sistemi.");
        }
        return false;
    }

    const QJsonObject params = envelope.value(QStringLiteral("parameters")).toObject();
    if (params.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("ZETONE ANCHA iş paketinde parameters alanı boş olamaz.");
        return false;
    }

    CompositionRequest req;
    req.topic = params.value(QStringLiteral("topic")).toString();
    req.sampleVerse = params.value(QStringLiteral("sampleVerse")).toString();
    req.genreId = params.value(QStringLiteral("genreId")).toString(QStringLiteral("anatolian-synth"));
    req.vocalProfileId = params.value(QStringLiteral("vocalProfileId")).toString(QStringLiteral("tr-female-clear"));
    req.mood = params.value(QStringLiteral("mood")).toString(QStringLiteral("neon-night"));
    req.tempoBpm = params.value(QStringLiteral("tempoBpm")).toInt(112);
    req.durationSeconds = params.value(QStringLiteral("durationSeconds")).toInt(12);
    req.seed = static_cast<qint64>(params.value(QStringLiteral("seed")).toDouble(-1));
    req.backend = BackendKind::LocalDev;

    if (!compose(req, outRecord, errorOut)) {
        return false;
    }

    const LyricsProsodyReport prosody = analyzeLyricsProsody(outRecord.lyrics);

    if (anchaResultOut) {
        *anchaResultOut = QJsonObject{
            {QStringLiteral("schema"), schema},
            {QStringLiteral("subsystem"), QStringLiteral("ZETONE")},
            {QStringLiteral("artifactType"), QStringLiteral("audio/wav")},
            {QStringLiteral("id"), outRecord.id},
            {QStringLiteral("title"), outRecord.title},
            {QStringLiteral("genreId"), outRecord.genreId},
            {QStringLiteral("genreName"), outRecord.genreName},
            {QStringLiteral("vocalProfileId"), outRecord.vocalProfileId},
            {QStringLiteral("vocalProfileName"), outRecord.vocalProfileName},
            {QStringLiteral("musicalKey"), outRecord.musicalKey},
            {QStringLiteral("tempoBpm"), outRecord.tempoBpm},
            {QStringLiteral("seed"), outRecord.seed},
            {QStringLiteral("totalSyllables"), prosody.totalSyllables},
            {QStringLiteral("averageSyllablesPerLine"), prosody.averageSyllablesPerLine},
            {QStringLiteral("vowelHarmonyRatio"), prosody.vowelHarmonyRatio},
            {QStringLiteral("turkishPhoneticsApplied"), true},
            {QStringLiteral("audioPath"), outRecord.audioPath},
            {QStringLiteral("lyricsPath"), outRecord.lyricsPath},
            {QStringLiteral("metadataPath"), outRecord.metadataPath},
            {QStringLiteral("sha256"), outRecord.sha256},
            {QStringLiteral("status"), outRecord.status}
        };
    }
    return true;
}

} // namespace zethropol::zetone
