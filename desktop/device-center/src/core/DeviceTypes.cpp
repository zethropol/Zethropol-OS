#include "core/DeviceTypes.h"

#include <QJsonArray>

namespace zethropol::devicecenter {

QString deviceTypeToString(DeviceType type)
{
    switch (type) {
    case DeviceType::Phone:
        return QStringLiteral("phone");
    case DeviceType::Tablet:
        return QStringLiteral("tablet");
    case DeviceType::Laptop:
        return QStringLiteral("laptop");
    case DeviceType::Generic:
        return QStringLiteral("generic");
    }
    return QStringLiteral("generic");
}

DeviceType deviceTypeFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QStringLiteral("phone")) return DeviceType::Phone;
    if (v == QStringLiteral("tablet")) return DeviceType::Tablet;
    if (v == QStringLiteral("laptop")) return DeviceType::Laptop;
    if (v == QStringLiteral("generic")) return DeviceType::Generic;
    if (ok) *ok = false;
    return DeviceType::Generic;
}

QString devicePlatformToString(DevicePlatform platform)
{
    switch (platform) {
    case DevicePlatform::Unknown: return QStringLiteral("unknown");
    case DevicePlatform::Android: return QStringLiteral("android");
    case DevicePlatform::IOS: return QStringLiteral("ios");
    case DevicePlatform::Linux: return QStringLiteral("linux");
    case DevicePlatform::Windows: return QStringLiteral("windows");
    }
    return QStringLiteral("unknown");
}

DevicePlatform devicePlatformFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QStringLiteral("unknown") || v.isEmpty()) return DevicePlatform::Unknown;
    if (v == QStringLiteral("android")) return DevicePlatform::Android;
    if (v == QStringLiteral("ios")) return DevicePlatform::IOS;
    if (v == QStringLiteral("linux")) return DevicePlatform::Linux;
    if (v == QStringLiteral("windows")) return DevicePlatform::Windows;
    if (ok) *ok = false;
    return DevicePlatform::Unknown;
}

QString transportTypeToString(TransportType type)
{
    switch (type) {
    case TransportType::KdeConnect:
        return QStringLiteral("kdeconnect");
    case TransportType::Tailscale:
        return QStringLiteral("tailscale");
    case TransportType::Adb:
        return QStringLiteral("adb");
    case TransportType::IosUsb:
        return QStringLiteral("ios_usb");
    }
    return QStringLiteral("kdeconnect");
}

TransportType transportTypeFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QStringLiteral("kdeconnect")) return TransportType::KdeConnect;
    if (v == QStringLiteral("tailscale")) return TransportType::Tailscale;
    if (v == QStringLiteral("adb")) return TransportType::Adb;
    if (v == QStringLiteral("ios_usb")) return TransportType::IosUsb;
    if (ok) *ok = false;
    return TransportType::KdeConnect;
}

QString trustStateToString(TrustState state)
{
    switch (state) {
    case TrustState::Untrusted:
        return QStringLiteral("untrusted");
    case TrustState::PendingPairing:
        return QStringLiteral("pending_pairing");
    case TrustState::Trusted:
        return QStringLiteral("trusted");
    case TrustState::Revoked:
        return QStringLiteral("revoked");
    }
    return QStringLiteral("untrusted");
}

TrustState trustStateFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QStringLiteral("untrusted")) return TrustState::Untrusted;
    if (v == QStringLiteral("pending_pairing")) return TrustState::PendingPairing;
    if (v == QStringLiteral("trusted")) return TrustState::Trusted;
    if (v == QStringLiteral("revoked")) return TrustState::Revoked;
    if (ok) *ok = false;
    return TrustState::Untrusted;
}

QString identityEvidenceTierToString(IdentityEvidenceTier tier)
{
    switch (tier) {
    case IdentityEvidenceTier::TrustedUnique:
        return QStringLiteral("trusted_unique");
    case IdentityEvidenceTier::PlatformStable:
        return QStringLiteral("platform_stable");
    case IdentityEvidenceTier::UserConfirmed:
        return QStringLiteral("user_confirmed");
    case IdentityEvidenceTier::AuxiliaryHint:
        return QStringLiteral("auxiliary_hint");
    }
    return QStringLiteral("auxiliary_hint");
}

IdentityEvidenceTier identityEvidenceTierFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QStringLiteral("trusted_unique")) return IdentityEvidenceTier::TrustedUnique;
    if (v == QStringLiteral("platform_stable")) return IdentityEvidenceTier::PlatformStable;
    if (v == QStringLiteral("user_confirmed")) return IdentityEvidenceTier::UserConfirmed;
    if (v == QStringLiteral("auxiliary_hint")) return IdentityEvidenceTier::AuxiliaryHint;
    if (ok) *ok = false;
    return IdentityEvidenceTier::AuxiliaryHint;
}

bool IdentityEvidence::isValid() const
{
    return !kind.trimmed().isEmpty() && !value.trimmed().isEmpty();
}

QJsonObject IdentityEvidence::toJson() const
{
    QJsonObject obj{
        {QStringLiteral("tier"), identityEvidenceTierToString(tier)},
        {QStringLiteral("kind"), kind.trimmed()},
        {QStringLiteral("value"), value.trimmed()},
        {QStringLiteral("source"), source.trimmed()}
    };
    if (recordedAtUtc.isValid()) {
        obj.insert(QStringLiteral("recordedAtUtc"), recordedAtUtc.toUTC().toString(Qt::ISODateWithMs));
    }
    return obj;
}

IdentityEvidence IdentityEvidence::fromJson(const QJsonObject &obj, bool *ok)
{
    IdentityEvidence ev;
    bool tierOk = false;
    ev.tier = identityEvidenceTierFromString(
        obj.value(QStringLiteral("tier")).toString(QStringLiteral("auxiliary_hint")), &tierOk);
    ev.kind = obj.value(QStringLiteral("kind")).toString().trimmed();
    ev.value = obj.value(QStringLiteral("value")).toString().trimmed();
    ev.source = obj.value(QStringLiteral("source")).toString().trimmed();
    const QString ts = obj.value(QStringLiteral("recordedAtUtc")).toString();
    if (!ts.isEmpty()) {
        ev.recordedAtUtc = QDateTime::fromString(ts, Qt::ISODateWithMs).toUTC();
    }
    if (ok) {
        *ok = tierOk && ev.isValid();
    }
    return ev;
}

QJsonObject DeviceConnectionInfo::toJson() const
{
    QJsonObject obj{
        {QStringLiteral("transport"), transportTypeToString(transport)},
        {QStringLiteral("transportDeviceId"), transportDeviceId.trimmed()},
        {QStringLiteral("endpointLabel"), endpointLabel.trimmed()},
        {QStringLiteral("enabled"), enabled}
    };
    if (lastSeenUtc.isValid()) {
        obj.insert(QStringLiteral("lastSeenUtc"), lastSeenUtc.toUTC().toString(Qt::ISODateWithMs));
    }
    if (linkEvidence.isValid()) {
        obj.insert(QStringLiteral("linkEvidence"), linkEvidence.toJson());
    }
    return obj;
}

DeviceConnectionInfo DeviceConnectionInfo::fromJson(const QJsonObject &obj, bool *ok)
{
    DeviceConnectionInfo info;
    bool transportOk = false;
    info.transport = transportTypeFromString(obj.value(QStringLiteral("transport")).toString(), &transportOk);
    info.transportDeviceId = obj.value(QStringLiteral("transportDeviceId")).toString().trimmed();
    info.endpointLabel = obj.value(QStringLiteral("endpointLabel")).toString().trimmed();
    info.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
    const QString ls = obj.value(QStringLiteral("lastSeenUtc")).toString();
    if (!ls.isEmpty()) {
        info.lastSeenUtc = QDateTime::fromString(ls, Qt::ISODateWithMs).toUTC();
    }
    if (obj.contains(QStringLiteral("linkEvidence")) && obj.value(QStringLiteral("linkEvidence")).isObject()) {
        bool evOk = false;
        const IdentityEvidence ev = IdentityEvidence::fromJson(
            obj.value(QStringLiteral("linkEvidence")).toObject(), &evOk);
        if (evOk) {
            info.linkEvidence = ev;
        }
    }
    if (ok) {
        *ok = transportOk && !info.transportDeviceId.isEmpty();
    }
    return info;
}

QJsonObject DevicePermissionSet::toJson() const
{
    return QJsonObject{
        {QStringLiteral("notifications"), notifications},
        {QStringLiteral("fileTransfer"), fileTransfer},
        {QStringLiteral("clipboardSync"), clipboardSync},
        {QStringLiteral("deviceInfo"), deviceInfo},
        {QStringLiteral("appManagement"), appManagement},
        {QStringLiteral("remoteControl"), remoteControl},
        {QStringLiteral("remoteInput"), false},
        {QStringLiteral("screenMirroring"), false}
    };
}

DevicePermissionSet DevicePermissionSet::fromJson(const QJsonObject &obj)
{
    DevicePermissionSet p;
    p.notifications = obj.value(QStringLiteral("notifications")).toBool(false);
    p.fileTransfer = obj.value(QStringLiteral("fileTransfer")).toBool(false);
    p.clipboardSync = obj.value(QStringLiteral("clipboardSync")).toBool(false);
    p.deviceInfo = obj.value(QStringLiteral("deviceInfo")).toBool(false);
    p.appManagement = obj.value(QStringLiteral("appManagement")).toBool(false);
    p.remoteControl = obj.value(QStringLiteral("remoteControl")).toBool(false);
    // Unsupported capabilities are always forced false on load.
    p.remoteInput = false;
    p.screenMirroring = false;
    return p;
}

bool DeviceRecord::isValid() const
{
    return !deviceId.trimmed().isEmpty() && !displayName.trimmed().isEmpty();
}

QJsonObject DeviceRecord::toJson() const
{
    QJsonArray connArr;
    for (const DeviceConnectionInfo &c : connections) {
        connArr.append(c.toJson());
    }
    QJsonArray evArr;
    for (const IdentityEvidence &ev : identityEvidences) {
        if (ev.isValid()) {
            evArr.append(ev.toJson());
        }
    }
    return QJsonObject{
        {QStringLiteral("deviceId"), deviceId.trimmed()},
        {QStringLiteral("displayName"), displayName.trimmed()},
        {QStringLiteral("type"), deviceTypeToString(type)},
        {QStringLiteral("platform"), devicePlatformToString(platform)},
        {QStringLiteral("preferredTransport"), transportTypeToString(preferredTransport)},
        {QStringLiteral("autoSwitchTransport"), false},
        {QStringLiteral("connections"), connArr},
        {QStringLiteral("identityEvidences"), evArr},
        {QStringLiteral("permissions"), permissions.toJson()},
        {QStringLiteral("trustState"), trustStateToString(trustState)},
        {QStringLiteral("verifiedFingerprint"), verifiedFingerprint.trimmed()},
        {QStringLiteral("trustedAtUtc"), trustedAtUtc.isValid() ? trustedAtUtc.toUTC().toString(Qt::ISODateWithMs) : QString()},
        {QStringLiteral("createdAtUtc"), createdAtUtc.isValid() ? createdAtUtc.toUTC().toString(Qt::ISODateWithMs) : QString()},
        {QStringLiteral("updatedAtUtc"), updatedAtUtc.isValid() ? updatedAtUtc.toUTC().toString(Qt::ISODateWithMs) : QString()}
    };
}

DeviceRecord DeviceRecord::fromJson(const QJsonObject &obj, bool *ok)
{
    DeviceRecord rec;
    rec.deviceId = obj.value(QStringLiteral("deviceId")).toString().trimmed();
    rec.displayName = obj.value(QStringLiteral("displayName")).toString().trimmed();
    bool typeOk = false;
    rec.type = deviceTypeFromString(obj.value(QStringLiteral("type")).toString(QStringLiteral("generic")), &typeOk);
    if (obj.contains(QStringLiteral("platform"))) {
        bool platOk = false;
        const DevicePlatform p = devicePlatformFromString(obj.value(QStringLiteral("platform")).toString(), &platOk);
        rec.platform = platOk ? p : DevicePlatform::Unknown;
    } else {
        rec.platform = DevicePlatform::Unknown;
    }
    bool prefOk = false;
    rec.preferredTransport = transportTypeFromString(
        obj.value(QStringLiteral("preferredTransport")).toString(QStringLiteral("kdeconnect")), &prefOk);
    rec.autoSwitchTransport = false;

    const QJsonArray connArr = obj.value(QStringLiteral("connections")).toArray();
    for (const QJsonValue &v : connArr) {
        if (!v.isObject()) {
            continue;
        }
        bool connOk = false;
        const DeviceConnectionInfo c = DeviceConnectionInfo::fromJson(v.toObject(), &connOk);
        if (connOk) {
            rec.connections.append(c);
        }
    }

    const QJsonArray evArr = obj.value(QStringLiteral("identityEvidences")).toArray();
    for (const QJsonValue &v : evArr) {
        if (!v.isObject()) {
            continue;
        }
        bool evOk = false;
        const IdentityEvidence ev = IdentityEvidence::fromJson(v.toObject(), &evOk);
        if (evOk) {
            rec.identityEvidences.append(ev);
        }
    }

    rec.permissions = DevicePermissionSet::fromJson(obj.value(QStringLiteral("permissions")).toObject());
    if (obj.contains(QStringLiteral("trustState"))) {
        bool trustOk = false;
        const TrustState ts = trustStateFromString(obj.value(QStringLiteral("trustState")).toString(), &trustOk);
        rec.trustState = trustOk ? ts : TrustState::Untrusted;
    } else {
        rec.trustState = TrustState::Untrusted;
    }
    rec.verifiedFingerprint = obj.value(QStringLiteral("verifiedFingerprint")).toString().trimmed();
    const QString trustedAt = obj.value(QStringLiteral("trustedAtUtc")).toString();
    if (!trustedAt.isEmpty()) {
        rec.trustedAtUtc = QDateTime::fromString(trustedAt, Qt::ISODateWithMs).toUTC();
    }
    const QString created = obj.value(QStringLiteral("createdAtUtc")).toString();
    if (!created.isEmpty()) {
        rec.createdAtUtc = QDateTime::fromString(created, Qt::ISODateWithMs).toUTC();
    }
    const QString updated = obj.value(QStringLiteral("updatedAtUtc")).toString();
    if (!updated.isEmpty()) {
        rec.updatedAtUtc = QDateTime::fromString(updated, Qt::ISODateWithMs).toUTC();
    }

    if (ok) {
        *ok = rec.isValid() && typeOk && prefOk;
    }
    return rec;
}

QJsonObject DeviceCenterConfig::toJson() const
{
    return QJsonObject{
        {QStringLiteral("schemaVersion"), schemaVersion},
        {QStringLiteral("discoveryIntervalSeconds"), qBound(5, discoveryIntervalSeconds, 300)},
        {QStringLiteral("localOnly"), true}
    };
}

DeviceCenterConfig DeviceCenterConfig::fromJson(const QJsonObject &obj, DeviceError *errorOut)
{
    DeviceCenterConfig cfg;
    const int ver = obj.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (ver != kCurrentSchemaVersion) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::UnsupportedSchemaVersion,
                QStringLiteral("Desteklenmeyen yapılandırma şema sürümü: %1").arg(ver));
        }
        return cfg;
    }
    cfg.schemaVersion = ver;
    cfg.discoveryIntervalSeconds = qBound(5, obj.value(QStringLiteral("discoveryIntervalSeconds")).toInt(15), 300);
    cfg.localOnly = true;
    if (errorOut) {
        *errorOut = DeviceError::ok();
    }
    return cfg;
}

} // namespace zethropol::devicecenter
