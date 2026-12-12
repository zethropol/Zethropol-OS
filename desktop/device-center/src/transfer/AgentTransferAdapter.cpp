#include "transfer/AgentTransferAdapter.h"

#include <QCryptographicHash>
#include <QFileInfo>

namespace zethropol::devicecenter {

AgentTransferAdapter::AgentTransferAdapter(agent::AgentTransferSession *session,
                                           ActiveConnSessionProvider connSessionProvider,
                                           QObject *parent,
                                           PeerDeviceIdProvider peerDeviceIdProvider)
    : ITransferAdapter(parent)
    , m_session(session)
    , m_connSessionProvider(std::move(connSessionProvider))
    , m_peerDeviceIdProvider(std::move(peerDeviceIdProvider))
{
    if (m_session) {
        connect(m_session, &agent::AgentTransferSession::transferCompleted,
                this, [this](const QByteArray &tid, const QString &) {
                    if (tid == m_activeTransferId && m_activeCallback) {
                        auto cb = std::move(m_activeCallback);
                        const qint64 bytes = static_cast<qint64>(m_session->totalBytes());
                        m_activeTransferId.clear();
                        cb({true, false, bytes, QString()});
                    }
                });
        connect(m_session, &agent::AgentTransferSession::transferFailed,
                this, [this](const QByteArray &tid, const QString &reason) {
                    if (tid == m_activeTransferId && m_activeCallback) {
                        auto cb = std::move(m_activeCallback);
                        m_activeTransferId.clear();
                        cb({false, false, 0, reason});
                    }
                });
        connect(m_session, &agent::AgentTransferSession::transferCancelled,
                this, [this](const QByteArray &tid) {
                    if (tid == m_activeTransferId && m_activeCallback) {
                        auto cb = std::move(m_activeCallback);
                        m_activeTransferId.clear();
                        cb({false, true, 0, QStringLiteral("Aktarım iptal edildi.")});
                    }
                });
    }
}

bool AgentTransferAdapter::isBusy() const noexcept
{
    return m_session && m_session->hasActiveTransfer();
}

void AgentTransferAdapter::startSend(const TransferItem &item,
                                     int timeoutMs,
                                     CompletionCallback callback)
{
    Q_UNUSED(timeoutMs);
    if (!m_session || !m_connSessionProvider) {
        if (callback) {
            callback({false, false, 0, QStringLiteral("Android Agent aktarım oturumu bağlı değil.")});
        }
        return;
    }
    const QByteArray connSessionId = m_connSessionProvider(item.targetDeviceId);
    if (connSessionId.size() != 16) {
        if (callback) {
            callback({false, false, 0, QStringLiteral("Aktif doğrulanmış Android Agent oturumu yok.")});
        }
        return;
    }

    const QString peerDeviceId = (m_peerDeviceIdProvider ? m_peerDeviceIdProvider(item.targetDeviceId) : item.targetDeviceId).trimmed();
    if (peerDeviceId.isEmpty()) {
        if (callback) {
            callback({false, false, 0, QStringLiteral("Hedef Android Agent cihaz kimliği çözümlenemedi.")});
        }
        return;
    }

    const QByteArray tid = QCryptographicHash::hash(item.transferId.toUtf8(), QCryptographicHash::Sha256).left(16);
    const QString baseName = item.fileName.isEmpty() ? QFileInfo(item.localFilePath).fileName() : item.fileName;

    m_activeTransferId = tid;
    m_activeCallback = std::move(callback);
    if (!m_session->startOutboundTransfer(peerDeviceId, tid, connSessionId, item.localFilePath, baseName, item.overwriteConfirmed)) {
        auto cb = std::move(m_activeCallback);
        m_activeTransferId.clear();
        if (cb) {
            cb({false, false, 0, QStringLiteral("Android Agent aktarımı başlatılamadı.")});
        }
    }
}

void AgentTransferAdapter::cancel()
{
    if (m_session) {
        m_session->cancelTransfer();
    }
}

bool AgentTransferAdapter::pause()
{
    return m_session && m_session->pauseTransfer();
}

bool AgentTransferAdapter::resume()
{
    return m_session && m_session->resumeTransfer();
}

} // namespace zethropol::devicecenter
