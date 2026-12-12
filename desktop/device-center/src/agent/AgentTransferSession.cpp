#include "agent/AgentTransferSession.h"
#include "agent/AgentCrypto.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStorageInfo>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace zethropol::devicecenter::agent {

namespace tb = zethropol::agent::transfer::v1;

QString AgentTransferSession::resolveReceiveBaseDir(const QString &configuredDefaultDownloadDir,
                                                    const QString &systemDownloadLocation,
                                                    const QString &homePath)
{
    const QString custom = configuredDefaultDownloadDir.trimmed();
    if (!custom.isEmpty()) {
        return QDir::cleanPath(custom);
    }
    const QString cleanHome = QDir::cleanPath(homePath.trimmed());
    const QString cleanSys = QDir::cleanPath(systemDownloadLocation.trimmed());
    if (!cleanSys.isEmpty() && cleanSys != cleanHome) {
        return cleanSys;
    }
    if (!cleanHome.isEmpty()) {
        return QDir(cleanHome).filePath(QStringLiteral("Downloads"));
    }
    return QDir::homePath() + QStringLiteral("/Downloads");
}

void AgentTransferSession::setReceiveBaseDir(const QString &receiveBaseDir)
{
    const QString clean = receiveBaseDir.trimmed();
    if (!clean.isEmpty()) {
        m_receiveBaseDir = QDir::cleanPath(clean);
    }
}

AgentTransferSession::AgentTransferSession(AgentProtocolSession *protocolSession,
                                           const QString &receiveBaseDir,
                                           SendEnvelopeFn sendFn,
                                           QObject *parent)
    : QObject(parent)
    , m_proto(protocolSession)
    , m_receiveBaseDir(receiveBaseDir)
    , m_sendFn(std::move(sendFn))
{
    m_ackTimer.setSingleShot(true);
    connect(&m_ackTimer, &QTimer::timeout, this, [this]() {
        if (!m_active || !m_isOutbound || m_paused) {
            return;
        }
        if (m_awaitingAccept) {
            const QByteArray tid = m_transferId;
            cleanupActiveState(/*removePartFiles=*/false);
            emit transferFailed(tid, QStringLiteral("OFFER_TIMEOUT"));
            return;
        }
        ++m_ackRetryCount;
        if (m_ackRetryCount > kMaxAckRetries) {
            const QByteArray tid = m_transferId;
            cleanupActiveState(/*removePartFiles=*/false);
            emit transferFailed(tid, QStringLiteral("ACK_TIMEOUT"));
            return;
        }
        // Controlled retry: re-send from last acknowledged offset
        m_inFlightChunks = 0;
        if (m_sourceFile.isOpen()) {
            m_sourceFile.seek(static_cast<qint64>(m_transferredBytes));
            m_nextChunkIndex = m_transferredBytes / m_chunkSize;
        }
        sendNextOutboundChunks();
    });
}

AgentTransferSession::~AgentTransferSession()
{
    cleanupActiveState(/*removePartFiles=*/false);
}

void AgentTransferSession::setAckTimeoutMs(int ms)
{
    m_ackTimeoutMs = qMax(20, ms);
}

void AgentTransferSession::setSimulatedAvailableDiskBytes(qint64 bytes)
{
    m_simulatedDiskBytes = bytes;
}

bool AgentTransferSession::isSymlinkPath(const QString &path)
{
    struct stat st{};
    const QByteArray encoded = QFile::encodeName(path);
    return (::lstat(encoded.constData(), &st) == 0) && S_ISLNK(st.st_mode);
}

QString AgentTransferSession::partFilePath(const QByteArray &transferId) const
{
    return QDir(m_receiveBaseDir).filePath(
        QStringLiteral(".zethropol_part_%1.part").arg(QString::fromLatin1(transferId.toHex())));
}

QString AgentTransferSession::metaFilePath(const QByteArray &transferId) const
{
    return QDir(m_receiveBaseDir).filePath(
        QStringLiteral(".zethropol_part_%1.part.meta").arg(QString::fromLatin1(transferId.toHex())));
}

QByteArray AgentTransferSession::computeFileSha256(const QString &filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buf(65536, Qt::Uninitialized);
    while (!f.atEnd()) {
        const qint64 n = f.read(buf.data(), buf.size());
        if (n < 0) {
            return {};
        }
        if (n > 0) {
            hash.addData(QByteArrayView(buf.constData(), n));
        }
    }
    return hash.result();
}

bool AgentTransferSession::writeResumeMetadata() const
{
    const QString path = metaFilePath(m_transferId);
    if (isSymlinkPath(path)) {
        return false;
    }
    QJsonObject obj;
    obj.insert(QStringLiteral("protocolVersion"), static_cast<int>(TransferProtocolValidator::kProtocolVersionV1));
    obj.insert(QStringLiteral("transferId"), QString::fromLatin1(m_transferId.toHex()));
    obj.insert(QStringLiteral("sourceDeviceId"), m_peerDeviceId);
    obj.insert(QStringLiteral("direction"), QStringLiteral("android_to_desktop"));
    obj.insert(QStringLiteral("fileName"), m_fileName);
    obj.insert(QStringLiteral("totalBytes"), static_cast<qint64>(m_totalBytes));
    obj.insert(QStringLiteral("expectedSha256"), QString::fromLatin1(m_expectedSha256.toHex()));
    obj.insert(QStringLiteral("receivedBytes"), static_cast<qint64>(m_transferredBytes));

    QSaveFile sf(path);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    sf.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    return sf.commit();
}

bool AgentTransferSession::verifyResumeMetadata(const QString &clientDeviceId,
                                                const tb::TransferOffer &offer,
                                                quint64 *resumeOffsetOut) const
{
    const QByteArray tid(offer.transfer_id().data(), static_cast<int>(offer.transfer_id().size()));
    const QString pPath = partFilePath(tid);
    const QString mPath = metaFilePath(tid);
    if (isSymlinkPath(pPath) || isSymlinkPath(mPath)) {
        return false;
    }
    if (!QFileInfo::exists(pPath) && !QFileInfo::exists(mPath)) {
        *resumeOffsetOut = 0;
        return true;
    }
    if (!QFileInfo::exists(pPath) || !QFileInfo::exists(mPath)) {
        return false;
    }
    QFile mf(mPath);
    if (!mf.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(mf.readAll());
    if (!doc.isObject()) {
        return false;
    }
    const QJsonObject obj = doc.object();
    const QByteArray expectedSha(offer.expected_sha256().data(), static_cast<int>(offer.expected_sha256().size()));
    if (obj.value(QStringLiteral("protocolVersion")).toInt() != static_cast<int>(TransferProtocolValidator::kProtocolVersionV1)
        || obj.value(QStringLiteral("transferId")).toString() != QString::fromLatin1(tid.toHex())
        || obj.value(QStringLiteral("sourceDeviceId")).toString() != clientDeviceId
        || obj.value(QStringLiteral("direction")).toString() != QStringLiteral("android_to_desktop")
        || obj.value(QStringLiteral("fileName")).toString() != QString::fromStdString(offer.file_name())
        || static_cast<quint64>(obj.value(QStringLiteral("totalBytes")).toVariant().toULongLong()) != offer.total_bytes()
        || obj.value(QStringLiteral("expectedSha256")).toString() != QString::fromLatin1(expectedSha.toHex())) {
        return false;
    }
    const quint64 metaReceived = static_cast<quint64>(obj.value(QStringLiteral("receivedBytes")).toVariant().toULongLong());
    const quint64 actualPartSize = static_cast<quint64>(QFileInfo(pPath).size());
    if (actualPartSize != metaReceived || !TransferProtocolValidator::validateResumeOffset(actualPartSize, offer.total_bytes())) {
        return false;
    }
    *resumeOffsetOut = actualPartSize;
    return true;
}

bool AgentTransferSession::sendEnvelope(tb::TransferEnvelope &env)
{
    if (!m_sendFn || m_peerDeviceId.trimmed().isEmpty()) {
        return false;
    }
    env.set_protocol_version(TransferProtocolValidator::kProtocolVersionV1);
    if (m_connSessionId.size() == 16) {
        env.set_conn_session_id(m_connSessionId.constData(), 16);
    }
    if (m_transferId.size() == 16) {
        env.set_transfer_id(m_transferId.constData(), 16);
    }
    env.set_msg_seq(++m_nextMsgSeq);

    std::string serialized;
    if (env.SerializeToString(&serialized)
        && TransferProtocolValidator::validateWireFrameSize(static_cast<int>(serialized.size()))) {
        return m_sendFn(m_peerDeviceId, QByteArray(serialized.data(), static_cast<int>(serialized.size())));
    }
    return false;
}

void AgentTransferSession::sendReject(const QString &targetPeerDeviceId,
                                      const QByteArray &transferId,
                                      const QByteArray &connSessionId,
                                      tb::TransferRejectReason reason,
                                      const QString &detailCode)
{
    const QString cleanPeer = targetPeerDeviceId.trimmed();
    if (!m_sendFn || cleanPeer.isEmpty()) {
        return;
    }
    tb::TransferEnvelope env;
    env.set_protocol_version(TransferProtocolValidator::kProtocolVersionV1);
    if (connSessionId.size() == 16) {
        env.set_conn_session_id(connSessionId.constData(), 16);
    }
    if (transferId.size() == 16) {
        env.set_transfer_id(transferId.constData(), 16);
    }
    env.set_msg_seq(++m_nextMsgSeq);
    auto *rej = env.mutable_transfer_reject();
    if (transferId.size() == 16) {
        rej->set_transfer_id(transferId.constData(), 16);
    }
    rej->set_reason(reason);
    rej->set_detail_code(detailCode.toStdString());

    std::string serialized;
    if (env.SerializeToString(&serialized)) {
        m_sendFn(cleanPeer, QByteArray(serialized.data(), static_cast<int>(serialized.size())));
    }
}

bool AgentTransferSession::handleIncomingFrame(const QString &clientDeviceId, const QByteArray &rawFrame)
{
    if (!TransferProtocolValidator::validateWireFrameSize(rawFrame.size())) {
        return false;
    }
    tb::TransferEnvelope env;
    if (!env.ParseFromArray(rawFrame.constData(), rawFrame.size())) {
        return false;
    }
    if (env.protocol_version() != TransferProtocolValidator::kProtocolVersionV1) {
        return false;
    }
    const QByteArray connId(env.conn_session_id().data(), static_cast<int>(env.conn_session_id().size()));
    const QByteArray tid(env.transfer_id().data(), static_cast<int>(env.transfer_id().size()));
    if (connId.size() != 16 || tid.size() != 16) {
        return false;
    }

    // Security gate 1: Every transfer frame MUST belong to an active Trusted + conn_session_id session
    if (!m_proto || !m_proto->hasActiveTrustedSession(clientDeviceId, connId)) {
        sendReject(clientDeviceId, tid, connId, tb::TRANSFER_REJECT_PERMISSION_DENIED, QStringLiteral("UNAUTHORIZED_SESSION"));
        return false;
    }

    // Multi-device isolation: never route frames from another peer into an active transfer
    if (m_active && !m_peerDeviceId.isEmpty() && clientDeviceId != m_peerDeviceId) {
        if (env.payload_case() == tb::TransferEnvelope::kTransferOffer) {
            sendReject(clientDeviceId, tid, connId, tb::TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED, QStringLiteral("PEER_ISOLATION_ACTIVE_TRANSFER"));
        }
        return false;
    }

    // Security gate 2 (receiver-decides protocol):
    // Linux receiver permission (ANDROID_TO_DESKTOP) applies ONLY to incoming Android -> Linux
    // transfer workload frames (Offer, Chunk, Complete). Outbound Linux -> Android responses
    // (Accept, Reject, ChunkAck, VerifyAck) and Control frames are NOT blocked by Linux's
    // own receiver permission so Android's decision always reaches Linux.
    const bool isIncomingWorkload =
        (env.payload_case() == tb::TransferEnvelope::kTransferOffer
         || env.payload_case() == tb::TransferEnvelope::kTransferChunk
         || env.payload_case() == tb::TransferEnvelope::kTransferComplete);
    if (isIncomingWorkload
        && !m_proto->canExecuteIncomingOperation(clientDeviceId, connId, 2 /*ANDROID_TO_DESKTOP*/, kCapFileTransferBit)) {
        sendReject(clientDeviceId, tid, connId, tb::TRANSFER_REJECT_PERMISSION_DENIED, QStringLiteral("LINUX_PERMISSION_DENIED"));
        if (m_active && !m_isOutbound && m_peerDeviceId == clientDeviceId
            && AgentCrypto::constantTimeEquals(m_transferId, tid)) {
            cleanupActiveState(/*removePartFiles=*/true);
            emit transferFailed(tid, QStringLiteral("LINUX_PERMISSION_REVOKED"));
        }
        return false;
    }

    switch (env.payload_case()) {
    case tb::TransferEnvelope::kTransferOffer:
        return handleOffer(clientDeviceId, connId, env.transfer_offer());
    case tb::TransferEnvelope::kTransferAccept:
        return handleAccept(env.transfer_accept());
    case tb::TransferEnvelope::kTransferReject:
        return handleReject(env.transfer_reject());
    case tb::TransferEnvelope::kTransferChunk:
        return handleChunk(env.transfer_chunk());
    case tb::TransferEnvelope::kTransferChunkAck:
        return handleChunkAck(env.transfer_chunk_ack());
    case tb::TransferEnvelope::kTransferControl:
        return handleControl(env.transfer_control());
    case tb::TransferEnvelope::kTransferComplete:
        return handleComplete(env.transfer_complete());
    case tb::TransferEnvelope::kTransferVerifyAck:
        return handleVerifyAck(env.transfer_verify_ack());
    default:
        return false;
    }
}

bool AgentTransferSession::handleOffer(const QString &clientDeviceId,
                                       const QByteArray &connSessionId,
                                       const tb::TransferOffer &offer)
{
    const QByteArray tid(offer.transfer_id().data(), static_cast<int>(offer.transfer_id().size()));
    if (m_active) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_CONCURRENT_LIMIT_REACHED, QStringLiteral("CONCURRENT_LIMIT"));
        return false;
    }
    if (!TransferProtocolValidator::validateOffer(offer)) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_INVALID_FILENAME, QStringLiteral("INVALID_OFFER"));
        return false;
    }
    if (isSymlinkPath(m_receiveBaseDir)) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_INVALID_FILENAME, QStringLiteral("SYMLINK_BASE_DIR"));
        return false;
    }
    QDir baseDir(m_receiveBaseDir);
    if (!baseDir.exists() && !baseDir.mkpath(QStringLiteral("."))) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_STORAGE_FULL, QStringLiteral("DIR_CREATE_FAILED"));
        return false;
    }

    const QString cleanFileName = QString::fromStdString(offer.file_name());
    const QString finalPath = baseDir.filePath(cleanFileName);
    if (isSymlinkPath(finalPath)) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_INVALID_FILENAME, QStringLiteral("SYMLINK_TARGET"));
        return false;
    }
    if (QFileInfo::exists(finalPath) && !offer.overwrite_requested()) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_OVERWRITE_REQUIRED, QStringLiteral("OVERWRITE_REQUIRED"));
        return false;
    }

    quint64 resumeOffset = 0;
    if (!verifyResumeMetadata(clientDeviceId, offer, &resumeOffset)) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_RESUME_METADATA_MISMATCH, QStringLiteral("RESUME_MISMATCH"));
        return false;
    }

    const qint64 remainingBytes = static_cast<qint64>(offer.total_bytes() - resumeOffset);
    const qint64 availBytes = (m_simulatedDiskBytes >= 0)
        ? m_simulatedDiskBytes
        : QStorageInfo(m_receiveBaseDir).bytesAvailable();
    if (availBytes >= 0 && remainingBytes > availBytes) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_STORAGE_FULL, QStringLiteral("INSUFFICIENT_DISK_SPACE"));
        return false;
    }

    m_partFile.setFileName(partFilePath(tid));
    if (!m_partFile.open(QIODevice::ReadWrite)) {
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_STORAGE_FULL, QStringLiteral("PART_OPEN_FAILED"));
        return false;
    }
    m_partFile.seek(static_cast<qint64>(resumeOffset));

    m_active = true;
    m_isOutbound = false;
    m_paused = false;
    m_overwriteRequested = offer.overwrite_requested();
    m_transferId = tid;
    m_connSessionId = connSessionId;
    m_peerDeviceId = clientDeviceId;
    m_fileName = cleanFileName;
    m_expectedSha256 = QByteArray(offer.expected_sha256().data(), 32);
    m_totalBytes = offer.total_bytes();
    m_transferredBytes = resumeOffset;
    m_chunkSize = offer.chunk_size();
    m_nextChunkIndex = resumeOffset / m_chunkSize;
    if (!writeResumeMetadata()) {
        cleanupActiveState(/*removePartFiles=*/false);
        sendReject(clientDeviceId, tid, connSessionId, tb::TRANSFER_REJECT_STORAGE_FULL, QStringLiteral("META_WRITE_FAILED"));
        return false;
    }

    tb::TransferEnvelope out;
    auto *acc = out.mutable_transfer_accept();
    acc->set_transfer_id(tid.constData(), 16);
    acc->set_accepted(true);
    acc->set_resume_offset(resumeOffset);
    acc->set_initial_window_credits(TransferProtocolValidator::kDefaultWindowCredits);
    sendEnvelope(out);
    return true;
}

bool AgentTransferSession::handleChunk(const tb::TransferChunk &chunk)
{
    if (!m_active || m_isOutbound || m_paused) {
        return false;
    }
    const QByteArray tid(chunk.transfer_id().data(), static_cast<int>(chunk.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId)) {
        return false;
    }

    const quint64 dataLen = static_cast<quint64>(chunk.data().size());
    // Idempotent duplicate chunk check: if offset < m_transferredBytes, verify exact byte equality
    if (chunk.offset() < m_transferredBytes) {
        if (chunk.offset() + dataLen > m_transferredBytes || dataLen == 0 || dataLen > m_chunkSize) {
            return false;
        }
        m_partFile.seek(static_cast<qint64>(chunk.offset()));
        const QByteArray existing = m_partFile.read(static_cast<qint64>(dataLen));
        m_partFile.seek(static_cast<qint64>(m_transferredBytes));
        if (existing.size() != static_cast<int>(dataLen)
            || !AgentCrypto::constantTimeEquals(existing, QByteArray(chunk.data().data(), static_cast<int>(dataLen)))) {
            sendReject(m_peerDeviceId, m_transferId, m_connSessionId, tb::TRANSFER_REJECT_RESUME_METADATA_MISMATCH,
                       QStringLiteral("DUPLICATE_CHUNK_CONTENT_MISMATCH"));
            cleanupActiveState(/*removePartFiles=*/false);
            emit transferFailed(tid, QStringLiteral("DUPLICATE_CHUNK_CONTENT_MISMATCH"));
            return false;
        }
        tb::TransferEnvelope ackEnv;
        auto *ack = ackEnv.mutable_transfer_chunk_ack();
        ack->set_transfer_id(m_transferId.constData(), 16);
        ack->set_acked_offset(m_transferredBytes);
        ack->set_window_credits(TransferProtocolValidator::kDefaultWindowCredits);
        sendEnvelope(ackEnv);
        return true;
    }

    if (!TransferProtocolValidator::validateChunk(chunk, m_transferredBytes, m_totalBytes, m_chunkSize)) {
        sendReject(m_peerDeviceId, m_transferId, m_connSessionId, tb::TRANSFER_REJECT_RESUME_METADATA_MISMATCH, QStringLiteral("INVALID_CHUNK_OFFSET"));
        return false;
    }

    const qint64 written = m_partFile.write(chunk.data().data(), static_cast<qint64>(dataLen));
    if (written != static_cast<qint64>(dataLen) || !m_partFile.flush()) {
        cleanupActiveState(/*removePartFiles=*/false);
        emit transferFailed(tid, QStringLiteral("DISK_WRITE_ERROR"));
        return false;
    }

    m_transferredBytes += dataLen;
    writeResumeMetadata();

    tb::TransferEnvelope ackEnv;
    auto *ack = ackEnv.mutable_transfer_chunk_ack();
    ack->set_transfer_id(m_transferId.constData(), 16);
    ack->set_acked_offset(m_transferredBytes);
    ack->set_window_credits(TransferProtocolValidator::kDefaultWindowCredits);
    sendEnvelope(ackEnv);

    emit transferProgress(m_transferId, m_transferredBytes, m_totalBytes);
    return true;
}

bool AgentTransferSession::handleComplete(const tb::TransferComplete &comp)
{
    if (!m_active || m_isOutbound) {
        return false;
    }
    const QByteArray tid(comp.transfer_id().data(), static_cast<int>(comp.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId)) {
        return false;
    }
    m_partFile.flush();
    m_partFile.close();

    const QString pPath = partFilePath(m_transferId);
    const QByteArray computedSha = computeFileSha256(pPath);
    const QByteArray senderSha(comp.final_sha256().data(), static_cast<int>(comp.final_sha256().size()));

    const bool sizeOk = (m_transferredBytes == m_totalBytes && comp.total_bytes_sent() == m_totalBytes);
    const bool shaOk = (computedSha.size() == 32
                        && AgentCrypto::constantTimeEquals(computedSha, m_expectedSha256)
                        && (senderSha.size() != 32 || AgentCrypto::constantTimeEquals(computedSha, senderSha)));

    if (!sizeOk || !shaOk) {
        tb::TransferEnvelope verEnv;
        auto *ver = verEnv.mutable_transfer_verify_ack();
        ver->set_transfer_id(m_transferId.constData(), 16);
        ver->set_verified(false);
        ver->set_error_code(sizeOk ? tb::TRANSFER_VERIFY_SHA256_MISMATCH : tb::TRANSFER_VERIFY_SIZE_MISMATCH);
        if (computedSha.size() == 32) {
            ver->set_computed_sha256(computedSha.constData(), 32);
        }
        sendEnvelope(verEnv);
        cleanupActiveState(/*removePartFiles=*/true);
        emit transferFailed(tid, sizeOk ? QStringLiteral("SHA256_MISMATCH") : QStringLiteral("SIZE_MISMATCH"));
        return false;
    }

    const QString finalPath = QDir(m_receiveBaseDir).filePath(m_fileName);
    if (isSymlinkPath(finalPath)) {
        tb::TransferEnvelope verEnv;
        auto *ver = verEnv.mutable_transfer_verify_ack();
        ver->set_transfer_id(m_transferId.constData(), 16);
        ver->set_verified(false);
        ver->set_error_code(tb::TRANSFER_VERIFY_IO_ERROR);
        sendEnvelope(verEnv);
        cleanupActiveState(/*removePartFiles=*/false);
        emit transferFailed(tid, QStringLiteral("SYMLINK_TARGET"));
        return false;
    }
    if (QFileInfo::exists(finalPath) && !m_overwriteRequested) {
        tb::TransferEnvelope verEnv;
        auto *ver = verEnv.mutable_transfer_verify_ack();
        ver->set_transfer_id(m_transferId.constData(), 16);
        ver->set_verified(false);
        ver->set_error_code(tb::TRANSFER_VERIFY_IO_ERROR);
        sendEnvelope(verEnv);
        cleanupActiveState(/*removePartFiles=*/false);
        emit transferFailed(tid, QStringLiteral("OVERWRITE_REQUIRED"));
        return false;
    }

    ::chmod(QFile::encodeName(pPath).constData(), 0644);
    if (::rename(QFile::encodeName(pPath).constData(), QFile::encodeName(finalPath).constData()) != 0) {
        const int errNo = errno;
        const QString errReason = QStringLiteral("ATOMIC_RENAME_FAILED (errno=%1: %2)")
                                      .arg(errNo)
                                      .arg(QString::fromLocal8Bit(std::strerror(errNo)));
        tb::TransferEnvelope verEnv;
        auto *ver = verEnv.mutable_transfer_verify_ack();
        ver->set_transfer_id(m_transferId.constData(), 16);
        ver->set_verified(false);
        ver->set_error_code(tb::TRANSFER_VERIFY_IO_ERROR);
        sendEnvelope(verEnv);
        cleanupActiveState(/*removePartFiles=*/false);
        emit transferFailed(tid, errReason);
        return false;
    }

    // Post-rename verification: confirm finalPath exists, has exact m_totalBytes size,
    // and passes full SHA-256 verification BEFORE sending TransferVerifyAck(verified=true).
    const QFileInfo finalInfo(finalPath);
    if (!finalInfo.exists() || !finalInfo.isFile()
        || static_cast<quint64>(finalInfo.size()) != m_totalBytes) {
        tb::TransferEnvelope verEnv;
        auto *ver = verEnv.mutable_transfer_verify_ack();
        ver->set_transfer_id(m_transferId.constData(), 16);
        ver->set_verified(false);
        ver->set_error_code(tb::TRANSFER_VERIFY_SIZE_MISMATCH);
        sendEnvelope(verEnv);
        cleanupActiveState(/*removePartFiles=*/false);
        emit transferFailed(tid, QStringLiteral("FINAL_FILE_MISSING_OR_SIZE_MISMATCH"));
        return false;
    }

    const QByteArray finalSha = computeFileSha256(finalPath);
    if (finalSha.size() != 32 || !AgentCrypto::constantTimeEquals(finalSha, m_expectedSha256)) {
        tb::TransferEnvelope verEnv;
        auto *ver = verEnv.mutable_transfer_verify_ack();
        ver->set_transfer_id(m_transferId.constData(), 16);
        ver->set_verified(false);
        ver->set_error_code(tb::TRANSFER_VERIFY_SHA256_MISMATCH);
        if (finalSha.size() == 32) {
            ver->set_computed_sha256(finalSha.constData(), 32);
        }
        sendEnvelope(verEnv);
        cleanupActiveState(/*removePartFiles=*/false);
        emit transferFailed(tid, QStringLiteral("FINAL_FILE_SHA256_MISMATCH"));
        return false;
    }

    QFile::remove(metaFilePath(m_transferId));
    m_lastCompletedIncoming = CompletedIncomingTransferInfo{
        m_transferId,
        m_peerDeviceId,
        m_fileName,
        finalPath,
        m_totalBytes,
        QString::fromLatin1(finalSha.toHex()),
        true
    };

    tb::TransferEnvelope verEnv;
    auto *ver = verEnv.mutable_transfer_verify_ack();
    ver->set_transfer_id(m_transferId.constData(), 16);
    ver->set_verified(true);
    ver->set_error_code(tb::TRANSFER_VERIFY_NONE);
    ver->set_computed_sha256(finalSha.constData(), 32);
    sendEnvelope(verEnv);

    cleanupActiveState(/*removePartFiles=*/false);
    emit transferCompleted(tid, finalPath);
    return true;
}

bool AgentTransferSession::startOutboundTransfer(const QString &peerDeviceId,
                                                 const QByteArray &transferId,
                                                 const QByteArray &connSessionId,
                                                 const QString &localFilePath,
                                                 const QString &remoteFileName,
                                                 bool overwriteRequested)
{
    const QString cleanPeerId = peerDeviceId.trimmed();
    if (m_active || cleanPeerId.isEmpty() || transferId.size() != 16 || connSessionId.size() != 16
        || !TransferProtocolValidator::isSafeBaseFileName(remoteFileName)) {
        return false;
    }
    if (m_proto && !m_proto->hasActiveTrustedSession(cleanPeerId, connSessionId)) {
        return false;
    }
    const QFileInfo fi(localFilePath);
    if (!fi.exists() || !fi.isFile()) {
        return false;
    }
    const QByteArray sha = computeFileSha256(localFilePath);
    if (sha.size() != 32) {
        return false;
    }
    m_sourceFile.setFileName(localFilePath);
    if (!m_sourceFile.open(QIODevice::ReadOnly)) {
        return false;
    }

    m_active = true;
    m_isOutbound = true;
    m_awaitingAccept = true;
    m_paused = false;
    m_peerDeviceId = cleanPeerId;
    m_transferId = transferId;
    m_connSessionId = connSessionId;
    m_fileName = remoteFileName;
    m_localSourcePath = localFilePath;
    m_expectedSha256 = sha;
    m_totalBytes = static_cast<quint64>(fi.size());
    m_transferredBytes = 0;
    m_chunkSize = TransferProtocolValidator::kDefaultChunkSize;
    m_windowCredits = 0;
    m_inFlightChunks = 0;
    m_ackRetryCount = 0;

    tb::TransferEnvelope env;
    auto *offer = env.mutable_transfer_offer();
    offer->set_transfer_id(transferId.constData(), 16);
    offer->set_conn_session_id(connSessionId.constData(), 16);
    offer->set_direction(tb::TRANSFER_DIRECTION_DESKTOP_TO_ANDROID);
    offer->set_file_name(remoteFileName.toStdString());
    offer->set_total_bytes(m_totalBytes);
    offer->set_chunk_size(m_chunkSize);
    offer->set_expected_sha256(sha.constData(), 32);
    offer->set_overwrite_requested(overwriteRequested);
    if (!sendEnvelope(env)) {
        cleanupActiveState(/*removePartFiles=*/false);
        return false;
    }
    m_ackTimer.start(m_ackTimeoutMs);
    return true;
}

bool AgentTransferSession::handleAccept(const tb::TransferAccept &accept)
{
    if (!m_active || !m_isOutbound || !m_awaitingAccept || !accept.accepted()) {
        return false;
    }
    const QByteArray tid(accept.transfer_id().data(), static_cast<int>(accept.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId)
        || !TransferProtocolValidator::validateResumeOffset(accept.resume_offset(), m_totalBytes)) {
        return false;
    }
    m_awaitingAccept = false;
    m_ackTimer.stop();
    m_ackRetryCount = 0;
    m_transferredBytes = accept.resume_offset();
    m_sourceFile.seek(static_cast<qint64>(m_transferredBytes));
    m_nextChunkIndex = m_transferredBytes / m_chunkSize;
    m_windowCredits = qBound(1u, accept.initial_window_credits(), TransferProtocolValidator::kMaxWindowCredits);
    m_inFlightChunks = 0;
    sendNextOutboundChunks();
    return true;
}

void AgentTransferSession::sendNextOutboundChunks()
{
    if (!m_active || !m_isOutbound || m_paused || !m_sourceFile.isOpen()) {
        return;
    }
    while (m_inFlightChunks < static_cast<int>(m_windowCredits) && !m_sourceFile.atEnd()) {
        const quint64 offset = static_cast<quint64>(m_sourceFile.pos());
        const QByteArray chunkData = m_sourceFile.read(m_chunkSize);
        if (chunkData.isEmpty()) {
            break;
        }
        tb::TransferEnvelope env;
        auto *ch = env.mutable_transfer_chunk();
        ch->set_transfer_id(m_transferId.constData(), 16);
        ch->set_chunk_index(m_nextChunkIndex++);
        ch->set_offset(offset);
        ch->set_data(chunkData.constData(), static_cast<size_t>(chunkData.size()));
        if (!sendEnvelope(env)) {
            break;
        }
        ++m_inFlightChunks;
    }
    if (m_inFlightChunks > 0) {
        m_ackTimer.start(m_ackTimeoutMs);
    } else if (m_transferredBytes == m_totalBytes) {
        tb::TransferEnvelope compEnv;
        auto *comp = compEnv.mutable_transfer_complete();
        comp->set_transfer_id(m_transferId.constData(), 16);
        comp->set_final_sha256(m_expectedSha256.constData(), 32);
        comp->set_total_bytes_sent(m_totalBytes);
        sendEnvelope(compEnv);
        m_ackTimer.start(m_ackTimeoutMs);
    }
}

bool AgentTransferSession::handleChunkAck(const tb::TransferChunkAck &ack)
{
    if (!m_active || !m_isOutbound) {
        return false;
    }
    const QByteArray tid(ack.transfer_id().data(), static_cast<int>(ack.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId) || ack.acked_offset() > m_totalBytes) {
        return false;
    }
    m_ackTimer.stop();
    m_ackRetryCount = 0;
    m_transferredBytes = qMax(m_transferredBytes, ack.acked_offset());
    m_inFlightChunks = qMax(0, m_inFlightChunks - 1);
    if (ack.window_credits() > 0) {
        m_windowCredits = qBound(1u, ack.window_credits(), TransferProtocolValidator::kMaxWindowCredits);
    }
    emit transferProgress(m_transferId, m_transferredBytes, m_totalBytes);
    sendNextOutboundChunks();
    return true;
}

bool AgentTransferSession::handleReject(const tb::TransferReject &reject)
{
    if (!m_active) {
        return false;
    }
    const QByteArray tid(reject.transfer_id().data(), static_cast<int>(reject.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId)) {
        return false;
    }
    QString reason;
    if (reject.reason() == tb::TRANSFER_REJECT_PERMISSION_DENIED) {
        reason = QStringLiteral("Android cihazında dosya aktarımı izni kapalı olduğu için aktarım reddedildi.");
    } else {
        reason = QString::fromStdString(reject.detail_code());
        if (reason.isEmpty()) {
            reason = QStringLiteral("REJECTED");
        }
    }
    cleanupActiveState(/*removePartFiles=*/false);
    emit transferFailed(tid, reason);
    return true;
}

bool AgentTransferSession::handleControl(const tb::TransferControl &ctrl)
{
    if (!m_active) {
        return false;
    }
    const QByteArray tid(ctrl.transfer_id().data(), static_cast<int>(ctrl.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId)) {
        return false;
    }
    switch (ctrl.action()) {
    case tb::TRANSFER_CONTROL_PAUSE:
        m_paused = true;
        m_ackTimer.stop();
        return true;
    case tb::TRANSFER_CONTROL_RESUME:
        m_paused = false;
        if (m_isOutbound) {
            sendNextOutboundChunks();
        }
        return true;
    case tb::TRANSFER_CONTROL_CANCEL:
        cleanupActiveState(/*removePartFiles=*/true);
        emit transferCancelled(tid);
        return true;
    default:
        return false;
    }
}

bool AgentTransferSession::handleVerifyAck(const tb::TransferVerifyAck &ack)
{
    if (!m_active || !m_isOutbound) {
        return false;
    }
    const QByteArray tid(ack.transfer_id().data(), static_cast<int>(ack.transfer_id().size()));
    if (!AgentCrypto::constantTimeEquals(tid, m_transferId)) {
        return false;
    }
    const QString path = m_localSourcePath;
    cleanupActiveState(/*removePartFiles=*/false);
    if (ack.verified()) {
        emit transferCompleted(tid, path);
        return true;
    }
    emit transferFailed(tid, QStringLiteral("REMOTE_VERIFY_FAILED"));
    return false;
}

bool AgentTransferSession::pauseTransfer()
{
    if (!m_active || m_paused) {
        return false;
    }
    m_paused = true;
    m_ackTimer.stop();
    tb::TransferEnvelope env;
    auto *c = env.mutable_transfer_control();
    c->set_transfer_id(m_transferId.constData(), 16);
    c->set_action(tb::TRANSFER_CONTROL_PAUSE);
    sendEnvelope(env);
    return true;
}

bool AgentTransferSession::resumeTransfer()
{
    if (!m_active || !m_paused) {
        return false;
    }
    m_paused = false;
    tb::TransferEnvelope env;
    auto *c = env.mutable_transfer_control();
    c->set_transfer_id(m_transferId.constData(), 16);
    c->set_action(tb::TRANSFER_CONTROL_RESUME);
    sendEnvelope(env);
    if (m_isOutbound) {
        sendNextOutboundChunks();
    }
    return true;
}

bool AgentTransferSession::cancelTransfer()
{
    if (!m_active) {
        return false;
    }
    const QByteArray tid = m_transferId;
    tb::TransferEnvelope env;
    auto *c = env.mutable_transfer_control();
    c->set_transfer_id(m_transferId.constData(), 16);
    c->set_action(tb::TRANSFER_CONTROL_CANCEL);
    sendEnvelope(env);
    cleanupActiveState(/*removePartFiles=*/!m_isOutbound);
    emit transferCancelled(tid);
    return true;
}

bool AgentTransferSession::rejectActiveIncomingPermissionDenied(const QString &peerDeviceId)
{
    const QString cleanPeer = peerDeviceId.trimmed();
    if (!m_active || m_isOutbound || cleanPeer.isEmpty() || m_peerDeviceId != cleanPeer) {
        return false;
    }
    const QByteArray tid = m_transferId;
    const QByteArray connId = m_connSessionId;
    sendReject(cleanPeer, tid, connId, tb::TRANSFER_REJECT_PERMISSION_DENIED, QStringLiteral("LINUX_PERMISSION_REVOKED"));
    cleanupActiveState(/*removePartFiles=*/true);
    emit transferFailed(tid, QStringLiteral("LINUX_PERMISSION_REVOKED"));
    return true;
}

void AgentTransferSession::onConnectionLost(const QString &clientDeviceId)
{
    if (!m_active) {
        return;
    }
    if (!clientDeviceId.isEmpty() && !m_peerDeviceId.isEmpty() && m_peerDeviceId != clientDeviceId) {
        // Multi-device isolation: another device disconnected; preserve this device's active transfer
        return;
    }
    const QByteArray tid = m_transferId;
    // Preserve .part and .part.meta on disk so a subsequent session can resume safely
    cleanupActiveState(/*removePartFiles=*/false);
    emit transferFailed(tid, QStringLiteral("CONNECTION_LOST"));
}

void AgentTransferSession::cleanupActiveState(bool removePartFiles)
{
    m_ackTimer.stop();
    if (m_partFile.isOpen()) {
        m_partFile.flush();
        m_partFile.close();
    }
    if (m_sourceFile.isOpen()) {
        m_sourceFile.close();
    }
    if (removePartFiles && m_transferId.size() == 16) {
        QFile::remove(partFilePath(m_transferId));
        QFile::remove(metaFilePath(m_transferId));
    }
    m_active = false;
    m_isOutbound = false;
    m_awaitingAccept = false;
    m_paused = false;
    m_overwriteRequested = false;
    m_transferId.clear();
    m_connSessionId.clear();
    m_peerDeviceId.clear();
    m_fileName.clear();
    m_localSourcePath.clear();
    m_expectedSha256.clear();
    m_totalBytes = 0;
    m_transferredBytes = 0;
    m_inFlightChunks = 0;
    m_ackRetryCount = 0;
}

} // namespace zethropol::devicecenter::agent
