#include "AnchaStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::ancha {

namespace {

QJsonObject jobToJson(const AnchaJob &j)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), j.id);
    o.insert(QStringLiteral("pipelineId"), j.pipelineId);
    o.insert(QStringLiteral("stepIndex"), j.stepIndex);
    o.insert(QStringLiteral("dependsOnJobId"), j.dependsOnJobId);
    o.insert(QStringLiteral("schema"), j.schema);
    o.insert(QStringLiteral("subsystem"), j.subsystem);
    o.insert(QStringLiteral("modelId"), j.modelId);
    o.insert(QStringLiteral("priority"), priorityToString(j.priority));
    o.insert(QStringLiteral("status"), statusToString(j.status));
    o.insert(QStringLiteral("payload"), j.payload);
    o.insert(QStringLiteral("result"), j.result);
    o.insert(QStringLiteral("errorMessage"), j.errorMessage);
    o.insert(QStringLiteral("retryCount"), j.retryCount);
    o.insert(QStringLiteral("maxRetries"), j.maxRetries);
    o.insert(QStringLiteral("createdAt"), j.createdAt);
    o.insert(QStringLiteral("updatedAt"), j.updatedAt);
    return o;
}

AnchaJob jobFromJson(const QJsonObject &o)
{
    AnchaJob j;
    j.id = o.value(QStringLiteral("id")).toString();
    j.pipelineId = o.value(QStringLiteral("pipelineId")).toString();
    j.stepIndex = o.value(QStringLiteral("stepIndex")).toInt(0);
    j.dependsOnJobId = o.value(QStringLiteral("dependsOnJobId")).toString();
    j.schema = o.value(QStringLiteral("schema")).toString();
    j.subsystem = o.value(QStringLiteral("subsystem")).toString();
    j.modelId = o.value(QStringLiteral("modelId")).toString();
    j.priority = priorityFromString(o.value(QStringLiteral("priority")).toString());
    j.status = statusFromString(o.value(QStringLiteral("status")).toString());
    j.payload = o.value(QStringLiteral("payload")).toObject();
    j.result = o.value(QStringLiteral("result")).toObject();
    j.errorMessage = o.value(QStringLiteral("errorMessage")).toString();
    j.retryCount = o.value(QStringLiteral("retryCount")).toInt(0);
    j.maxRetries = o.value(QStringLiteral("maxRetries")).toInt(2);
    j.createdAt = o.value(QStringLiteral("createdAt")).toString();
    j.updatedAt = o.value(QStringLiteral("updatedAt")).toString();
    return j;
}

QJsonObject modelToJson(const ModelWorkerInfo &m)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), m.id);
    o.insert(QStringLiteral("displayName"), m.displayName);
    o.insert(QStringLiteral("subsystem"), m.subsystem);
    o.insert(QStringLiteral("schemaVersion"), m.schemaVersion);
    o.insert(QStringLiteral("endpoint"), m.endpoint);
    QJsonArray caps;
    for (const QString &c : m.capabilities) caps.append(c);
    o.insert(QStringLiteral("capabilities"), caps);
    o.insert(QStringLiteral("vramMbRequired"), m.vramMbRequired);
    o.insert(QStringLiteral("ramMbRequired"), m.ramMbRequired);
    o.insert(QStringLiteral("maxConcurrentJobs"), m.maxConcurrentJobs);
    o.insert(QStringLiteral("healthy"), m.healthy);
    return o;
}

ModelWorkerInfo modelFromJson(const QJsonObject &o)
{
    ModelWorkerInfo m;
    m.id = o.value(QStringLiteral("id")).toString();
    m.displayName = o.value(QStringLiteral("displayName")).toString();
    m.subsystem = o.value(QStringLiteral("subsystem")).toString();
    m.schemaVersion = o.value(QStringLiteral("schemaVersion")).toString();
    m.endpoint = o.value(QStringLiteral("endpoint")).toString();
    const QJsonArray caps = o.value(QStringLiteral("capabilities")).toArray();
    for (const QJsonValue &v : caps) {
        if (v.isString()) m.capabilities.append(v.toString());
    }
    m.vramMbRequired = o.value(QStringLiteral("vramMbRequired")).toInt(2048);
    m.ramMbRequired = o.value(QStringLiteral("ramMbRequired")).toInt(2048);
    m.maxConcurrentJobs = o.value(QStringLiteral("maxConcurrentJobs")).toInt(1);
    m.healthy = o.value(QStringLiteral("healthy")).toBool(true);
    return m;
}

} // namespace

QString AnchaStore::defaultBaseDataDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!base.isEmpty()) {
        return QDir(base).filePath(QStringLiteral("zethropol-ancha"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-ancha"));
}

AnchaStore::AnchaStore(const QString &baseDataDir)
    : m_baseDataDir(baseDataDir.trimmed().isEmpty() ? defaultBaseDataDir() : baseDataDir.trimmed())
{
}

QString AnchaStore::baseDataDir() const
{
    return m_baseDataDir;
}

void AnchaStore::setBaseDataDir(const QString &dir)
{
    m_baseDataDir = dir.trimmed().isEmpty() ? defaultBaseDataDir() : dir.trimmed();
}

QString AnchaStore::stateFilePath() const
{
    return QDir(m_baseDataDir).filePath(QStringLiteral("state.json"));
}

bool AnchaStore::loadState(QVector<AnchaJob> &outJobs,
                           QVector<ModelWorkerInfo> &outModels,
                           ExecutionProfile *outProfile,
                           QString *errorOut) const
{
    outJobs.clear();
    outModels = defaultModelRegistry();
    if (outProfile) *outProfile = ExecutionProfile::DevPc;
    if (errorOut) errorOut->clear();

    QFile file(stateFilePath());
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("ANCHA durum dosyası okunamadı: %1").arg(file.errorString());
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
        if (errorOut) *errorOut = QStringLiteral("ANCHA durum dosyası geçersiz JSON içeriyor: %1").arg(parseError.errorString());
        return false;
    }

    const QJsonObject root = doc.object();
    if (outProfile && root.contains(QStringLiteral("executionProfile"))) {
        bool ok = false;
        const ExecutionProfile loaded = executionProfileFromString(
            root.value(QStringLiteral("executionProfile")).toString(), &ok);
        if (ok) *outProfile = loaded;
    }
    const QJsonArray modelsArr = root.value(QStringLiteral("models")).toArray();
    if (!modelsArr.isEmpty()) {
        outModels.clear();
        for (const QJsonValue &v : modelsArr) {
            if (v.isObject()) {
                const ModelWorkerInfo m = modelFromJson(v.toObject());
                if (!m.id.isEmpty()) outModels.push_back(m);
            }
        }
    }

    const QJsonArray jobsArr = root.value(QStringLiteral("jobs")).toArray();
    outJobs.reserve(jobsArr.size());
    for (const QJsonValue &v : jobsArr) {
        if (v.isObject()) {
            const AnchaJob j = jobFromJson(v.toObject());
            if (!j.id.isEmpty()) outJobs.push_back(j);
        }
    }
    return true;
}

bool AnchaStore::saveState(const QVector<AnchaJob> &jobs,
                           const QVector<ModelWorkerInfo> &models,
                           ExecutionProfile profile,
                           QString *errorOut) const
{
    if (errorOut) errorOut->clear();

    const QFileInfo fi(stateFilePath());
    QDir dir = fi.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) *errorOut = QStringLiteral("Veri dizini oluşturulamadı: %1").arg(dir.absolutePath());
        return false;
    }

    QJsonArray modelsArr;
    for (const ModelWorkerInfo &m : models) modelsArr.append(modelToJson(m));

    QJsonArray jobsArr;
    for (const AnchaJob &j : jobs) jobsArr.append(jobToJson(j));

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("subsystem"), QStringLiteral("ANCHA"));
    root.insert(QStringLiteral("executionProfile"), executionProfileToString(profile));
    root.insert(QStringLiteral("models"), modelsArr);
    root.insert(QStringLiteral("jobs"), jobsArr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile sf(stateFilePath());
    if (!sf.open(QIODevice::WriteOnly)) {
        if (errorOut) *errorOut = QStringLiteral("ANCHA durum dosyası açılamadı: %1").arg(sf.errorString());
        return false;
    }
    if (sf.write(payload) != payload.size()) {
        sf.cancelWriting();
        if (errorOut) *errorOut = QStringLiteral("ANCHA durum verisi yazılamadı: %1").arg(sf.errorString());
        return false;
    }
    if (!sf.commit()) {
        if (errorOut) *errorOut = QStringLiteral("ANCHA durum dosyası atomik kaydedilemedi: %1").arg(sf.errorString());
        return false;
    }
    return true;
}

} // namespace zethropol::ancha
