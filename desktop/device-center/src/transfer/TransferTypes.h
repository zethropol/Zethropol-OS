#pragma once

#include "core/DeviceTypes.h"

#include <QDateTime>
#include <QString>

namespace zethropol::devicecenter {

enum class TransferState {
    Pending,
    Preparing,
    WaitingForConnection,
    Transferring,
    Paused,
    Cancelling,
    Completed,
    Failed,
    Cancelled
};

inline bool isTransferActiveState(TransferState st) noexcept
{
    return st == TransferState::Pending
           || st == TransferState::Preparing
           || st == TransferState::WaitingForConnection
           || st == TransferState::Transferring
           || st == TransferState::Paused
           || st == TransferState::Cancelling;
}

inline QString transferStateToString(TransferState st)
{
    switch (st) {
    case TransferState::Pending: return QStringLiteral("pending");
    case TransferState::Preparing: return QStringLiteral("preparing");
    case TransferState::WaitingForConnection: return QStringLiteral("waiting_for_connection");
    case TransferState::Transferring: return QStringLiteral("transferring");
    case TransferState::Paused: return QStringLiteral("paused");
    case TransferState::Cancelling: return QStringLiteral("cancelling");
    case TransferState::Completed: return QStringLiteral("completed");
    case TransferState::Failed: return QStringLiteral("failed");
    case TransferState::Cancelled: return QStringLiteral("cancelled");
    }
    return QStringLiteral("pending");
}

inline QString transferStateToUserLabel(TransferState st)
{
    switch (st) {
    case TransferState::Pending: return QStringLiteral("Bekliyor");
    case TransferState::Preparing: return QStringLiteral("Hazırlanıyor");
    case TransferState::WaitingForConnection: return QStringLiteral("Bağlantı Bekleniyor");
    case TransferState::Transferring: return QStringLiteral("Aktarılıyor");
    case TransferState::Paused: return QStringLiteral("Duraklatıldı");
    case TransferState::Cancelling: return QStringLiteral("İptal Ediliyor");
    case TransferState::Completed: return QStringLiteral("Tamamlandı");
    case TransferState::Failed: return QStringLiteral("Başarısız");
    case TransferState::Cancelled: return QStringLiteral("İptal Edildi");
    }
    return QStringLiteral("Bekliyor");
}

struct TransferItem {
    QString transferId;
    QString sourceDeviceId;
    QString targetDeviceId;
    TransportType transport = TransportType::KdeConnect;
    QString transportDeviceId;
    QString localFilePath;
    QString remoteTargetPath;
    QString fileName;
    qint64 totalBytes = 0;
    qint64 transferredBytes = 0;
    double speedBytesPerSec = -1.0; // -1 = not measured (never faked)
    int etaSeconds = -1;            // -1 = not measured (never faked)
    TransferState state = TransferState::Pending;
    bool supportsResume = false;
    bool overwriteConfirmed = false;
    QString errorMessage;
    QDateTime createdAtUtc;
    QDateTime updatedAtUtc;
};

} // namespace zethropol::devicecenter
