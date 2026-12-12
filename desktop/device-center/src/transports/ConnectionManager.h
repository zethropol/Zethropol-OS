#pragma once

#include "core/DeviceRegistry.h"
#include "transports/ConnectionState.h"
#include "transports/IConnectionAdapter.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

namespace zethropol::devicecenter {

class ConnectionManager : public QObject {
    Q_OBJECT

public:
    explicit ConnectionManager(DeviceRegistry *registry, QObject *parent = nullptr);

    void registerAdapter(IConnectionAdapter *adapter);
    IConnectionAdapter *adapter(TransportType transport) const;
    AdapterState adapterState(TransportType transport) const;

    void discoverAll(int timeoutMs = 5000);
    void discoverTransport(TransportType transport, int timeoutMs = 5000);
    void cancelAll();

    QList<DiscoveredEndpoint> discoveredEndpoints(TransportType transport) const;
    QList<DiscoveredEndpoint> unmatchedEndpoints() const;

    /// Link a discovered endpoint under an existing physical deviceId.
    /// - Rejects conflicting TrustedUnique identity evidence (IdentityConflict).
    /// - If userConfirmed == false, requires an exact matching TrustedUnique evidence.
    /// - Auxiliary hints (name, model, IP) NEVER authorize automatic linking.
    DeviceError linkDiscoveredEndpoint(const QString &deviceId,
                                       const DiscoveredEndpoint &endpoint,
                                       bool userConfirmed = true);

    /// Safely remove a single transport link without deleting the device record or permissions.
    DeviceError unlinkEndpoint(const QString &deviceId,
                               TransportType transport,
                               const QString &transportDeviceId);

    /// List all transport connections (with linkEvidence) currently bound to a physical device.
    QList<DeviceConnectionInfo> linkedConnections(const QString &deviceId) const;

    /// Returns candidate deviceIds (e.g., same display name / auxiliary hint) strictly as UI suggestions.
    /// NEVER performs automatic linking.
    QStringList suggestMatchesForEndpoint(const DiscoveredEndpoint &endpoint) const;

    /// Explicit user action to change preferredTransport.
    /// Blocked while an active file transfer is in progress for the device.
    DeviceError setPreferredTransport(const QString &deviceId, TransportType transport);

    /// Validates whether the device's user-selected preferredTransport is currently reachable.
    /// NEVER switches transports automatically.
    DeviceError checkSelectedTransport(const QString &deviceId) const;

    void setActiveTransfer(const QString &deviceId, bool active);
    bool hasActiveTransfer(const QString &deviceId) const;

    // Stage 2.4: Per-transport & physical device connection lifecycle
    ConnectionState deviceConnectionState(const QString &deviceId) const;
    void setAgentSessionConnected(const QString &deviceId, const QByteArray &connSessionId);
    void setAgentSessionDisconnected(const QString &deviceId, const QByteArray &connSessionId = QByteArray());
    bool isAgentSessionConnected(const QString &deviceId) const;
    QByteArray activeAgentConnSessionId(const QString &deviceId) const { return m_agentConnectedSessions.value(deviceId); }
    void migrateTransportStatus(const QString &sourceDeviceId,
                                const QString &targetDeviceId,
                                TransportType transport);
    TransportConnectionStatus transportStatus(const QString &deviceId, TransportType transport) const;
    QList<TransportConnectionStatus> transportStatuses(const QString &deviceId) const;
    ConnectionError lastErrorForDevice(const QString &deviceId) const;

    /// Manual user retry for the device's user-selected preferredTransport (never auto-switches).
    /// Checks TrustState: Revoked devices cannot reconnect to Trusted.
    DeviceError retryConnection(const QString &deviceId);

    /// Manual user disconnect / stop reconnection for a device without deleting record or trust.
    DeviceError disconnectDevice(const QString &deviceId);

    /// Exponential backoff with bounded jitter (ms).
    static int computeBackoffMs(int attempt, int baseMs = 1000, int maxMs = 30000, int jitterPercent = -1);

    /// Classify an adapter result into a structured ConnectionError.
    static ConnectionError classifyAdapterError(const AdapterDiscoveryResult &result,
                                                const QString &deviceId = QString());

signals:
    void adapterStateChanged(zethropol::devicecenter::TransportType transport,
                             zethropol::devicecenter::AdapterState state);
    void transportDiscoveryCompleted(const zethropol::devicecenter::AdapterDiscoveryResult &result);
    void selectedTransportUnavailable(const QString &deviceId,
                                      zethropol::devicecenter::TransportType transport,
                                      const QString &reason);
    void connectionStatusChanged(const QString &deviceId,
                                 zethropol::devicecenter::TransportType transport,
                                 zethropol::devicecenter::ConnectionState newState);
    void activeTransferConnectionLost(const QString &deviceId,
                                      zethropol::devicecenter::TransportType transport,
                                      const zethropol::devicecenter::ConnectionError &error);

private:
    static QString statusKey(const QString &deviceId, TransportType transport);
    void onAdapterDiscoveryFinished(const AdapterDiscoveryResult &result);
    void scheduleReconnectIfAllowed(const QString &deviceId, TransportType transport);
    void cancelReconnectTimer(const QString &key);

    DeviceRegistry *m_registry = nullptr;
    QHash<TransportType, IConnectionAdapter *> m_adapters;
    QHash<TransportType, AdapterState> m_adapterStates;
    QHash<TransportType, QList<DiscoveredEndpoint>> m_discovered;
    QHash<QString, TransportConnectionStatus> m_transportStatuses;
    QHash<QString, QByteArray> m_agentConnectedSessions;
    QHash<QString, QTimer *> m_reconnectTimers;
    QSet<QString> m_activeTransfers;
};

} // namespace zethropol::devicecenter
