#pragma once

#include "PhoneBridgeStore.h"
#include "PhoneBridgeTypes.h"

#include <QList>
#include <QString>
#include <memory>

namespace zethropol::phonebridge {

struct TransportProbeResult {
    bool reachable = false;
    TransportKind activeTransport = TransportKind::TailscaleRelay;
    QString endpoint;
    QString detail;
};

struct TransportSendResult {
    bool delivered = false;
    TransportKind usedTransport = TransportKind::TailscaleRelay;
    QString detail;
};

class IRelayTransport {
public:
    virtual ~IRelayTransport() = default;
    virtual TransportProbeResult probe(const DeviceProfile &profile) const = 0;
    virtual TransportSendResult deliver(const DeviceProfile &profile, const RelayNotification &notification) const = 0;
};

class SystemRelayTransport final : public IRelayTransport {
public:
    explicit SystemRelayTransport(bool allowLiveNetwork = true);

    TransportProbeResult probe(const DeviceProfile &profile) const override;
    TransportSendResult deliver(const DeviceProfile &profile, const RelayNotification &notification) const override;

private:
    bool m_allowLiveNetwork = true;
};

struct FilterDecision {
    bool allowed = false;
    QString reason;
};

struct RelayTestReport {
    bool ok = false;
    bool tailscaleEndpointValid = false;
    bool localLanEndpointValid = false;
    bool reachable = false;
    TransportKind selectedTransport = TransportKind::TailscaleRelay;
    QString summary;
};

class PhoneRelayEngine {
public:
    explicit PhoneRelayEngine(const QString &dataDir = QString(),
                              std::shared_ptr<IRelayTransport> transport = nullptr);

    const DeviceProfile &device() const { return m_state.device; }
    const RelayFilterPolicy &filterPolicy() const { return m_state.filterPolicy; }
    const QList<RelayNotification> &queue() const { return m_state.queue; }
    const QList<RelayNotification> &history() const { return m_state.history; }
    QString dataDir() const { return m_store.dataDir(); }
    QString stateFilePath() const { return m_store.stateFilePath(); }

    void setTransport(std::shared_ptr<IRelayTransport> transport);

    bool updateEndpoints(const QString &tailscaleEndpoint,
                         const QString &localLanEndpoint,
                         TransportKind preferredTransport,
                         QString *errorOut = nullptr);

    bool updateKdeConnectDeviceId(const QString &kdeDeviceId, QString *errorOut = nullptr);

    bool updateFilterPolicy(const RelayFilterPolicy &policy, QString *errorOut = nullptr);

    bool pairDevice(const QString &tailscaleEndpoint = QString(),
                    const QString &kdeConnectDeviceId = QString(),
                    QString *pairingCodeOut = nullptr,
                    QString *errorOut = nullptr);

    bool unpairDevice(QString *errorOut = nullptr);

    FilterDecision evaluateFilter(EventCategory category, EventSeverity severity) const;

    RelayNotification sendNotification(const QString &title,
                                       const QString &body,
                                       EventCategory category = EventCategory::SystemEvent,
                                       EventSeverity severity = EventSeverity::Normal,
                                       const QString &sourceService = QStringLiteral("dev-pc"),
                                       QString *errorOut = nullptr);

    int flushQueue(QString *errorOut = nullptr);

    RelayTestReport testRelay();

    bool reload(QString *errorOut = nullptr);

    int deliveredCount() const;
    int filteredCount() const;
    int queuedCount() const;

private:
    bool persist(QString *errorOut = nullptr);
    void appendHistory(const RelayNotification &item);

    PhoneBridgeStore m_store;
    std::shared_ptr<IRelayTransport> m_transport;
    BridgePersistedState m_state;
};

} // namespace zethropol::phonebridge
