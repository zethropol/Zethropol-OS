#pragma once

#include "apps/IAppManagementAdapter.h"

#include <QHash>
#include <QPointer>
#include <QTimer>

namespace zethropol::devicecenter::agent {
class AgentWireDispatcher;
}

namespace zethropol::devicecenter {

/**
 * Stage 7 IAppManagementAdapter backed by an authenticated Zethropol Android Agent
 * TLS 1.3 + P-256 WebSocket session (PairingEnvelope field 38).
 *
 * - Never performs silent install/uninstall; device-side Android confirmation is mandatory.
 * - Keeps per-request correlation IDs isolated per deviceId/clientDeviceId.
 */
class AgentAppManagementAdapter : public IAppManagementAdapter {
    Q_OBJECT

public:
    explicit AgentAppManagementAdapter(agent::AgentWireDispatcher *dispatcher,
                                       QObject *parent = nullptr);
    ~AgentAppManagementAdapter() override = default;

    AppPlatformCapabilities capabilities() const noexcept override;

    bool isClientConnected(const QString &clientDeviceId) const;

    void listApps(const QString &deviceId,
                  const QString &clientDeviceId,
                  ListCallback callback) override;

    void launchApp(const QString &deviceId,
                   const QString &clientDeviceId,
                   const QString &packageName,
                   OpCallback callback) override;

    void openAppInfo(const QString &deviceId,
                     const QString &clientDeviceId,
                     const QString &packageName,
                     OpCallback callback) override;

    void uninstallApp(const QString &deviceId,
                      const QString &clientDeviceId,
                      const QString &packageName,
                      OpCallback callback) override;

    void disableApp(const QString &deviceId,
                    const QString &clientDeviceId,
                    const QString &packageName,
                    OpCallback callback) override;

    void installApk(const QString &deviceId,
                    const QString &clientDeviceId,
                    const QString &canonicalApkPath,
                    OpCallback callback) override;

    void cancel() override;

private slots:
    void onAppManagementEnvelopeReceived(const QString &clientDeviceId,
                                         const QByteArray &serializedAppMgmtEnv);

private:
    struct PendingListReq {
        QString deviceId;
        QString clientDeviceId;
        ListCallback callback;
        QTimer *timer = nullptr;
    };

    struct PendingOpReq {
        QString deviceId;
        QString clientDeviceId;
        QString packageName;
        QString operation;
        OpCallback callback;
        QTimer *timer = nullptr;
    };

    void sendActionRequest(const QString &deviceId,
                           const QString &clientDeviceId,
                           int protoActionType,
                           const QString &operationName,
                           const QString &packageName,
                           const QString &apkTransferId,
                           const QString &apkSha256Hex,
                           OpCallback callback);

    QString nextRequestId();
    static QString computeFileSha256Hex(const QString &path);

    QPointer<agent::AgentWireDispatcher> m_dispatcher;
    quint64 m_requestCounter = 0;
    quint64 m_outboundSeq = 0;
    QHash<QString, PendingListReq> m_pendingList;
    QHash<QString, PendingOpReq> m_pendingOps;
};

} // namespace zethropol::devicecenter
