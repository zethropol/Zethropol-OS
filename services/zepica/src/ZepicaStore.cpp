#include "ZepicaStore.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::zepica {

namespace {

QJsonObject recordToJson(const GenerationRecord &r)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), r.id);
    obj.insert(QStringLiteral("createdAt"), r.createdAt);
    obj.insert(QStringLiteral("prompt"), r.prompt);
    obj.insert(QStringLiteral("effectivePrompt"), r.effectivePrompt);
    obj.insert(QStringLiteral("negativePrompt"), r.negativePrompt);
    obj.insert(QStringLiteral("mode"), styleModeToString(r.mode));
    obj.insert(QStringLiteral("profileId"), r.profileId);
    obj.insert(QStringLiteral("profileName"), r.profileName);
    obj.insert(QStringLiteral("width"), r.width);
    obj.insert(QStringLiteral("height"), r.height);
    obj.insert(QStringLiteral("steps"), r.steps);
    obj.insert(QStringLiteral("cfgScale"), r.cfgScale);
    obj.insert(QStringLiteral("seed"), r.seed);
    obj.insert(QStringLiteral("backend"), backendKindToString(r.backend));
    obj.insert(QStringLiteral("backendMode"), r.backendMode.isEmpty() ? QStringLiteral("local-dev") : r.backendMode);
    if (!r.fallbackReason.isEmpty()) {
        obj.insert(QStringLiteral("fallbackReason"), r.fallbackReason);
    }
    obj.insert(QStringLiteral("imagePath"), r.imagePath);
    obj.insert(QStringLiteral("metadataPath"), r.metadataPath);
    obj.insert(QStringLiteral("sha256"), r.sha256);
    obj.insert(QStringLiteral("status"), r.status);
    return obj;
}

GenerationRecord recordFromJson(const QJsonObject &obj)
{
    GenerationRecord r;
    r.id = obj.value(QStringLiteral("id")).toString();
    r.createdAt = obj.value(QStringLiteral("createdAt")).toString();
    r.prompt = obj.value(QStringLiteral("prompt")).toString();
    r.effectivePrompt = obj.value(QStringLiteral("effectivePrompt")).toString();
    r.negativePrompt = obj.value(QStringLiteral("negativePrompt")).toString();
    r.mode = styleModeFromString(obj.value(QStringLiteral("mode")).toString());
    r.profileId = obj.value(QStringLiteral("profileId")).toString();
    r.profileName = obj.value(QStringLiteral("profileName")).toString();
    r.width = obj.value(QStringLiteral("width")).toInt(768);
    r.height = obj.value(QStringLiteral("height")).toInt(512);
    r.steps = obj.value(QStringLiteral("steps")).toInt(28);
    r.cfgScale = obj.value(QStringLiteral("cfgScale")).toDouble(7.0);
    r.seed = obj.value(QStringLiteral("seed")).toInteger(0);
    r.backend = backendKindFromString(obj.value(QStringLiteral("backend")).toString());
    r.backendMode = obj.value(QStringLiteral("backendMode")).toString(QStringLiteral("local-dev"));
    r.fallbackReason = obj.value(QStringLiteral("fallbackReason")).toString();
    r.imagePath = obj.value(QStringLiteral("imagePath")).toString();
    r.metadataPath = obj.value(QStringLiteral("metadataPath")).toString();
    r.sha256 = obj.value(QStringLiteral("sha256")).toString();
    r.status = obj.value(QStringLiteral("status")).toString(QStringLiteral("completed"));
    return r;
}

bool writeBytesAtomic(const QString &filePath, const QByteArray &data, QString *errorOut)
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
    return true;
}

} // namespace

QString ZepicaStore::defaultBaseDataDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!base.isEmpty()) {
        return QDir(base).filePath(QStringLiteral("zethropol-zepica"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-zepica"));
}

ZepicaStore::ZepicaStore(const QString &baseDataDir)
    : m_baseDataDir(baseDataDir.trimmed().isEmpty() ? defaultBaseDataDir() : baseDataDir.trimmed())
{
}

QString ZepicaStore::baseDataDir() const
{
    return m_baseDataDir;
}

void ZepicaStore::setBaseDataDir(const QString &dir)
{
    m_baseDataDir = dir.trimmed().isEmpty() ? defaultBaseDataDir() : dir.trimmed();
}

QString ZepicaStore::outputsDir() const
{
    return QDir(m_baseDataDir).filePath(QStringLiteral("outputs"));
}

QString ZepicaStore::historyFilePath() const
{
    return QDir(m_baseDataDir).filePath(QStringLiteral("history.json"));
}

bool ZepicaStore::saveImageAtomic(const QImage &image,
                                  const QString &filePath,
                                  QString *sha256Out,
                                  QString *errorOut) const
{
    if (image.isNull()) {
        if (errorOut) *errorOut = QStringLiteral("Üretilen görsel boş.");
        return false;
    }

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG")) {
        if (errorOut) *errorOut = QStringLiteral("PNG kodlaması başarısız oldu.");
        return false;
    }

    if (!writeBytesAtomic(filePath, pngBytes, errorOut)) {
        return false;
    }

    if (sha256Out) {
        *sha256Out = QString::fromLatin1(
            QCryptographicHash::hash(pngBytes, QCryptographicHash::Sha256).toHex());
    }
    return true;
}

bool ZepicaStore::saveMetadataAtomic(const GenerationRecord &record, QString *errorOut) const
{
    QJsonObject root = recordToJson(record);
    root.insert(QStringLiteral("schema"), QStringLiteral("zethropol.zepica.output.v1"));
    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return writeBytesAtomic(record.metadataPath, payload, errorOut);
}

bool ZepicaStore::loadHistory(QVector<GenerationRecord> &outHistory, QString *errorOut) const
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
            const GenerationRecord rec = recordFromJson(val.toObject());
            if (!rec.id.isEmpty()) {
                outHistory.push_back(rec);
            }
        }
    }
    return true;
}

bool ZepicaStore::saveHistory(const QVector<GenerationRecord> &history, QString *errorOut) const
{
    QJsonArray arr;
    for (const GenerationRecord &rec : history) {
        arr.append(recordToJson(rec));
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("subsystem"), QStringLiteral("ZEPICA"));
    root.insert(QStringLiteral("records"), arr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    return writeBytesAtomic(historyFilePath(), payload, errorOut);
}

} // namespace zethropol::zepica
