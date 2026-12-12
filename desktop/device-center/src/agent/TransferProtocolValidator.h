#pragma once

#include "zethropol_agent_transfer_v1.pb.h"

#include <QByteArray>
#include <QString>

namespace zethropol::devicecenter::agent {

/**
 * Pure protocol-level validation and boundary constants for Stage 2.5.1 file transfer v1.
 */
struct TransferProtocolValidator {
    static constexpr quint32 kProtocolVersionV1 = 1;
    static constexpr quint32 kDefaultChunkSize = 65536;       // 64 KiB
    static constexpr quint32 kMaxChunkSize = 65536;           // 64 KiB
    static constexpr int kMaxWireFrameBytes = 131072;         // 128 KiB
    static constexpr int kMaxConcurrentTransfersPerDevice = 1;
    static constexpr int kMaxFileNameBytes = 255;
    static constexpr quint32 kDefaultWindowCredits = 4;
    static constexpr quint32 kMaxWindowCredits = 16;
    static constexpr int kAckTimeoutMs = 15000;

    static bool isSafeBaseFileName(const QString &name)
    {
        if (name.isEmpty() || name == QLatin1String(".") || name == QLatin1String("..")) {
            return false;
        }
        if (name.toUtf8().size() > kMaxFileNameBytes) {
            return false;
        }
        for (const QChar ch : name) {
            if (ch == QLatin1Char('/') || ch == QLatin1Char('\\') || ch.unicode() < 0x20 || ch.unicode() == 0x7F) {
                return false;
            }
        }
        return !name.contains(QStringLiteral(".."));
    }

    static bool validateWireFrameSize(int byteCount) noexcept
    {
        return byteCount > 0 && byteCount <= kMaxWireFrameBytes;
    }

    static bool validateOffer(const zethropol::agent::transfer::v1::TransferOffer &offer)
    {
        if (offer.transfer_id().size() != 16 || offer.conn_session_id().size() != 16) {
            return false;
        }
        if (offer.direction() == zethropol::agent::transfer::v1::TRANSFER_DIRECTION_UNSPECIFIED) {
            return false;
        }
        if (!isSafeBaseFileName(QString::fromStdString(offer.file_name()))) {
            return false;
        }
        if (offer.chunk_size() == 0 || offer.chunk_size() > kMaxChunkSize) {
            return false;
        }
        if (offer.expected_sha256().size() != 32) {
            return false;
        }
        return true;
    }

    static bool validateResumeOffset(quint64 resumeOffset, quint64 totalBytes) noexcept
    {
        return resumeOffset <= totalBytes;
    }

    static bool validateChunk(const zethropol::agent::transfer::v1::TransferChunk &chunk,
                              quint64 expectedOffset,
                              quint64 totalBytes,
                              quint32 chunkSize)
    {
        if (chunk.transfer_id().size() != 16) {
            return false;
        }
        const quint64 dataLen = static_cast<quint64>(chunk.data().size());
        if (dataLen == 0 || dataLen > chunkSize || dataLen > kMaxChunkSize) {
            return false;
        }
        if (chunk.offset() != expectedOffset) {
            return false;
        }
        if (chunk.offset() + dataLen > totalBytes) {
            return false;
        }
        const bool isFinalChunk = (chunk.offset() + dataLen == totalBytes);
        if (!isFinalChunk && dataLen != chunkSize) {
            return false;
        }
        return true;
    }
};

} // namespace zethropol::devicecenter::agent
