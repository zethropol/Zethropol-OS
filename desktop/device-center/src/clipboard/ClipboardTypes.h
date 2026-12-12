#pragma once

#include "core/DeviceTypes.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QString>
#include <QUuid>

namespace zethropol::devicecenter {

struct ClipboardSyncConfig {
    static constexpr qint64 kDefaultMaxPayloadBytes = 256 * 1024; // 256 KiB
    static constexpr qint64 kDefaultConflictWindowSeconds = 5;

    qint64 maxPayloadBytes = kDefaultMaxPayloadBytes;
    qint64 conflictWindowSeconds = kDefaultConflictWindowSeconds;
};

struct ClipboardChangeMetadata {
    QString originDeviceId;
    QString contentHash; // In-memory SHA-256 hex ONLY; NEVER persisted or logged
    QString changeId;    // UUID
    QDateTime timestampUtc;
    qint64 sizeBytes = 0;
    QString mimeType = QStringLiteral("text/plain");
};

struct ClipboardPayload {
    ClipboardChangeMetadata meta;
    QString text; // In-memory ONLY; NEVER persisted or logged
};

struct ClipboardConflictState {
    bool hasConflict = false;
    ClipboardChangeMetadata localMeta;
    ClipboardPayload remotePayload;
    QString reason;
};

struct ClipboardSendResult {
    bool ok = false;
    bool unsupported = false;
    QString deviceId;
    QString errorMessage;
};

inline QString computeClipboardSha256Hex(const QString &text)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex());
}

inline QString generateClipboardChangeId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace zethropol::devicecenter
