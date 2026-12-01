#include "ZetoneTypes.h"

#include <QDateTime>
#include <QJsonArray>
#include <QUrl>

namespace zethropol::zetone {

QString backendKindToString(BackendKind kind)
{
    return kind == BackendKind::AnchaRemote
        ? QStringLiteral("ancha-remote")
        : QStringLiteral("local-dev");
}

BackendKind backendKindFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("local-dev") || v == QStringLiteral("local") || v == QStringLiteral("dev")) {
        if (ok) *ok = true;
        return BackendKind::LocalDev;
    }
    if (v == QStringLiteral("ancha-remote") || v == QStringLiteral("ancha") || v == QStringLiteral("remote")) {
        if (ok) *ok = true;
        return BackendKind::AnchaRemote;
    }
    if (ok) *ok = false;
    return BackendKind::LocalDev;
}

QVector<MusicProfile> builtinMusicProfiles()
{
    return {
        {
            QStringLiteral("anatolian-synth"),
            QStringLiteral("Anadolu Synthwave"),
            QStringLiteral("Neon lacivert analog synth arpejleri ve Anadolu ezgi dokusu"),
            112,
            QStringLiteral("D Minor"),
            {QStringLiteral("Dm"), QStringLiteral("Bb"), QStringLiteral("C"), QStringLiteral("Am")},
            {QStringLiteral("Analog Synth"), QStringLiteral("Elektro Bağlama"), QStringLiteral("Sub Bass"), QStringLiteral("80s Drum Kit")},
            {293.66, 329.63, 349.23, 392.00, 440.00, 466.16, 523.25}
        },
        {
            QStringLiteral("turkish-pop"),
            QStringLiteral("Modern Türkçe Pop"),
            QStringLiteral("Akıcı ritimli, parlak vokal odaklı modern Türkçe pop düzenlemesi"),
            118,
            QStringLiteral("A Minor"),
            {QStringLiteral("Am"), QStringLiteral("F"), QStringLiteral("C"), QStringLiteral("G")},
            {QStringLiteral("Piano"), QStringLiteral("Pop Bass"), QStringLiteral("Pluck Synth"), QStringLiteral("Acoustic Guitar")},
            {220.00, 246.94, 261.63, 293.66, 329.63, 349.23, 392.00}
        },
        {
            QStringLiteral("turkish-rock"),
            QStringLiteral("Anadolu Rock"),
            QStringLiteral("Güçlü elektro gitar riff'leri ve dinamik davul yürüyüşü"),
            126,
            QStringLiteral("E Minor"),
            {QStringLiteral("Em"), QStringLiteral("C"), QStringLiteral("D"), QStringLiteral("Bm")},
            {QStringLiteral("Overdrive Guitar"), QStringLiteral("Bass Guitar"), QStringLiteral("Live Drums"), QStringLiteral("Hammond Organ")},
            {164.81, 185.00, 196.00, 220.00, 246.94, 261.63, 293.66}
        },
        {
            QStringLiteral("cinematic-epic"),
            QStringLiteral("Sinematik Orkestral"),
            QStringLiteral("Geniş yaylılar, vurmalı derinlik ve epik armoni"),
            92,
            QStringLiteral("C Minor"),
            {QStringLiteral("Cm"), QStringLiteral("Ab"), QStringLiteral("Eb"), QStringLiteral("Bb")},
            {QStringLiteral("String Ensemble"), QStringLiteral("French Horn"), QStringLiteral("Cinematic Percussion"), QStringLiteral("Choir Pad")},
            {261.63, 293.66, 311.13, 349.23, 392.00, 415.30, 466.16}
        },
        {
            QStringLiteral("lofi-chill"),
            QStringLiteral("Lo-Fi & Akustik"),
            QStringLiteral("Sıcak elektrik piyano, yumuşak bas ve sakin ritim"),
            84,
            QStringLiteral("F Major"),
            {QStringLiteral("Fmaj7"), QStringLiteral("Dm7"), QStringLiteral("Bbmaj7"), QStringLiteral("C7")},
            {QStringLiteral("Rhodes Piano"), QStringLiteral("Warm Bass"), QStringLiteral("Soft Lo-Fi Kit"), QStringLiteral("Vinyl Pad")},
            {174.61, 196.00, 220.00, 233.08, 261.63, 293.66, 329.63}
        },
        {
            QStringLiteral("rap-trap"),
            QStringLiteral("Türkçe Rap / Trap"),
            QStringLiteral("Derin 808 bas, keskin hi-hat ve hızlı Türkçe hece akışı"),
            140,
            QStringLiteral("G Minor"),
            {QStringLiteral("Gm"), QStringLiteral("Eb"), QStringLiteral("Cm"), QStringLiteral("D7")},
            {QStringLiteral("808 Sub"), QStringLiteral("Trap Hi-Hats"), QStringLiteral("Dark Bell"), QStringLiteral("Snare")},
            {196.00, 220.00, 233.08, 261.63, 293.66, 311.13, 349.23}
        }
    };
}

QVector<VocalProfile> builtinVocalProfiles()
{
    return {
        {
            QStringLiteral("tr-female-clear"),
            QStringLiteral("Kadın Vokal (Net Türkçe)"),
            QStringLiteral("tr-TR"),
            QStringLiteral("İstanbul Türkçesi net artikülasyon, doğal ğ uzatması ve son hece vurgusu"),
            false
        },
        {
            QStringLiteral("tr-male-warm"),
            QStringLiteral("Erkek Vokal (Sıcak Bariton)"),
            QStringLiteral("tr-TR"),
            QStringLiteral("Derin bariton tını, belirgin Türkçe ünlü uyumu ve ritmik nefes yerleşimi"),
            false
        },
        {
            QStringLiteral("tr-duet-harmonic"),
            QStringLiteral("Düet (Armonik Türkçe)"),
            QStringLiteral("tr-TR"),
            QStringLiteral("Kıtalarda solo, nakaratta üçlü armonili kadın-erkek Türkçe vokal"),
            false
        },
        {
            QStringLiteral("instrumental"),
            QStringLiteral("Enstrümantal (Vokalsiz)"),
            QStringLiteral("tr-TR"),
            QStringLiteral("Yalnızca beste ve aranjman, vokal kanalı kapalı"),
            true
        }
    };
}

MusicProfile resolveMusicProfile(const QString &genreId, bool *found)
{
    const QVector<MusicProfile> profiles = builtinMusicProfiles();
    const QString wanted = genreId.trimmed().toLower();
    for (const MusicProfile &p : profiles) {
        if (p.id == wanted) {
            if (found) *found = true;
            return p;
        }
    }
    if (found) *found = false;
    return profiles.first();
}

VocalProfile resolveVocalProfile(const QString &vocalId, bool *found)
{
    const QVector<VocalProfile> profiles = builtinVocalProfiles();
    const QString wanted = vocalId.trimmed().toLower();
    for (const VocalProfile &p : profiles) {
        if (p.id == wanted) {
            if (found) *found = true;
            return p;
        }
    }
    if (found) *found = false;
    return profiles.first();
}

bool validateCompositionRequest(const CompositionRequest &req, QString *errorOut)
{
    auto fail = [&](const QString &msg) {
        if (errorOut) *errorOut = msg;
        return false;
    };

    if (req.topic.trimmed().isEmpty() && req.sampleVerse.trimmed().isEmpty()) {
        return fail(QStringLiteral("En az bir konu veya örnek kıta/cümle girilmelidir."));
    }
    if (req.topic.trimmed().size() > 500) {
        return fail(QStringLiteral("Konu metni en fazla 500 karakter olabilir."));
    }
    if (req.sampleVerse.trimmed().size() > 2000) {
        return fail(QStringLiteral("Örnek kıta/cümle en fazla 2000 karakter olabilir."));
    }

    bool genreFound = false;
    resolveMusicProfile(req.genreId, &genreFound);
    if (!genreFound) {
        return fail(QStringLiteral("Bilinmeyen müzik türü: %1").arg(req.genreId));
    }

    bool vocalFound = false;
    resolveVocalProfile(req.vocalProfileId, &vocalFound);
    if (!vocalFound) {
        return fail(QStringLiteral("Bilinmeyen vokal/telaffuz profili: %1").arg(req.vocalProfileId));
    }

    if (req.tempoBpm < 60 || req.tempoBpm > 200) {
        return fail(QStringLiteral("Tempo 60 ile 200 BPM arasında olmalıdır."));
    }
    if (req.durationSeconds < 4 || req.durationSeconds > 240) {
        return fail(QStringLiteral("Süre 4 ile 240 saniye arasında olmalıdır."));
    }
    if (req.seed < -1) {
        return fail(QStringLiteral("Seed değeri -1 (otomatik) veya 0'dan büyük/eşit olmalıdır."));
    }

    if (req.backend == BackendKind::AnchaRemote) {
        const QUrl url(req.anchaEndpoint.trimmed());
        const QString scheme = url.scheme().toLower();
        if (!url.isValid() || url.host().isEmpty()
            || (scheme != QStringLiteral("http") && scheme != QStringLiteral("https"))) {
            return fail(QStringLiteral("ANCHA uzak arka ucu için geçerli bir http/https uç noktası gereklidir."));
        }
    }

    if (errorOut) errorOut->clear();
    return true;
}

QJsonObject buildAnchaMusicJobPayload(const CompositionRequest &req,
                                      const MusicProfile &music,
                                      const VocalProfile &vocal,
                                      const QString &lyrics,
                                      const LyricsProsodyReport &prosody,
                                      qint64 resolvedSeed)
{
    QJsonArray chords;
    for (const QString &c : music.chordProgression) chords.append(c);
    QJsonArray instruments;
    for (const QString &inst : music.instruments) instruments.append(inst);

    QJsonArray phoneticLines;
    for (const LineProsody &lp : prosody.lines) {
        QJsonObject lo;
        lo.insert(QStringLiteral("text"), lp.originalLine);
        lo.insert(QStringLiteral("syllables"), lp.syllabifiedLine);
        lo.insert(QStringLiteral("ipa"), lp.phoneticLine);
        lo.insert(QStringLiteral("syllableCount"), lp.syllableCount);
        phoneticLines.append(lo);
    }

    QJsonObject params;
    params.insert(QStringLiteral("topic"), req.topic.trimmed());
    params.insert(QStringLiteral("sampleVerse"), req.sampleVerse.trimmed());
    params.insert(QStringLiteral("genreId"), music.id);
    params.insert(QStringLiteral("musicalKey"), music.musicalKey);
    params.insert(QStringLiteral("chordProgression"), chords);
    params.insert(QStringLiteral("instruments"), instruments);
    params.insert(QStringLiteral("vocalProfileId"), vocal.id);
    params.insert(QStringLiteral("language"), vocal.languageCode);
    params.insert(QStringLiteral("mood"), req.mood.trimmed());
    params.insert(QStringLiteral("tempoBpm"), req.tempoBpm);
    params.insert(QStringLiteral("durationSeconds"), req.durationSeconds);
    params.insert(QStringLiteral("seed"), resolvedSeed);
    params.insert(QStringLiteral("lyrics"), lyrics);
    params.insert(QStringLiteral("turkishPhonetics"), phoneticLines);
    params.insert(QStringLiteral("vowelHarmonyRatio"), prosody.vowelHarmonyRatio);

    QJsonObject job;
    job.insert(QStringLiteral("schema"), QStringLiteral("zethropol.zetone.ancha-job.v1"));
    job.insert(QStringLiteral("subsystem"), QStringLiteral("ZETONE"));
    job.insert(QStringLiteral("submittedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    job.insert(QStringLiteral("parameters"), params);
    return job;
}

} // namespace zethropol::zetone
