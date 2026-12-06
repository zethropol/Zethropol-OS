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
#include <QRegularExpression>
#include <QStandardPaths>

namespace zethropol::zepica {

namespace {

QByteArray sanitizeDiagnosticBytesImpl(const QByteArray &input, const QStringList &needles)
{
    QString text = QString::fromUtf8(input);
    for (const QString &needle : needles) {
        if (!needle.trimmed().isEmpty()) text.replace(needle, QStringLiteral("<redacted>"), Qt::CaseSensitive);
    }
    static const QRegularExpression secretRe(
        QStringLiteral("(?i)(authorization\\s*[:=]\\s*bearer\\s+|api[_-]?key\\s*[:=]\\s*|token\\s*[:=]\\s*|password\\s*[:=]\\s*|secret\\s*[:=]\\s*)[^\\s,;]+"));
    text.replace(secretRe, QStringLiteral("\\1<redacted>"));
    return text.toUtf8();
}

QJsonObject diagnosticToJson(const DiagnosticRecord &r)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("taskId"), r.taskId);
    obj.insert(QStringLiteral("backendId"), r.backendId);
    obj.insert(QStringLiteral("modelId"), r.modelId);
    obj.insert(QStringLiteral("modelVersion"), r.modelVersion);
    obj.insert(QStringLiteral("modelSha256"), r.modelSha256);
    obj.insert(QStringLiteral("diagnosticLevel"), r.diagnosticLevel);
    QJsonArray argv;
    for (const QString &arg : r.redactedArgv) argv.append(arg);
    obj.insert(QStringLiteral("argv"), argv);
    obj.insert(QStringLiteral("stdout"), QString::fromUtf8(sanitizeDiagnosticBytesImpl(r.stdoutBytes, r.redactionNeedles)));
    obj.insert(QStringLiteral("stderr"), QString::fromUtf8(sanitizeDiagnosticBytesImpl(r.stderrBytes, r.redactionNeedles)));
    obj.insert(QStringLiteral("startedAt"), r.startedAt);
    obj.insert(QStringLiteral("finishedAt"), r.finishedAt);
    obj.insert(QStringLiteral("durationMs"), r.durationMs);
    obj.insert(QStringLiteral("exitCode"), r.exitCode);
    obj.insert(QStringLiteral("exitStatus"), r.exitStatus);
    obj.insert(QStringLiteral("terminalReason"), r.terminalReason);
    if (!r.vaeStrategy.isEmpty()) {
        obj.insert(QStringLiteral("vaeStrategy"), r.vaeStrategy);
    }
    obj.insert(QStringLiteral("vramReliable"), r.vramReliable);
    if (!r.vaeDecisionReason.isEmpty()) {
        obj.insert(QStringLiteral("vaeDecisionReason"), r.vaeDecisionReason);
    }
    obj.insert(QStringLiteral("memoryPrecheckExceeded"), r.memoryPrecheckExceeded);
    if (!r.memoryPrecheckDetail.isEmpty()) {
        obj.insert(QStringLiteral("memoryPrecheckDetail"), r.memoryPrecheckDetail);
    }
    obj.insert(QStringLiteral("gpuResetOrDeviceLossDetected"), r.gpuResetOrDeviceLossDetected);
    if (!r.gpuErrorSignal.isEmpty()) {
        obj.insert(QStringLiteral("gpuErrorSignal"), r.gpuErrorSignal);
    }
    obj.insert(QStringLiteral("pngArtifactValid"), r.pngArtifactValid);
    obj.insert(QStringLiteral("truncated"), r.truncated);
    return obj;
}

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
    obj.insert(QStringLiteral("outputKind"), r.outputKind.isEmpty() ? QStringLiteral("local-preview") : r.outputKind);
    obj.insert(QStringLiteral("isLocalPreview"), r.isLocalPreview);
    if (!r.modelId.isEmpty()) {
        obj.insert(QStringLiteral("modelId"), r.modelId);
    }
    if (!r.modelVersion.isEmpty()) {
        obj.insert(QStringLiteral("modelVersion"), r.modelVersion);
    }
    if (!r.evidenceSource.isEmpty()) {
        obj.insert(QStringLiteral("evidenceSource"), r.evidenceSource);
    }
    if (!r.fallbackReason.isEmpty()) {
        obj.insert(QStringLiteral("fallbackReason"), r.fallbackReason);
    }
    obj.insert(QStringLiteral("imagePath"), r.imagePath);
    obj.insert(QStringLiteral("metadataPath"), r.metadataPath);
    obj.insert(QStringLiteral("diagnosticsPath"), r.diagnosticsPath);
    obj.insert(QStringLiteral("diagnosticsPersisted"), r.diagnosticsPersisted);
    obj.insert(QStringLiteral("diagnosticsError"), r.diagnosticsError);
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
    r.outputKind = obj.value(QStringLiteral("outputKind")).toString(QStringLiteral("local-preview"));
    r.isLocalPreview = obj.value(QStringLiteral("isLocalPreview")).toBool(r.outputKind != QStringLiteral("real-model"));
    r.modelId = obj.value(QStringLiteral("modelId")).toString();
    r.modelVersion = obj.value(QStringLiteral("modelVersion")).toString();
    r.evidenceSource = obj.value(QStringLiteral("evidenceSource")).toString();
    r.fallbackReason = obj.value(QStringLiteral("fallbackReason")).toString();
    r.imagePath = obj.value(QStringLiteral("imagePath")).toString();
    r.metadataPath = obj.value(QStringLiteral("metadataPath")).toString();
    r.diagnosticsPath = obj.value(QStringLiteral("diagnosticsPath")).toString();
    r.diagnosticsPersisted = obj.value(QStringLiteral("diagnosticsPersisted")).toBool(false);
    r.diagnosticsError = obj.value(QStringLiteral("diagnosticsError")).toString();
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

QByteArray sanitizeDiagnosticBytes(const QByteArray &input, const QStringList &needles)
{
    return sanitizeDiagnosticBytesImpl(input, needles);
}

QStringList sanitizeDiagnosticArgv(const QStringList &argv)
{
    QStringList out = argv;
    static const QRegularExpression keyRe(QStringLiteral("(?i)(prompt|token|api[_-]?key|password|secret|authorization|bearer)"));
    for (int i = 0; i < out.size(); ++i) {
        if (keyRe.match(out.at(i)).hasMatch() && i + 1 < out.size()) {
            out[i + 1] = QStringLiteral("<redacted>");
        }
    }
    return out;
}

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

QString ZepicaStore::diagnosticPath(const QString &taskId) const
{
    const QString safeId = taskId.trimmed();
    if (safeId.isEmpty() || safeId.contains(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")))) {
        return {};
    }
    return QDir(m_baseDataDir).filePath(QStringLiteral("diagnostics/%1.json").arg(safeId));
}

bool ZepicaStore::saveDiagnosticAtomic(const DiagnosticRecord &record, QString *errorOut) const
{
    const QString path = diagnosticPath(record.taskId);
    if (path.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz diagnostics task ID.");
        return false;
    }
    QByteArray data = QJsonDocument(diagnosticToJson(record)).toJson(QJsonDocument::Indented);
    bool truncated = false;
    if (m_diagnosticsMaxFileBytes > 0 && data.size() > m_diagnosticsMaxFileBytes) {
        QJsonObject truncatedObj;
        truncatedObj.insert(QStringLiteral("taskId"), record.taskId);
        truncatedObj.insert(QStringLiteral("backendId"), record.backendId);
        truncatedObj.insert(QStringLiteral("modelId"), record.modelId);
        truncatedObj.insert(QStringLiteral("modelVersion"), record.modelVersion);
        truncatedObj.insert(QStringLiteral("diagnosticLevel"), record.diagnosticLevel);
        truncatedObj.insert(QStringLiteral("stdout"), QStringLiteral("<truncated>"));
        truncatedObj.insert(QStringLiteral("stderr"), QStringLiteral("<truncated>"));
        truncatedObj.insert(QStringLiteral("truncated"), true);
        data = QJsonDocument(truncatedObj).toJson(QJsonDocument::Indented);
        truncated = true;
    }
    QDir dir = QFileInfo(path).dir();
    qint64 total = 0;
    const QStringList files = dir.entryList({QStringLiteral("*.json")}, QDir::Files);
    for (const QString &fileName : files) total += QFileInfo(dir.filePath(fileName)).size();
    const qint64 oldSize = QFileInfo(path).size();
    total -= oldSize;
    if (m_diagnosticsMaxTotalBytes > 0 && total + data.size() > m_diagnosticsMaxTotalBytes) {
        if (errorOut) *errorOut = QStringLiteral("Diagnostics toplam kotası aşıldı.");
        return false;
    }
    Q_UNUSED(truncated);
    return writeBytesAtomic(path, data, errorOut);
}

void ZepicaStore::setDiagnosticQuotas(qint64 maxFileBytes, qint64 maxTotalBytes)
{
    m_diagnosticsMaxFileBytes = maxFileBytes;
    m_diagnosticsMaxTotalBytes = maxTotalBytes;
}

bool ZepicaStore::deleteDiagnostic(const QString &taskId, QString *errorOut) const
{
    const QString path = diagnosticPath(taskId);
    if (path.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz diagnostics task ID.");
        return false;
    }
    QFile file(path);
    if (!file.exists() || file.remove()) return true;
    if (errorOut) *errorOut = file.errorString();
    return false;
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

bool ZepicaStore::savePngBytesAtomic(const QByteArray &pngBytes,
                                     const QString &filePath,
                                     QString *diskSha256Out,
                                     QString *errorOut) const
{
    if (pngBytes.isEmpty() || !pngBytes.startsWith("\x89PNG")) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz veya boş PNG bayt verisi.");
        return false;
    }
    if (!writeBytesAtomic(filePath, pngBytes, errorOut)) {
        return false;
    }

    // Re-read saved file from disk and compute SHA-256 directly from persisted bytes
    QFile readBack(filePath);
    if (!readBack.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Kaydedilen PNG dosyası geri okunamadı: %1").arg(readBack.errorString());
        }
        return false;
    }
    const QByteArray persisted = readBack.readAll();
    readBack.close();
    if (persisted.isEmpty() || !persisted.startsWith("\x89PNG")) {
        if (errorOut) *errorOut = QStringLiteral("Diskten geri okunan PNG geçersiz.");
        return false;
    }
    if (diskSha256Out) {
        *diskSha256Out = QString::fromLatin1(
            QCryptographicHash::hash(persisted, QCryptographicHash::Sha256).toHex());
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
