#include "ZetoneModel.h"

#include <QFile>
#include <QVariantMap>

namespace zethropol::zetone {

ZetoneModel::ZetoneModel(const QString &baseDataDir, QObject *parent)
    : QAbstractListModel(parent)
    , m_engine(baseDataDir)
{
    reload();
}

int ZetoneModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_records.size();
}

QVariant ZetoneModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_records.size()) {
        return {};
    }
    const CompositionRecord &r = m_records.at(index.row());
    switch (role) {
    case IdRole: return r.id;
    case CreatedAtRole: return r.createdAt;
    case TitleRole: return r.title;
    case GenreNameRole: return r.genreName;
    case VocalNameRole: return r.vocalProfileName;
    case TempoBpmRole: return r.tempoBpm;
    case DurationRole: return r.durationSeconds;
    case SeedRole: return r.seed;
    case TotalSyllablesRole: return r.totalSyllables;
    case HarmonyRatioRole: return r.vowelHarmonyRatio;
    case AudioPathRole: return r.audioPath;
    case StatusRole: return r.status;
    default: return {};
    }
}

QHash<int, QByteArray> ZetoneModel::roleNames() const
{
    return {
        {IdRole, "recordId"},
        {CreatedAtRole, "createdAt"},
        {TitleRole, "title"},
        {GenreNameRole, "genreName"},
        {VocalNameRole, "vocalName"},
        {TempoBpmRole, "tempoBpm"},
        {DurationRole, "durationSeconds"},
        {SeedRole, "seed"},
        {TotalSyllablesRole, "totalSyllables"},
        {HarmonyRatioRole, "harmonyRatio"},
        {AudioPathRole, "audioPath"},
        {StatusRole, "status"}
    };
}

QString ZetoneModel::dataDir() const
{
    return m_engine.store().baseDataDir();
}

void ZetoneModel::setDataDir(const QString &dir)
{
    const QString prev = m_engine.store().baseDataDir();
    m_engine.store().setBaseDataDir(dir);
    if (m_engine.store().baseDataDir() == prev) return;
    emit dataDirChanged();
    reload();
}

int ZetoneModel::totalCount() const
{
    return m_records.size();
}

QString ZetoneModel::lastError() const
{
    return m_lastError;
}

QString ZetoneModel::lastLyrics() const
{
    return m_lastLyrics;
}

QString ZetoneModel::lastSummary() const
{
    return m_lastSummary;
}

QString ZetoneModel::lastAudioPath() const
{
    return m_lastAudioPath;
}

QVariantList ZetoneModel::musicProfiles() const
{
    QVariantList out;
    for (const MusicProfile &p : builtinMusicProfiles()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("displayName"), p.displayName},
            {QStringLiteral("defaultBpm"), p.defaultBpm},
            {QStringLiteral("musicalKey"), p.musicalKey}
        });
    }
    return out;
}

QVariantList ZetoneModel::vocalProfiles() const
{
    QVariantList out;
    for (const VocalProfile &p : builtinVocalProfiles()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("displayName"), p.displayName},
            {QStringLiteral("instrumental"), p.instrumental}
        });
    }
    return out;
}

bool ZetoneModel::composeTrack(const QString &topic,
                               const QString &sampleVerse,
                               const QString &genreId,
                               const QString &vocalProfileId,
                               const QString &mood,
                               int tempoBpm,
                               int durationSeconds,
                               qint64 seed,
                               const QString &backend,
                               const QString &anchaEndpoint)
{
    CompositionRequest req;
    req.topic = topic;
    req.sampleVerse = sampleVerse;
    req.genreId = genreId;
    req.vocalProfileId = vocalProfileId;
    req.mood = mood;
    req.tempoBpm = tempoBpm;
    req.durationSeconds = durationSeconds;
    req.seed = seed;
    req.backend = backendKindFromString(backend);
    req.anchaEndpoint = anchaEndpoint;

    CompositionRecord rec;
    QString err;
    if (!m_engine.compose(req, rec, &err)) {
        setLastError(err);
        return false;
    }

    setLastError(QString());
    m_lastLyrics = rec.lyrics;
    m_lastAudioPath = rec.audioPath;
    m_lastSummary = QStringLiteral("%1 • %2 • %3 BPM • %4 hece • Ünlü Uyumu %%5 • Seed %6")
                        .arg(rec.genreName, rec.vocalProfileName)
                        .arg(rec.tempoBpm)
                        .arg(rec.totalSyllables)
                        .arg(QString::number(rec.vowelHarmonyRatio * 100.0, 'f', 0))
                        .arg(rec.seed);
    emit lastComposedChanged();
    reload();
    return true;
}

bool ZetoneModel::deleteRecord(const QString &id)
{
    int idx = -1;
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).id == id) {
            idx = i;
            break;
        }
    }
    if (idx < 0) return false;

    const CompositionRecord removed = m_records.at(idx);
    beginResetModel();
    m_records.removeAt(idx);
    QString err;
    if (!m_engine.store().saveHistory(m_records, &err)) {
        m_records.insert(idx, removed);
        endResetModel();
        setLastError(err);
        return false;
    }
    endResetModel();

    if (!removed.audioPath.isEmpty()) QFile::remove(removed.audioPath);
    if (!removed.lyricsPath.isEmpty()) QFile::remove(removed.lyricsPath);
    if (!removed.metadataPath.isEmpty()) QFile::remove(removed.metadataPath);

    setLastError(QString());
    emit countsChanged();
    return true;
}

bool ZetoneModel::reload()
{
    QVector<CompositionRecord> loaded;
    QString err;
    const bool ok = m_engine.store().loadHistory(loaded, &err);
    setLastError(err);
    if (!ok) return false;

    beginResetModel();
    m_records = std::move(loaded);
    endResetModel();
    emit countsChanged();
    return true;
}

void ZetoneModel::setLastError(const QString &err)
{
    if (m_lastError == err) return;
    m_lastError = err;
    emit lastErrorChanged();
}

} // namespace zethropol::zetone
