#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace zethropol::phonebridge {

enum class TransportKind {
    TailscaleRelay,
    LocalKdeConnect,
    Webhook,
    ZethropolAgent,
    Auto
};

enum class EventCategory {
    SystemEvent,
    ServiceAlert,
    TaskComplete,
    RemoteHandoff,
    DesktopControl,
    Noise
};

enum class EventSeverity {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

enum class DeliveryStatus {
    Queued,
    Delivered,
    Filtered,
    Failed
};

struct EndpointValidationResult {
    bool valid = false;
    bool isTailscale = false;
    bool isLocalLan = false;
    QString normalizedEndpoint;
    QString reason;
};

struct DeviceProfile {
    QString deviceId = QStringLiteral("sm-a047f-ds");
    QString displayName = QStringLiteral("Samsung A04S (SM-A047F/DS)");
    QString sourceHost = QStringLiteral("dev-pc");
    QString tailscaleEndpoint = QStringLiteral("100.64.0.47:17160");
    QString kdeConnectDeviceId;
    QString agentDeviceId;
    QString localLanEndpoint = QStringLiteral("192.168.1.47:1716");
    QString webhookEndpoint;
    QStringList remoteControlHosts = {
        QStringLiteral("Lenovo G50-80 (Tailscale + RustDesk)"),
        QStringLiteral("ASUS D515DA (Tailscale + RustDesk)")
    };
    TransportKind preferredTransport = TransportKind::Auto;
    bool passiveOnly = true;
    bool enabled = true;
    bool paired = false;
    QString pairingCode;
    QDateTime pairedAtUtc;
    QDateTime lastSeenUtc;

    QJsonObject toJson() const;
    static DeviceProfile fromJson(const QJsonObject &obj);
};

struct RelayFilterPolicy {
    bool allowSystemEvents = true;
    bool allowServiceAlerts = true;
    bool allowTaskComplete = true;
    bool allowRemoteHandoff = true;
    bool blockDesktopControl = true;
    bool dropNoise = true;
    EventSeverity minimumSeverity = EventSeverity::Normal;
    int maxQueueSize = 200;
    // Stage 4: Quiet hours, sensitive content masking, and per-app blocklist
    bool quietHoursEnabled = false;
    int quietStartHour = 23; // 0..23
    int quietEndHour = 7;    // 0..23
    bool maskSensitiveContent = true;
    QStringList blockedSourceApps;

    QJsonObject toJson() const;
    static RelayFilterPolicy fromJson(const QJsonObject &obj);
};

struct RelayNotification {
    QString id;
    QString targetDeviceId;
    QString title;
    QString body;
    QString sourceService = QStringLiteral("dev-pc");
    EventCategory category = EventCategory::SystemEvent;
    EventSeverity severity = EventSeverity::Normal;
    DeliveryStatus status = DeliveryStatus::Queued;
    TransportKind transportUsed = TransportKind::TailscaleRelay;
    QString statusDetail;
    int attempts = 0;
    QDateTime createdAtUtc;
    QDateTime deliveredAtUtc;
    QDateTime nextRetryAtUtc;

    QJsonObject toJson() const;
    static RelayNotification fromJson(const QJsonObject &obj);
};

QString transportToString(TransportKind kind);
TransportKind transportFromString(const QString &value);

QString categoryToString(EventCategory category);
EventCategory categoryFromString(const QString &value);

QString severityToString(EventSeverity severity);
EventSeverity severityFromString(const QString &value);

QString deliveryStatusToString(DeliveryStatus status);
DeliveryStatus deliveryStatusFromString(const QString &value);

EndpointValidationResult validateRelayEndpoint(const QString &endpoint);
EndpointValidationResult validateWebhookEndpoint(const QString &url);

} // namespace zethropol::phonebridge
