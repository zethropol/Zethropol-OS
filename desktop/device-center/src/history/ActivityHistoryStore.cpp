#include "history/ActivityHistoryStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

namespace {

QJsonObject recordToJson(const ActivityRecord &r)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("eventId"), r.eventId);
    obj.insert(QStringLiteral("timestampUtc"), r.timestampUtc.toUTC().toString(Qt::ISODateWithMs));
    obj.insert(QStringLiteral("deviceId"), r.deviceId);
    obj.insert(QStringLiteral("module"), r.module);
    obj.insert(QStringLiteral("actionType"), r.actionType);
    obj.insert(QStringLiteral("outcome"), activityOutcomeToString(r.outcome));
    obj.insert(QStringLiteral("summary"), r.summary);
    obj.insert(QStringLiteral("privacyClass"), activityPrivacyClassToString(r.privacyClass));
    if (!r.metadata.isEmpty()) {
        obj.insert(QStringLiteral("metadata"), QJsonObject::fromVariantMap(r.metadata));
    }
    return obj;
}

bool recordFromJson(const QJsonObject &obj, ActivityRecord &out)
{
    out.eventId = obj.value(QStringLiteral("eventId")).toString();
    out.timestampUtc = QDateTime::fromString(obj.value(QStringLiteral("timestampUtc")).toString(), Qt::ISODateWithMs).toUTC();
    if (!out.timestampUtc.isValid()) {
        out.timestampUtc = QDateTime::fromString(obj.value(QStringLiteral("timestampUtc")).toString(), Qt::ISODate).toUTC();
    }
    out.deviceId = obj.value(QStringLiteral("deviceId")).toString();
    out.module = obj.value(QStringLiteral("module")).toString();
    out.actionType = obj.value(QStringLiteral("actionType")).toString();
    out.outcome = activityOutcomeFromString(obj.value(QStringLiteral("outcome")).toString());
    out.summary = obj.value(QStringLiteral("summary")).toString();
    out.privacyClass = activityPrivacyClassFromString(obj.value(QStringLiteral("privacyClass")).toString());
    if (obj.value(QStringLiteral("metadata")).isObject()) {
        out.metadata = obj.value(QStringLiteral("metadata")).toObject().toVariantMap();
    }
    return !out.eventId.isEmpty() && !out.module.isEmpty() && !out.actionType.isEmpty();
}

} // namespace

ActivityHistoryStore::ActivityHistoryStore(const QString &storageDir)
    : m_storageDir(storageDir.isEmpty()
                       ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                       : storageDir)
{
}

QString ActivityHistoryStore::historyFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("activity_history.json"));
}

ActivityStoreLoadResult ActivityHistoryStore::load(QList<ActivityRecord> &outRecords)
{
    outRecords.clear();
    ActivityStoreLoadResult res;
    const QString path = historyFilePath();

    QFile file(path);
    if (!file.exists()) {
        res.ok = true;
        res.fileMissing = true;
        m_protected = false;
        return res;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        res.ok = false;
        res.errorMessage = QStringLiteral("İşlem geçmişi okunamadı: %1").arg(file.errorString());
        return res;
    }

    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Bozuk activity_history.json: %1").arg(parseErr.errorString());
        m_protected = true;
        return res;
    }

    const QJsonObject root = doc.object();
    const int schema = root.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (schema != kSchemaVersion) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Desteklenmeyen activity_history şema sürümü: %1").arg(schema);
        m_protected = true;
        return res;
    }

    if (!root.value(QStringLiteral("records")).isArray()) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Geçersiz records dizisi.");
        m_protected = true;
        return res;
    }

    const QJsonArray arr = root.value(QStringLiteral("records")).toArray();
    outRecords.reserve(arr.size());
    for (const auto &v : arr) {
        if (!v.isObject()) continue;
        ActivityRecord r;
        if (recordFromJson(v.toObject(), r)) {
            outRecords.append(r);
        }
    }

    m_protected = false;
    res.ok = true;
    return res;
}

bool ActivityHistoryStore::save(const QList<ActivityRecord> &records,
                                QString *errorOut,
                                bool forceOverwrite)
{
    const QString path = historyFilePath();
    if (!forceOverwrite && m_protected) {
        if (errorOut) {
            *errorOut = QStringLiteral("Bozuk veya desteklenmeyen şemalı activity_history.json koruma altında; üzerine yazılmadı.");
        }
        return false;
    }

    QDir().mkpath(m_storageDir);
    QJsonArray arr;
    for (const auto &r : records) {
        arr.append(recordToJson(r));
    }
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    root.insert(QStringLiteral("records"), arr);

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }
    m_protected = false;
    return true;
}

} // namespace zethropol::devicecenter
