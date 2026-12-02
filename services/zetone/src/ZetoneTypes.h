#pragma once

#include "TurkishPhonetics.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::zetone {

enum class BackendKind {
    LocalDev = 0,
    AnchaRemote = 1
};

struct MusicProfile {
    QString id;
    QString displayName;
    QString description;
    int defaultBpm = 112;
    QString musicalKey;
    QStringList chordProgression;
    QStringList instruments;
    QVector<double> scaleHz;
};

struct VocalProfile {
    QString id;
    QString displayName;
    QString languageCode;
    QString articulationNote;
    bool instrumental = false;
};

struct CompositionRequest {
    QString topic;
    QString sampleVerse;
    QString genreId = QStringLiteral("anatolian-synth");
    QString vocalProfileId = QStringLiteral("tr-female-clear");
    QString mood = QStringLiteral("neon-night");
    int tempoBpm = 112;
    int durationSeconds = 12;
    qint64 seed = -1;
    BackendKind backend = BackendKind::LocalDev;
    QString anchaEndpoint;
};

struct CompositionRecord {
    QString id;
    QString createdAt;
    QString title;
    QString topic;
    QString sampleVerse;
    QString genreId;
    QString genreName;
    QString vocalProfileId;
    QString vocalProfileName;
    QString mood;
    QString musicalKey;
    int tempoBpm = 112;
    int durationSeconds = 12;
    qint64 seed = 0;
    BackendKind backend = BackendKind::LocalDev;
    QString backendMode = QStringLiteral("local-dev");
    QString fallbackReason;
    bool ffmpegProcessed = false;
    QString lyrics;
    int totalSyllables = 0;
    double vowelHarmonyRatio = 1.0;
    QString audioPath;
    QString lyricsPath;
    QString metadataPath;
    QString sha256;
    QString status; // "completed", "queued_ancha"
};

QString backendKindToString(BackendKind kind);
BackendKind backendKindFromString(const QString &value, bool *ok = nullptr);

QVector<MusicProfile> builtinMusicProfiles();
QVector<VocalProfile> builtinVocalProfiles();
MusicProfile resolveMusicProfile(const QString &genreId, bool *found = nullptr);
VocalProfile resolveVocalProfile(const QString &vocalId, bool *found = nullptr);

bool validateCompositionRequest(const CompositionRequest &req, QString *errorOut);
QJsonObject buildAnchaMusicJobPayload(const CompositionRequest &req,
                                      const MusicProfile &music,
                                      const VocalProfile &vocal,
                                      const QString &lyrics,
                                      const LyricsProsodyReport &prosody,
                                      qint64 resolvedSeed);

} // namespace zethropol::zetone
