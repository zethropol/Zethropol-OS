#include "ZetoneStore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::zetone {

namespace {

QJsonObject recordToJson(const CompositionRecord &r)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), r.id);
    obj.insert(QStringLiteral("createdAt"), r.createdAt);
    obj.insert(QStringLiteral("title"), r.title);
    obj.insert(QStringLiteral("topic"), r.topic);
    obj.insert(QStringLiteral("sampleVerse"), r.sampleVerse);
    obj.insert(QStringLiteral("genreId"), r.genreId);
    obj.insert(QStringLiteral("genreName"), r.genreName);
    obj.insert(QStringLiteral("vocalProfileId"), r.vocalProfileId);
    obj.insert(QStringLiteral("vocalProfileName"), r.vocalProfileName);
    obj.insert(QStringLiteral("mood"), r.mood);
    obj.insert(QStringLiteral("musicalKey"), r.musicalKey);
    obj.insert(QStringLiteral("tempoBpm"), r.tempoBpm);
    obj.insert(QStringLiteral("durationSeconds"), r.durationSeconds);
    obj.insert(QStringLiteral("seed"), r.seed);
    obj.insert(QStringLiteral("backend"), backendKindToString(r.backend));
    obj.insert(QStringLiteral("backendMode"), r.backendMode.isEmpty() ? QStringLiteral("local-dev") : r.backendMode);
    if (!r.fallbackReason.isEmpty()) {
        obj.insert(QStringLiteral("fallbackReason"), r.fallbackReason);
    }
    obj.insert(QStringLiteral("ffmpegProcessed"), r.ffmpegProcessed);
    obj.insert(QStringLiteral("lyrics"), r.lyrics);
    obj.insert(QStringLiteral("totalSyllables"), r.totalSyllables);
    obj.insert(QStringLiteral("vowelHarmonyRatio"), r.vowelHarmonyRatio);
    obj.insert(QStringLiteral("audioPath"), r.audioPath);
    obj.insert(QStringLiteral("lyricsPath"), r.lyricsPath);
    obj.insert(QStringLiteral("metadataPath"), r.metadataPath);
    obj.insert(QStringLiteral("sha256"), r.sha256);
    obj.insert(QStringLiteral("status"), r.status);
    return obj;
}

CompositionRecord recordFromJson(const QJsonObject &obj)
{
    CompositionRecord r;
    r.id = obj.value(QStringLiteral("id")).toString();
    r.createdAt = obj.value(QStringLiteral("createdAt")).toString();
    r.title = obj.value(QStringLiteral("title")).toString();
    r.topic = obj.value(QStringLiteral("topic")).toString();
    r.sampleVerse = obj.value(QStringLiteral("sampleVerse")).toString();
    r.genreId = obj.value(QStringLiteral("genreId")).toString();
    r.genreName = obj.value(QStringLiteral("genreName")).toString();
    r.vocalProfileId = obj.value(QStringLiteral("vocalProfileId")).toString();
    r.vocalProfileName = obj.value(QStringLiteral("vocalProfileName")).toString();
    r.mood = obj.value(QStringLiteral("mood")).toString();
    r.musicalKey = obj.value(QStringLiteral("musicalKey")).toString();
    r.tempoBpm = obj.value(QStringLiteral("tempoBpm")).toInt(112);
    r.durationSeconds = obj.value(QStringLiteral("durationSeconds")).toInt(12);
    r.seed = obj.value(QStringLiteral("seed")).toInteger(0);
    r.backend = backendKindFromString(obj.value(QStringLiteral("backend")).toString());
    r.backendMode = obj.value(QStringLiteral("backendMode")).toString(QStringLiteral("local-dev"));
    r.fallbackReason = obj.value(QStringLiteral("fallbackReason")).toString();
    r.ffmpegProcessed = obj.value(QStringLiteral("ffmpegProcessed")).toBool(false);
    r.lyrics = obj.value(QStringLiteral("lyrics")).toString();
    r.totalSyllables = obj.value(QStringLiteral("totalSyllables")).toInt(0);
    r.vowelHarmonyRatio = obj.value(QStringLiteral("vowelHarmonyRatio")).toDouble(1.0);
    r.audioPath = obj.value(QStringLiteral("audioPath")).toString();
    r.lyricsPath = obj.value(QStringLiteral("lyricsPath")).toString();
    r.metadataPath = obj.value(QStringLiteral("metadataPath")).toString();
    r.sha256 = obj.value(QStringLiteral("sha256")).toString();
    r.status = obj.value(QStringLiteral("status")).toString(QStringLiteral("completed"));
    return r;
}

} // namespace

QString ZetoneStore::defaultBaseDataDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!base.isEmpty()) {
        return QDir(base).filePath(QStringLiteral("zethropol-zetone"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-zetone"));
}

ZetoneStore::ZetoneStore(const QString &baseDataDir)
    : m_baseDataDir(baseDataDir.trimmed().isEmpty() ? defaultBaseDataDir() : baseDataDir.trimmed())
{
}

QString ZetoneStore::baseDataDir() const
{
    return m_baseDataDir;
}

void ZetoneStore::setBaseDataDir(const QString &dir)
{
    m_baseDataDir = dir.trimmed().isEmpty() ? defaultBaseDataDir() : dir.trimmed();
}

QString ZetoneStore::outputsDir() const
{
    return QDir(m_baseDataDir).filePath(QStringLiteral("outputs"));
}

QString ZetoneStore::historyFilePath() const
{
    return QDir(m_baseDataDir).filePath(QStringLiteral("history.json"));
}

bool ZetoneStore::saveBytesAtomic(const QString &filePath,
                                  const QByteArray &data,
                                  QString *sha256Out,
                                  QString *errorOut) const
{
    const QFileInfo fi(filePath);
    QDir dir = fi.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) {
            *errorOut = QStringLiteral("Çıktı dizini oluşturulamadı: %1").arg(dir.absolutePath());
        }
        return false;
    }

    QSaveFile sf(filePath);
    if (!sf.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Dosya açılamadı: %1").arg(sf.errorString());
        }
        return false;
    }
    if (sf.write(data) != data.size()) {
        sf.cancelWriting();
        if (errorOut) {
            *errorOut = QStringLiteral("Veri yazılamadı: %1").arg(sf.errorString());
        }
        return false;
    }
    if (!sf.commit()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Atomik kayıt başarısız: %1").arg(sf.errorString());
        }
        return false;
    }

    if (sha256Out) {
        *sha256Out = QString::fromLatin1(
            QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
    }
    return true;
}

bool ZetoneStore::saveMetadataAtomic(const CompositionRecord &record,
                                     const LyricsProsodyReport &prosody,
                                     QString *errorOut) const
{
    QJsonObject root = recordToJson(record);
    root.insert(QStringLiteral("schema"), QStringLiteral("zethropol.zetone.output.v1"));

    QJsonArray prosodyArr;
    for (const LineProsody &lp : prosody.lines) {
        QJsonObject lo;
        lo.insert(QStringLiteral("line"), lp.originalLine);
        lo.insert(QStringLiteral("syllables"), lp.syllabifiedLine);
        lo.insert(QStringLiteral("phonetic"), lp.phoneticLine);
        lo.insert(QStringLiteral("syllableCount"), lp.syllableCount);
        prosodyArr.append(lo);
    }
    root.insert(QStringLiteral("turkishProsody"), prosodyArr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return saveBytesAtomic(record.metadataPath, payload, nullptr, errorOut);
}

bool ZetoneStore::loadHistory(QVector<CompositionRecord> &outHistory, QString *errorOut) const
{
    outHistory.clear();
    if (errorOut) errorOut->clear();

    QFile file(historyFilePath());
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Geçmiş dosyası okunamadı: %1").arg(file.errorString());
        }
        return false;
    }

    const QByteArray raw = file.readAll();
    file.close();
    if (raw.trimmed().isEmpty()) {
        return true;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Geçmiş dosyası geçersiz JSON içeriyor: %1").arg(parseError.errorString());
        }
        return false;
    }

    const QJsonArray arr = doc.object().value(QStringLiteral("records")).toArray();
    outHistory.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        if (val.isObject()) {
            const CompositionRecord rec = recordFromJson(val.toObject());
            if (!rec.id.isEmpty()) {
                outHistory.push_back(rec);
            }
        }
    }
    return true;
}

bool ZetoneStore::saveHistory(const QVector<CompositionRecord> &history, QString *errorOut) const
{
    QJsonArray arr;
    for (const CompositionRecord &rec : history) {
        arr.append(recordToJson(rec));
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("subsystem"), QStringLiteral("ZETONE"));
    root.insert(QStringLiteral("records"), arr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return saveBytesAtomic(historyFilePath(), payload, nullptr, errorOut);
}

} // namespace zethropol::zetone
