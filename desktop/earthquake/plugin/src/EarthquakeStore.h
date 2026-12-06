#pragma once

#include "EarthquakeTypes.h"

#include <QString>
#include <QVector>

namespace zethropol::earthquake {

struct NotifiedEventRecord
{
    QString eventId;
    QDateTime notifiedAtUtc;
};

struct EarthquakeCacheSnapshot
{
    bool valid = false;
    QDateTime savedAtUtc;
    bool truncated24h = false;
    QVector<QuakeEvent> events;
    QVector<NotifiedEventRecord> notifiedEvents;
};

/// Atomic local JSON cache under QStandardPaths::AppDataLocation (with test override).
class EarthquakeStore
{
public:
    explicit EarthquakeStore(const QString &storageDirOverride = QString());

    QString cacheFilePath() const;
    EarthquakeCacheSnapshot load() const;
    bool save(const QVector<QuakeEvent> &events,
              const QDateTime &savedAtUtc,
              bool truncated24h,
              const QVector<NotifiedEventRecord> &notifiedEvents = {}) const;

private:
    QString m_storageDir;
};

} // namespace zethropol::earthquake
