#pragma once

#include "core/DeviceTypes.h"

#include <QDateTime>
#include <QList>
#include <QString>

namespace zethropol::devicecenter {

struct StorageCapabilities {
    QString platformName;
    bool canReadCapacity = false;
    bool canListFiles = false;
    bool canDeleteUserFiles = false;
    bool canAnalyzeLargeFiles = false;
};

struct StorageSummary {
    QString deviceId;
    qint64 totalBytes = -1; // -1 = unknown / inaccessible (never faked)
    qint64 usedBytes = -1;
    qint64 freeBytes = -1;
    double usagePercent = -1.0; // -1.0 = unknown
    bool isStale = false;
    QString source;
    QDateTime updatedAtUtc;
};

struct StorageFileEntry {
    QString path;
    QString name;
    qint64 sizeBytes = -1;
    bool isDir = false;
    QString category; // "media" | "documents" | "archives" | "temp" | "other"
    bool isSystemProtected = false;
};

struct CleanupSuggestion {
    QString path;
    qint64 sizeBytes = 0;
    QString reason;
    QString warning = QStringLiteral("Bu silme işlemi geri alınamayabilir.");
};

} // namespace zethropol::devicecenter
