#pragma once

#include "PhoneRelayEngine.h"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <memory>

namespace zethropol::phonebridge {

class PhoneBridgeModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString deviceName READ deviceName NOTIFY stateChanged)
    Q_PROPERTY(QString activeDeviceId READ activeDeviceId NOTIFY stateChanged)
    Q_PROPERTY(QString sourceHost READ sourceHost NOTIFY stateChanged)
    Q_PROPERTY(QString tailscaleEndpoint READ tailscaleEndpoint NOTIFY stateChanged)
    Q_PROPERTY(QString localLanEndpoint READ localLanEndpoint NOTIFY stateChanged)
    Q_PROPERTY(QString kdeConnectDeviceId READ kdeConnectDeviceId NOTIFY stateChanged)
    Q_PROPERTY(QString webhookEndpoint READ webhookEndpoint NOTIFY stateChanged)
    Q_PROPERTY(QString preferredTransport READ preferredTransport NOTIFY stateChanged)
    Q_PROPERTY(bool paired READ paired NOTIFY stateChanged)
    Q_PROPERTY(bool passiveOnly READ passiveOnly NOTIFY stateChanged)
    Q_PROPERTY(QString pairingCode READ pairingCode NOTIFY stateChanged)
    Q_PROPERTY(QString lastSeenText READ lastSeenText NOTIFY stateChanged)
    Q_PROPERTY(QString statusBanner READ statusBanner NOTIFY stateChanged)
    Q_PROPERTY(bool relayReachable READ relayReachable NOTIFY stateChanged)
    Q_PROPERTY(int queuedCount READ queuedCount NOTIFY stateChanged)
    Q_PROPERTY(int deliveredCount READ deliveredCount NOTIFY stateChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY stateChanged)
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY stateChanged)
    Q_PROPERTY(int dedupCacheSize READ dedupCacheSize NOTIFY stateChanged)
    Q_PROPERTY(bool quietHoursEnabled READ quietHoursEnabled NOTIFY stateChanged)
    Q_PROPERTY(int quietStartHour READ quietStartHour NOTIFY stateChanged)
    Q_PROPERTY(int quietEndHour READ quietEndHour NOTIFY stateChanged)
    Q_PROPERTY(bool maskSensitiveContent READ maskSensitiveContent NOTIFY stateChanged)
    Q_PROPERTY(bool allowSystemEvents READ allowSystemEvents NOTIFY stateChanged)
    Q_PROPERTY(bool allowServiceAlerts READ allowServiceAlerts NOTIFY stateChanged)
    Q_PROPERTY(bool allowTaskComplete READ allowTaskComplete NOTIFY stateChanged)
    Q_PROPERTY(bool allowRemoteHandoff READ allowRemoteHandoff NOTIFY stateChanged)
    Q_PROPERTY(QString minimumSeverity READ minimumSeverity NOTIFY stateChanged)
    Q_PROPERTY(QStringList remoteControlHosts READ remoteControlHosts NOTIFY stateChanged)

public:
    explicit PhoneBridgeModel(const QString &dataDir = QString(),
                              std::shared_ptr<IRelayTransport> transport = nullptr,
                              QObject *parent = nullptr);

    QString deviceName() const { return m_engine.device().displayName; }
    QString activeDeviceId() const { return m_engine.activeDeviceId(); }
    QString sourceHost() const { return m_engine.device().sourceHost; }
    QString tailscaleEndpoint() const { return m_engine.device().tailscaleEndpoint; }
    QString localLanEndpoint() const { return m_engine.device().localLanEndpoint; }
    QString kdeConnectDeviceId() const { return m_engine.device().kdeConnectDeviceId; }
    QString webhookEndpoint() const { return m_engine.device().webhookEndpoint; }
    QString preferredTransport() const { return transportToString(m_engine.device().preferredTransport); }
    bool paired() const { return m_engine.device().paired; }
    bool passiveOnly() const { return m_engine.device().passiveOnly; }
    QString pairingCode() const { return m_engine.device().pairingCode; }
    QString lastSeenText() const;
    QString statusBanner() const { return m_statusBanner; }
    bool relayReachable() const { return m_relayReachable; }
    int queuedCount() const { return m_engine.queuedCount(); }
    int deliveredCount() const { return m_engine.deliveredCount(); }
    int filteredCount() const { return m_engine.filteredCount(); }
    int deviceCount() const { return m_engine.devices().isEmpty() ? 1 : m_engine.devices().size(); }
    int dedupCacheSize() const { return m_engine.dedupCacheSize(); }
    bool quietHoursEnabled() const { return m_engine.filterPolicy().quietHoursEnabled; }
    int quietStartHour() const { return m_engine.filterPolicy().quietStartHour; }
    int quietEndHour() const { return m_engine.filterPolicy().quietEndHour; }
    bool maskSensitiveContent() const { return m_engine.filterPolicy().maskSensitiveContent; }
    bool allowSystemEvents() const { return m_engine.filterPolicy().allowSystemEvents; }
    bool allowServiceAlerts() const { return m_engine.filterPolicy().allowServiceAlerts; }
    bool allowTaskComplete() const { return m_engine.filterPolicy().allowTaskComplete; }
    bool allowRemoteHandoff() const { return m_engine.filterPolicy().allowRemoteHandoff; }
    QString minimumSeverity() const { return severityToString(m_engine.filterPolicy().minimumSeverity); }
    QStringList remoteControlHosts() const { return m_engine.device().remoteControlHosts; }

    Q_INVOKABLE QVariantList recentEvents() const;
    Q_INVOKABLE QVariantList queuedEvents() const;
    Q_INVOKABLE QVariantList deviceProfiles() const;
    Q_INVOKABLE bool selectDevice(const QString &deviceId);
    Q_INVOKABLE bool addDeviceProfile(const QString &deviceId,
                                      const QString &displayName,
                                      const QString &tailscaleEndpoint,
                                      const QString &localLanEndpoint,
                                      const QString &kdeConnectId = QString());
    Q_INVOKABLE bool setDeviceProfileEnabled(const QString &deviceId, bool enabled);
    Q_INVOKABLE bool removeDeviceProfile(const QString &deviceId);
    Q_INVOKABLE bool updatePrivacyAndQuietHours(bool quietEnabled,
                                                int startHour,
                                                int endHour,
                                                bool maskSensitive,
                                                const QString &blockedAppsCsv = QString());
    Q_INVOKABLE QVariantMap healthMetrics() const;

    Q_INVOKABLE bool pairDevice(const QString &tailscaleEndpoint,
                                const QString &localLanEndpoint,
                                const QString &kdeConnectId);
    Q_INVOKABLE bool unpairDevice();
    Q_INVOKABLE bool saveTransportConfig(const QString &tailscaleEndpoint,
                                         const QString &localLanEndpoint,
                                         const QString &transportMode,
                                         const QString &webhookEndpoint = QString());
    Q_INVOKABLE bool updateFilters(bool systemEvents,
                                   bool serviceAlerts,
                                   bool taskComplete,
                                   bool remoteHandoff,
                                   const QString &minSeverity);
    Q_INVOKABLE bool sendTestNotification(const QString &title,
                                          const QString &body,
                                          const QString &category,
                                          const QString &severity);
    Q_INVOKABLE bool runRelayTest();
    Q_INVOKABLE int flushQueue();

    PhoneRelayEngine &engine() { return m_engine; }

signals:
    void stateChanged();

private slots:
    void onZciSecurityAlertRaised(const QString &severity,
                                  const QString &code,
                                  const QString &agentId,
                                  const QString &summary);

private:
    PhoneRelayEngine m_engine;
    QString m_statusBanner;
    bool m_relayReachable = false;
};

} // namespace zethropol::phonebridge
