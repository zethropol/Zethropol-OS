#include "EarthquakeStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::earthquake {

EarthquakeStore::EarthquakeStore(const QString &storageDirOverride)
{
    if (!storageDirOverride.trimmed().isEmpty()) {
        m_storageDir = storageDirOverride.trimmed();
    } else {
        const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        m_storageDir = base.isEmpty()
            ? QDir::homePath() + QStringLiteral("/.local/share/zethropol-earthquake")
            : base + QStringLiteral("/earthquake");
    }
}

QString EarthquakeStore::cacheFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("cache.json"));
}

EarthquakeCacheSnapshot EarthquakeStore::load() const
{
    EarthquakeCacheSnapshot snapshot;
    QFile file(cacheFilePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return snapshot;
    }

    const QByteArray raw = file.read(4 * 1024 * 1024);
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return snapshot;
    }

    const QJsonObject root = doc.object();
    const QJsonArray arr = root.value(QStringLiteral("events")).toArray();
    snapshot.events.reserve(arr.size());
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            continue;
        }
        bool ok = false;
        QuakeEvent ev = quakeEventFromJson(v.toObject(), &ok);
        if (ok) {
            snapshot.events.append(std::move(ev));
        }
    }
    snapshot.savedAtUtc = parseAfadUtcDateTime(root.value(QStringLiteral("savedAtUtc")).toString());
    snapshot.truncated24h = root.value(QStringLiteral("truncated24h")).toBool(false);

    const QJsonArray notifiedArr = root.value(QStringLiteral("notifiedEvents")).toArray();
    snapshot.notifiedEvents.reserve(notifiedArr.size());
    for (const QJsonValue &nv : notifiedArr) {
        if (!nv.isObject()) {
            continue;
        }
        const QJsonObject no = nv.toObject();
        NotifiedEventRecord rec;
        rec.eventId = no.value(QStringLiteral("eventId")).toString().trimmed();
        rec.notifiedAtUtc = parseAfadUtcDateTime(no.value(QStringLiteral("notifiedAtUtc")).toString());
        if (!rec.eventId.isEmpty() && rec.notifiedAtUtc.isValid()) {
            snapshot.notifiedEvents.append(std::move(rec));
        }
    }

    snapshot.valid = true;
    return snapshot;
}

bool EarthquakeStore::save(const QVector<QuakeEvent> &events,
                           const QDateTime &savedAtUtc,
                           bool truncated24h,
                           const QVector<NotifiedEventRecord> &notifiedEvents) const
{
    QDir dir(m_storageDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("savedAtUtc"),
                (savedAtUtc.isValid() ? savedAtUtc.toUTC() : QDateTime::currentDateTimeUtc())
                    .toString(Qt::ISODateWithMs));
    root.insert(QStringLiteral("truncated24h"), truncated24h);

    QJsonArray arr;
    for (const QuakeEvent &ev : events) {
        if (ev.isValid()) {
            arr.append(quakeEventToJson(ev));
        }
    }
    root.insert(QStringLiteral("events"), arr);

    QJsonArray notifiedArr;
    for (const NotifiedEventRecord &rec : notifiedEvents) {
        if (!rec.eventId.isEmpty() && rec.notifiedAtUtc.isValid()) {
            QJsonObject no;
            no.insert(QStringLiteral("eventId"), rec.eventId);
            no.insert(QStringLiteral("notifiedAtUtc"), rec.notifiedAtUtc.toUTC().toString(Qt::ISODateWithMs));
            notifiedArr.append(no);
        }
    }
    root.insert(QStringLiteral("notifiedEvents"), notifiedArr);

    QSaveFile file(cacheFilePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Compact);
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

} // namespace zethropol::earthquake
