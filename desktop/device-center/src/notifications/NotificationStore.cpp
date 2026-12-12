#include "notifications/NotificationStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

namespace {

QJsonObject eventToJson(const NotificationEvent &e)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("eventId"), e.eventId);
    obj.insert(QStringLiteral("sourceModule"), e.sourceModule);
    obj.insert(QStringLiteral("deviceId"), e.deviceId);
    obj.insert(QStringLiteral("category"), notificationCategoryToString(e.category));
    obj.insert(QStringLiteral("severity"), notificationSeverityToString(e.severity));
    obj.insert(QStringLiteral("timestamp"), e.timestamp.toUTC().toString(Qt::ISODateWithMs));
    obj.insert(QStringLiteral("title"), e.title);
    obj.insert(QStringLiteral("description"), e.description);
    obj.insert(QStringLiteral("toastSummary"), e.toastSummary);
    obj.insert(QStringLiteral("relatedAction"), notificationActionToString(e.relatedAction));
    obj.insert(QStringLiteral("actionTarget"), e.actionTarget);
    obj.insert(QStringLiteral("readState"), notificationReadStateToString(e.readState));
    obj.insert(QStringLiteral("groupingKey"), e.groupingKey);
    obj.insert(QStringLiteral("privacyClass"), notificationPrivacyClassToString(e.privacyClass));
    obj.insert(QStringLiteral("toastDismissed"), e.toastDismissed);
    return obj;
}

bool eventFromJson(const QJsonObject &obj, NotificationEvent &out)
{
    if (!obj.contains(QStringLiteral("eventId")) || !obj.contains(QStringLiteral("title"))) {
        return false;
    }
    out.eventId = obj.value(QStringLiteral("eventId")).toString();
    out.sourceModule = obj.value(QStringLiteral("sourceModule")).toString();
    out.deviceId = obj.value(QStringLiteral("deviceId")).toString();
    out.category = notificationCategoryFromString(obj.value(QStringLiteral("category")).toString());
    out.severity = notificationSeverityFromString(obj.value(QStringLiteral("severity")).toString());
    out.timestamp = QDateTime::fromString(obj.value(QStringLiteral("timestamp")).toString(), Qt::ISODateWithMs).toUTC();
    if (!out.timestamp.isValid()) {
        out.timestamp = QDateTime::fromString(obj.value(QStringLiteral("timestamp")).toString(), Qt::ISODate).toUTC();
    }
    out.title = obj.value(QStringLiteral("title")).toString();
    out.description = obj.value(QStringLiteral("description")).toString();
    out.toastSummary = obj.value(QStringLiteral("toastSummary")).toString();
    out.relatedAction = notificationActionFromString(obj.value(QStringLiteral("relatedAction")).toString());
    out.actionTarget = obj.value(QStringLiteral("actionTarget")).toString();
    out.readState = notificationReadStateFromString(obj.value(QStringLiteral("readState")).toString());
    out.groupingKey = obj.value(QStringLiteral("groupingKey")).toString();
    out.privacyClass = notificationPrivacyClassFromString(obj.value(QStringLiteral("privacyClass")).toString());
    out.toastDismissed = obj.value(QStringLiteral("toastDismissed")).toBool(false);
    return !out.eventId.isEmpty();
}

QJsonObject ruleToJson(const ScheduledProfileRule &r)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("ruleId"), r.ruleId);
    obj.insert(QStringLiteral("name"), r.name);
    obj.insert(QStringLiteral("enabled"), r.enabled);
    obj.insert(QStringLiteral("profile"), notificationProfileToString(r.profile));
    QJsonArray days;
    for (int d : r.daysOfWeek) {
        days.append(d);
    }
    obj.insert(QStringLiteral("daysOfWeek"), days);
    obj.insert(QStringLiteral("startTime"), r.startTime.toString(QStringLiteral("HH:mm:ss")));
    obj.insert(QStringLiteral("endTime"), r.endTime.toString(QStringLiteral("HH:mm:ss")));
    obj.insert(QStringLiteral("timeZoneId"), QString::fromUtf8(r.timeZoneId));
    return obj;
}

bool ruleFromJson(const QJsonObject &obj, ScheduledProfileRule &out)
{
    out.ruleId = obj.value(QStringLiteral("ruleId")).toString();
    out.name = obj.value(QStringLiteral("name")).toString();
    out.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
    out.profile = notificationProfileFromString(obj.value(QStringLiteral("profile")).toString());
    out.daysOfWeek.clear();
    for (const auto &v : obj.value(QStringLiteral("daysOfWeek")).toArray()) {
        const int d = v.toInt(0);
        if (d >= 1 && d <= 7) {
            out.daysOfWeek.insert(d);
        }
    }
    out.startTime = QTime::fromString(obj.value(QStringLiteral("startTime")).toString(), QStringLiteral("HH:mm:ss"));
    if (!out.startTime.isValid()) {
        out.startTime = QTime::fromString(obj.value(QStringLiteral("startTime")).toString(), QStringLiteral("HH:mm"));
    }
    out.endTime = QTime::fromString(obj.value(QStringLiteral("endTime")).toString(), QStringLiteral("HH:mm:ss"));
    if (!out.endTime.isValid()) {
        out.endTime = QTime::fromString(obj.value(QStringLiteral("endTime")).toString(), QStringLiteral("HH:mm"));
    }
    out.timeZoneId = obj.value(QStringLiteral("timeZoneId")).toString().toUtf8();
    return !out.ruleId.isEmpty() && out.startTime.isValid() && out.endTime.isValid();
}

} // namespace

NotificationStore::NotificationStore(const QString &storageDir)
    : m_storageDir(storageDir.isEmpty()
                       ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                       : storageDir)
{
}

QString NotificationStore::notificationsFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("notifications.json"));
}

QString NotificationStore::securityEventsFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("security_events.json"));
}

QString NotificationStore::policyFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("notification_policy.json"));
}

NotificationStoreLoadResult NotificationStore::loadEventsFile(const QString &path,
                                                              QList<NotificationEvent> &outEvents)
{
    outEvents.clear();
    NotificationStoreLoadResult res;

    QFile file(path);
    if (!file.exists()) {
        res.ok = true;
        res.fileMissing = true;
        m_protectedFiles.remove(path);
        return res;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        res.ok = false;
        res.errorMessage = QStringLiteral("Dosya okunamadı: %1").arg(file.errorString());
        return res;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Bozuk JSON (%1): %2").arg(path, parseError.errorString());
        m_protectedFiles.insert(path);
        return res;
    }

    const QJsonObject root = doc.object();
    const int schema = root.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (schema != kSchemaVersion) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Desteklenmeyen şema sürümü: %1").arg(schema);
        m_protectedFiles.insert(path);
        return res;
    }

    if (!root.value(QStringLiteral("events")).isArray()) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Geçersiz olay dizisi yapısı.");
        m_protectedFiles.insert(path);
        return res;
    }

    const QJsonArray arr = root.value(QStringLiteral("events")).toArray();
    outEvents.reserve(arr.size());
    for (const auto &v : arr) {
        if (!v.isObject()) {
            continue;
        }
        NotificationEvent e;
        if (eventFromJson(v.toObject(), e)) {
            outEvents.append(e);
        }
    }

    m_protectedFiles.remove(path);
    res.ok = true;
    return res;
}

NotificationStoreLoadResult NotificationStore::loadNormalEvents(QList<NotificationEvent> &outEvents)
{
    return loadEventsFile(notificationsFilePath(), outEvents);
}

NotificationStoreLoadResult NotificationStore::loadSecurityEvents(QList<NotificationEvent> &outEvents)
{
    return loadEventsFile(securityEventsFilePath(), outEvents);
}

NotificationStoreLoadResult NotificationStore::loadPolicy(NotificationPolicyState &outPolicy)
{
    outPolicy = NotificationPolicyState{};
    NotificationStoreLoadResult res;
    const QString path = policyFilePath();

    QFile file(path);
    if (!file.exists()) {
        res.ok = true;
        res.fileMissing = true;
        m_protectedFiles.remove(path);
        return res;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        res.ok = false;
        res.errorMessage = QStringLiteral("Politika dosyası okunamadı: %1").arg(file.errorString());
        return res;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Bozuk politika JSON'u: %1").arg(parseError.errorString());
        m_protectedFiles.insert(path);
        return res;
    }

    const QJsonObject root = doc.object();
    const int schema = root.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (schema != kSchemaVersion) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Desteklenmeyen politika şeması: %1").arg(schema);
        m_protectedFiles.insert(path);
        return res;
    }

    outPolicy.profile = notificationProfileFromString(root.value(QStringLiteral("profile")).toString());
    outPolicy.manualOverride = root.value(QStringLiteral("manualOverride")).toBool(false);
    outPolicy.soundEnabled = root.value(QStringLiteral("soundEnabled")).toBool(true);
    outPolicy.maskSensitiveFilenamesInToast = root.value(QStringLiteral("maskSensitiveFilenamesInToast")).toBool(true);

    const QJsonObject filtersObj = root.value(QStringLiteral("filters")).toObject();
    for (const auto &v : filtersObj.value(QStringLiteral("mutedDeviceIds")).toArray()) {
        const QString id = v.toString();
        if (!id.isEmpty()) {
            outPolicy.filters.mutedDeviceIds.insert(id);
        }
    }
    for (const auto &v : filtersObj.value(QStringLiteral("disabledCategories")).toArray()) {
        bool ok = false;
        const auto cat = notificationCategoryFromString(v.toString(), &ok);
        if (ok) {
            outPolicy.filters.disabledCategories.insert(cat);
        }
    }
    outPolicy.filters.minimumSeverity = notificationSeverityFromString(
        filtersObj.value(QStringLiteral("minimumSeverity")).toString());

    for (const auto &v : root.value(QStringLiteral("scheduledRules")).toArray()) {
        if (!v.isObject()) {
            continue;
        }
        ScheduledProfileRule r;
        if (ruleFromJson(v.toObject(), r)) {
            outPolicy.scheduledRules.append(r);
        }
    }

    m_protectedFiles.remove(path);
    res.ok = true;
    return res;
}

bool NotificationStore::writeJsonAtomic(const QString &path, const QByteArray &data,
                                        QString *errorOut, bool forceOverwrite)
{
    if (!forceOverwrite && m_protectedFiles.contains(path)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Bozuk veya desteklenmeyen şemalı dosya koruma altında; üzerine yazılmadı: %1").arg(path);
        }
        return false;
    }

    QDir().mkpath(m_storageDir);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = file.errorString();
        }
        return false;
    }
    if (file.write(data) != data.size() || !file.commit()) {
        if (errorOut) {
            *errorOut = file.errorString();
        }
        return false;
    }
    m_protectedFiles.remove(path);
    return true;
}

bool NotificationStore::saveEventsFile(const QString &path, const QList<NotificationEvent> &events,
                                       QString *errorOut, bool forceOverwrite)
{
    QJsonArray arr;
    for (const auto &e : events) {
        arr.append(eventToJson(e));
    }
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    root.insert(QStringLiteral("events"), arr);
    return writeJsonAtomic(path, QJsonDocument(root).toJson(QJsonDocument::Indented), errorOut, forceOverwrite);
}

bool NotificationStore::saveNormalEvents(const QList<NotificationEvent> &events,
                                         QString *errorOut, bool forceOverwrite)
{
    return saveEventsFile(notificationsFilePath(), events, errorOut, forceOverwrite);
}

bool NotificationStore::saveSecurityEvents(const QList<NotificationEvent> &events,
                                           QString *errorOut, bool forceOverwrite)
{
    return saveEventsFile(securityEventsFilePath(), events, errorOut, forceOverwrite);
}

bool NotificationStore::savePolicy(const NotificationPolicyState &policy,
                                   QString *errorOut, bool forceOverwrite)
{
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    root.insert(QStringLiteral("profile"), notificationProfileToString(policy.profile));
    root.insert(QStringLiteral("manualOverride"), policy.manualOverride);
    root.insert(QStringLiteral("soundEnabled"), policy.soundEnabled);
    root.insert(QStringLiteral("maskSensitiveFilenamesInToast"), policy.maskSensitiveFilenamesInToast);

    QJsonObject filtersObj;
    QJsonArray muted;
    for (const auto &id : policy.filters.mutedDeviceIds) {
        muted.append(id);
    }
    filtersObj.insert(QStringLiteral("mutedDeviceIds"), muted);
    QJsonArray disabledCats;
    for (const auto &cat : policy.filters.disabledCategories) {
        disabledCats.append(notificationCategoryToString(cat));
    }
    filtersObj.insert(QStringLiteral("disabledCategories"), disabledCats);
    filtersObj.insert(QStringLiteral("minimumSeverity"),
                      notificationSeverityToString(policy.filters.minimumSeverity));
    root.insert(QStringLiteral("filters"), filtersObj);

    QJsonArray rulesArr;
    for (const auto &r : policy.scheduledRules) {
        rulesArr.append(ruleToJson(r));
    }
    root.insert(QStringLiteral("scheduledRules"), rulesArr);

    return writeJsonAtomic(policyFilePath(), QJsonDocument(root).toJson(QJsonDocument::Indented), errorOut, forceOverwrite);
}

} // namespace zethropol::devicecenter
