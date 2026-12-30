#pragma once

#include "DesktopNotificationListener.h"
#include "PhoneBridgeStore.h"
#include "PhoneBridgeTypes.h"

#include <QHash>
#include <QList>
#include <QString>
#include <functional>
#include <memory>

namespace zethropol::phonebridge {

struct KdeConnectDeviceInfo {
    QString id;
    QString name;
};

struct KdeConnectExecResult {
    bool ok = false;
    QString detail;
};

class IKdeConnectExecutor {
public:
    virtual ~IKdeConnectExecutor() = default;
    virtual bool listAvailableDevices(QList<KdeConnectDeviceInfo> *outDevices, QString *errorOut) const = 0;
    virtual KdeConnectExecResult sendPingMessage(const QString &deviceId, const QString &message) const = 0;
};

class ProcessKdeConnectExecutor final : public IKdeConnectExecutor {
public:
    bool listAvailableDevices(QList<KdeConnectDeviceInfo> *outDevices, QString *errorOut) const override;
    KdeConnectExecResult sendPingMessage(const QString &deviceId, const QString &message) const override;

    static QList<KdeConnectDeviceInfo> parseAvailableOutput(const QString &stdoutText);
};

struct WebhookExecResult {
    bool ok = false;
    int httpStatus = 0;
    QString detail;
};

class IWebhookExecutor {
public:
    virtual ~IWebhookExecutor() = default;
    virtual WebhookExecResult probe(const QString &url) const = 0;
    virtual WebhookExecResult postNotification(const QString &url,
                                               const DeviceProfile &profile,
                                               const RelayNotification &notification) const = 0;
};

class QtNetworkWebhookExecutor final : public IWebhookExecutor {
public:
    WebhookExecResult probe(const QString &url) const override;
    WebhookExecResult postNotification(const QString &url,
                                       const DeviceProfile &profile,
                                       const RelayNotification &notification) const override;
};

struct TransportProbeResult {
    bool reachable = false;
    TransportKind activeTransport = TransportKind::LocalKdeConnect;
    QString endpoint;
    QString resolvedKdeConnectId;
    QString detail;
};

struct TransportSendResult {
    bool delivered = false;
    TransportKind usedTransport = TransportKind::LocalKdeConnect;
    QString resolvedKdeConnectId;
    QString detail;
};

class IRelayTransport {
public:
    virtual ~IRelayTransport() = default;
    virtual TransportProbeResult probe(const DeviceProfile &profile) const = 0;
    virtual TransportSendResult deliver(const DeviceProfile &profile, const RelayNotification &notification) const = 0;
};

struct AgentRelayExecResult {
    bool ok = false;
    QString detail;
};

class IZethropolAgentRelayExecutor {
public:
    virtual ~IZethropolAgentRelayExecutor() = default;
    virtual AgentRelayExecResult probe(const QString &agentDeviceId) const = 0;
    virtual AgentRelayExecResult sendNotification(const QString &agentDeviceId,
                                                  const RelayNotification &notification) const = 0;
};

class SystemRelayTransport final : public IRelayTransport {
public:
    explicit SystemRelayTransport(bool allowLiveNetwork = true,
                                  std::shared_ptr<IKdeConnectExecutor> kdeExecutor = nullptr,
                                  std::shared_ptr<IWebhookExecutor> webhookExecutor = nullptr,
                                  std::shared_ptr<IZethropolAgentRelayExecutor> agentExecutor = nullptr);

    TransportProbeResult probe(const DeviceProfile &profile) const override;
    TransportSendResult deliver(const DeviceProfile &profile, const RelayNotification &notification) const override;

    static KdeConnectDeviceInfo resolveTargetDevice(const DeviceProfile &profile,
                                                    const QList<KdeConnectDeviceInfo> &availableDevices);

private:
    bool m_allowLiveNetwork = true;
    std::shared_ptr<IKdeConnectExecutor> m_kdeExecutor;
    std::shared_ptr<IWebhookExecutor> m_webhookExecutor;
    std::shared_ptr<IZethropolAgentRelayExecutor> m_agentExecutor;
};

struct FilterDecision {
    bool allowed = false;
    QString reason;
};

struct RelayTestReport {
    bool ok = false;
    bool tailscaleEndpointValid = false;
    bool localLanEndpointValid = false;
    bool webhookEndpointValid = false;
    bool reachable = false;
    TransportKind selectedTransport = TransportKind::LocalKdeConnect;
    QString resolvedKdeConnectId;
    QString summary;
};

class PhoneRelayEngine {
public:
    explicit PhoneRelayEngine(const QString &dataDir = QString(),
                              std::shared_ptr<IRelayTransport> transport = nullptr);

    const DeviceProfile &device() const { return m_state.device; }
    const QList<DeviceProfile> &devices() const { return m_state.devices; }
    QString activeDeviceId() const { return m_state.activeDeviceId.isEmpty() ? m_state.device.deviceId : m_state.activeDeviceId; }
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

    bool updateWebhookEndpoint(const QString &webhookUrl, QString *errorOut = nullptr);

    bool updateKdeConnectDeviceId(const QString &kdeDeviceId, QString *errorOut = nullptr);

    bool updateFilterPolicy(const RelayFilterPolicy &policy, QString *errorOut = nullptr);

    bool pairDevice(const QString &tailscaleEndpoint = QString(),
                    const QString &kdeConnectDeviceId = QString(),
                    QString *pairingCodeOut = nullptr,
                    QString *errorOut = nullptr);

    bool unpairDevice(QString *errorOut = nullptr);

    // Stage 2: Multi-device profile management (e.g. Samsung Galaxy A04s + Huawei MatePad T10s)
    bool addOrUpdateDeviceProfile(const DeviceProfile &profile, QString *errorOut = nullptr);
    bool removeDeviceProfile(const QString &deviceId, QString *errorOut = nullptr);
    bool setActiveDevice(const QString &deviceId, QString *errorOut = nullptr);
    bool setDeviceEnabled(const QString &deviceId, bool enabled, QString *errorOut = nullptr);
    QList<RelayNotification> sendNotificationToAllEnabled(const QString &title,
                                                          const QString &body,
                                                          EventCategory category = EventCategory::SystemEvent,
                                                          EventSeverity severity = EventSeverity::Normal,
                                                          const QString &sourceService = QStringLiteral("dev-pc"),
                                                          QString *errorOut = nullptr);

    FilterDecision evaluateFilter(EventCategory category, EventSeverity severity) const;
    static bool isWithinQuietHours(const RelayFilterPolicy &policy, const QTime &timeUtc);
    static QString sanitizeSensitiveBody(const QString &body, bool maskEnabled);

    RelayNotification sendNotification(const QString &title,
                                       const QString &body,
                                       EventCategory category = EventCategory::SystemEvent,
                                       EventSeverity severity = EventSeverity::Normal,
                                       const QString &sourceService = QStringLiteral("dev-pc"),
                                       QString *errorOut = nullptr);

    RelayNotification ingestDesktopNotification(const DesktopNotificationEvent &event,
                                                QString *errorOut = nullptr);

    RelayNotification ingestZciSecurityAlert(const QString &severity,
                                             const QString &code,
                                             const QString &agentId,
                                             const QString &summary,
                                             QString *errorOut = nullptr);

    int flushQueue(QString *errorOut = nullptr);

    RelayTestReport testRelay();

    bool reload(QString *errorOut = nullptr);

    static constexpr int kDedupWindowSeconds = 30;
    static constexpr int kMaxDedupEntries = 256;
    static constexpr int kQueueTtlSeconds = 24 * 3600;
    static constexpr int kMaxRetryAttempts = 20;

    int deliveredCount() const;
    int filteredCount() const;
    int queuedCount() const;
    int dedupCacheSize() const { return m_recentDedup.size(); }

    void setClockForTesting(std::function<QDateTime()> clockFn) { m_clockFn = std::move(clockFn); }

private:
    QDateTime currentUtc() const;
    void pruneRecentDedup(const QDateTime &nowUtc);
    bool enqueueWithPriority(const RelayNotification &item);
    static int computeBackoffSeconds(int attempts);
    void syncActiveDeviceIntoList();
    const DeviceProfile *findDeviceProfile(const QString &deviceId) const;
    bool persist(QString *errorOut = nullptr);
    void appendHistory(const RelayNotification &item);

    PhoneBridgeStore m_store;
    std::shared_ptr<IRelayTransport> m_transport;
    BridgePersistedState m_state;
    QHash<QString, QDateTime> m_recentDedup;
    std::function<QDateTime()> m_clockFn;
};

} // namespace zethropol::phonebridge
