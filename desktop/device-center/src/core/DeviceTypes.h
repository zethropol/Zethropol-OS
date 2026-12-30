#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace zethropol::devicecenter {

enum class DeviceType {
    Phone,
    Tablet,
    Laptop,
    Generic
};

enum class DevicePlatform {
    Unknown,
    Android,
    IOS,
    Linux,
    Windows
};

enum class TransportType {
    KdeConnect,
    Tailscale,
    Adb,
    IosUsb
};

enum class TrustState {
    Untrusted,
    PendingPairing,
    Trusted,
    Revoked
};

enum class DeviceErrorCode {
    None,
    InvalidArgument,
    DuplicateDevice,
    IdentityConflict,
    AuthenticationFailed,
    SessionExpired,
    RateLimited,
    ReplayDetected,
    NotFound,
    UnsupportedCapability,
    StorageReadError,
    StorageWriteError,
    CorruptedData,
    UnsupportedSchemaVersion
};

/// Classification of device identity evidence used for physical device correlation.
enum class IdentityEvidenceTier {
    TrustedUnique,   // Verified unique hardware/cryptographic identity (can authorize auto-correlation)
    PlatformStable,  // Platform-scoped stable identifier (e.g., KDE Connect ID, Tailscale NodeID, ADB serial)
    UserConfirmed,   // Explicitly confirmed by the user as the same physical device
    AuxiliaryHint    // Display name, manufacturer, model, IP/subnet — NEVER sufficient alone
};

struct IdentityEvidence {
    IdentityEvidenceTier tier = IdentityEvidenceTier::AuxiliaryHint;
    QString kind;   // e.g. "hardware_serial", "tailscale_node_id", "user_confirmation", "model_hint"
    QString value;
    QString source; // e.g. "kdeconnect", "tailscale", "adb", "user", "migration"
    QDateTime recordedAtUtc;

    bool isValid() const;
    bool isAuthoritative() const noexcept
    {
        return tier == IdentityEvidenceTier::TrustedUnique
               || tier == IdentityEvidenceTier::PlatformStable
               || tier == IdentityEvidenceTier::UserConfirmed;
    }

    QJsonObject toJson() const;
    static IdentityEvidence fromJson(const QJsonObject &obj, bool *ok = nullptr);
};

QString identityEvidenceTierToString(IdentityEvidenceTier tier);
IdentityEvidenceTier identityEvidenceTierFromString(const QString &value, bool *ok = nullptr);

struct DeviceError {
    DeviceErrorCode code = DeviceErrorCode::None;
    QString message;

    bool isOk() const noexcept { return code == DeviceErrorCode::None; }
    static DeviceError ok() { return {}; }
    static DeviceError make(DeviceErrorCode c, const QString &msg) { return {c, msg}; }
};

/// Transport-specific endpoint identity bound under a transport-independent DeviceRecord.
struct DeviceConnectionInfo {
    TransportType transport = TransportType::KdeConnect;
    QString transportDeviceId; // e.g., KDE Connect ID, Tailscale node/IP, ADB serial (non-sensitive)
    QString endpointLabel;     // optional human-friendly label (e.g., LAN/Tailscale hostname)
    bool enabled = true;
    QDateTime lastSeenUtc;
    IdentityEvidence linkEvidence; // why & how this endpoint was linked to the physical device

    QJsonObject toJson() const;
    static DeviceConnectionInfo fromJson(const QJsonObject &obj, bool *ok = nullptr);
};

/// Least-privilege per-device capability permissions.
/// All capabilities default to false; unsupported capabilities cannot be granted.
struct DevicePermissionSet {
    bool notifications = false;
    bool fileTransfer = false;
    bool clipboardSync = false;
    bool deviceInfo = false;
    bool appManagement = false;
    bool remoteControl = false;
    bool remoteInput = false;      // unsupported in Stage 1
    bool screenMirroring = false;  // unsupported in Stage 1

    QJsonObject toJson() const;
    static DevicePermissionSet fromJson(const QJsonObject &obj);
};

/// Optional, adapter-supplied hardware & system telemetry snapshot.
/// Values default to -1 / empty ("unsupported / not measured") and are NEVER fabricated.
struct DeviceTelemetrySnapshot {
    QString manufacturer;
    QString model;
    QString osName;
    QString osVersion;
    int batteryPercent = -1;       // -1 = unsupported
    bool batteryChargingKnown = false;
    bool batteryCharging = false;
    qint64 storageTotalBytes = -1; // -1 = unsupported
    qint64 storageUsedBytes = -1;
    QString networkLabel;
    int cpuUsagePercent = -1;      // -1 = unsupported
    qint64 ramUsedMb = -1;
    qint64 ramTotalMb = -1;
    double temperatureC = -1.0;    // < 0 = unsupported
    QString source;
    QDateTime updatedAtUtc;
};

/// Transport-independent logical device record.
struct DeviceRecord {
    QString deviceId; // unique UUID independent of any single transport
    QString displayName;
    DeviceType type = DeviceType::Generic;
    DevicePlatform platform = DevicePlatform::Unknown;
    TransportType preferredTransport = TransportType::KdeConnect;
    bool autoSwitchTransport = false; // always false by architectural contract
    QList<DeviceConnectionInfo> connections;
    QList<IdentityEvidence> identityEvidences;
    DevicePermissionSet permissions;
    TrustState trustState = TrustState::Untrusted;
    QString verifiedFingerprint; // set ONLY after mutual cryptographic verification
    QDateTime trustedAtUtc;
    QDateTime createdAtUtc;
    QDateTime updatedAtUtc;

    bool isValid() const;
    QJsonObject toJson() const;
    static DeviceRecord fromJson(const QJsonObject &obj, bool *ok = nullptr);
};

/// Logical application configuration stored separately from the device registry.
struct DeviceCenterConfig {
    static constexpr int kCurrentSchemaVersion = 1;

    int schemaVersion = kCurrentSchemaVersion;
    int discoveryIntervalSeconds = 15;
    bool localOnly = true; // cloud sync permanently disabled

    QJsonObject toJson() const;
    static DeviceCenterConfig fromJson(const QJsonObject &obj, DeviceError *errorOut = nullptr);
};

QString deviceTypeToString(DeviceType type);
DeviceType deviceTypeFromString(const QString &value, bool *ok = nullptr);

QString devicePlatformToString(DevicePlatform platform);
DevicePlatform devicePlatformFromString(const QString &value, bool *ok = nullptr);

QString transportTypeToString(TransportType type);
TransportType transportTypeFromString(const QString &value, bool *ok = nullptr);

QString trustStateToString(TrustState state);
TrustState trustStateFromString(const QString &value, bool *ok = nullptr);

} // namespace zethropol::devicecenter
