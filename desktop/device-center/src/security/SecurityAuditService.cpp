#include "security/SecurityAuditService.h"

namespace zethropol::devicecenter {

SecurityAuditService::SecurityAuditService(DeviceRegistry *registry,
                                           PairingManager *pairingManager,
                                           NotificationService *notificationService,
                                           QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_pairingManager(pairingManager)
    , m_notificationService(notificationService)
{
}

QString SecurityAuditService::capabilityDisplayName(Capability cap)
{
    switch (cap) {
    case Capability::Notifications: return QStringLiteral("notifications");
    case Capability::FileTransfer: return QStringLiteral("file_transfer");
    case Capability::ClipboardSync: return QStringLiteral("clipboard_sync");
    case Capability::DeviceInfo: return QStringLiteral("device_info");
    case Capability::ScreenMirroring: return QStringLiteral("screen_mirroring");
    case Capability::RemoteInput: return QStringLiteral("remote_input");
    }
    return QStringLiteral("unknown");
}

QString SecurityAuditService::trustStateDisplayName(TrustState state)
{
    switch (state) {
    case TrustState::Untrusted: return QStringLiteral("untrusted");
    case TrustState::PendingPairing: return QStringLiteral("pending_pairing");
    case TrustState::Trusted: return QStringLiteral("trusted");
    case TrustState::Revoked: return QStringLiteral("revoked");
    }
    return QStringLiteral("untrusted");
}

QVariantList SecurityAuditService::securityDeviceSummaries() const
{
    QVariantList out;
    if (!m_registry) return out;

    for (const auto &d : m_registry->devices()) {
        out.append(QVariantMap{
            {QStringLiteral("deviceId"), d.deviceId},
            {QStringLiteral("displayName"), d.displayName},
            {QStringLiteral("trustState"), trustStateDisplayName(d.trustState)},
            {QStringLiteral("isTrusted"), d.trustState == TrustState::Trusted},
            {QStringLiteral("isRevoked"), d.trustState == TrustState::Revoked},
            {QStringLiteral("hasVerifiedFingerprint"), !d.verifiedFingerprint.isEmpty()},
            {QStringLiteral("permNotifications"), PermissionPolicy::isGranted(d.permissions, Capability::Notifications)},
            {QStringLiteral("permFileTransfer"), PermissionPolicy::isGranted(d.permissions, Capability::FileTransfer)},
            {QStringLiteral("permClipboardSync"), PermissionPolicy::isGranted(d.permissions, Capability::ClipboardSync)},
            {QStringLiteral("permDeviceInfo"), PermissionPolicy::isGranted(d.permissions, Capability::DeviceInfo)},
            {QStringLiteral("permAppManagement"), PermissionPolicy::isGranted(d.permissions, Capability::AppManagement)},
            {QStringLiteral("permRemoteControl"), PermissionPolicy::isGranted(d.permissions, Capability::RemoteControl)}
        });
    }
    return out;
}

bool SecurityAuditService::publishSecurityAuditEvent(NotificationEvent &ev, QString *auditWarningOut)
{
    if (!m_notificationService) {
        if (auditWarningOut) {
            *auditWarningOut = QStringLiteral("Güvenlik günlüğü servisi kullanılamıyor.");
        }
        return false;
    }

    ev.category = NotificationCategory::Security;
    ev.privacyClass = NotificationPrivacyClass::SecuritySensitive;
    if (ev.sourceModule.isEmpty()) {
        ev.sourceModule = QStringLiteral("SecurityAuditService");
    }
    ev.title = sanitizeSecuritySensitiveText(ev.title);
    ev.description = sanitizeSecuritySensitiveText(ev.description);

    const auto pub = m_notificationService->publish(ev);
    ev = pub.event;

    const QString secPath = m_notificationService->store().securityEventsFilePath();
    if (m_notificationService->store().isFileProtectedDueToError(secPath)) {
        if (auditWarningOut) {
            *auditWarningOut = QStringLiteral("Güvenlik günlüğü dosyası koruma altında; denetim kaydı diske yazılamadı.");
        }
        return false;
    }
    if (!m_notificationService->lastStorageError().isEmpty()) {
        if (auditWarningOut) {
            *auditWarningOut = m_notificationService->lastStorageError();
        }
        return false;
    }
    return true;
}

SecurityAuditResult SecurityAuditService::setPermissionWithAudit(const QString &deviceId,
                                                                 Capability capability,
                                                                 bool grant,
                                                                 bool userConfirmed)
{
    SecurityAuditResult result;
    if (!userConfirmed) {
        result.ok = false;
        result.errorMessage = QStringLiteral("İzin değişikliği için açık kullanıcı onayı gereklidir.");
        return result;
    }
    if (!m_registry) {
        result.ok = false;
        result.errorMessage = QStringLiteral("Cihaz kaydı hazır değil.");
        return result;
    }

    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        result.ok = false;
        result.errorMessage = QStringLiteral("Cihaz bulunamadı.");
        return result;
    }

    const DeviceRecord &rec = recOpt.value();
    if (grant && rec.trustState != TrustState::Trusted) {
        result.ok = false;
        result.errorMessage = QStringLiteral("Güvenilir (Trusted) olmayan cihaza izin verilemez.");
        return result;
    }

    const bool prevGranted = PermissionPolicy::isGranted(rec.permissions, capability);
    if (prevGranted == grant) {
        // Already in requested state: do NOT emit a redundant or fake audit record.
        result.ok = true;
        result.noOp = true;
        result.auditRecorded = false;
        return result;
    }

    const DeviceError err = grant
        ? m_registry->grantPermission(deviceId, capability)
        : m_registry->revokePermission(deviceId, capability);

    if (!err.isOk()) {
        result.ok = false;
        result.errorMessage = err.message;
        return result;
    }

    const QString capName = capabilityDisplayName(capability);
    const QString prevLabel = prevGranted ? QStringLiteral("granted") : QStringLiteral("revoked");
    const QString nextLabel = grant ? QStringLiteral("granted") : QStringLiteral("revoked");

    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("SecurityAuditService");
    ev.deviceId = deviceId;
    ev.severity = NotificationSeverity::Information;
    ev.title = grant
        ? QStringLiteral("Cihaz izni verildi: %1").arg(capName)
        : QStringLiteral("Cihaz izni iptal edildi: %1").arg(capName);
    ev.description = QStringLiteral("İzin=%1; Önceki=%2; Yeni=%3; Sonuç=başarılı")
                         .arg(capName, prevLabel, nextLabel);
    ev.relatedAction = NotificationAction::OpenSecurity;
    ev.actionTarget = deviceId;

    QString auditWarn;
    const bool persisted = publishSecurityAuditEvent(ev, &auditWarn);

    result.ok = true;
    result.noOp = false;
    result.auditRecorded = persisted;
    result.eventId = ev.eventId;
    result.auditWarning = auditWarn;
    emit securityStateChanged();
    return result;
}

SecurityAuditResult SecurityAuditService::revokeTrustWithAudit(const QString &deviceId,
                                                               bool userConfirmed)
{
    SecurityAuditResult result;
    if (!userConfirmed) {
        result.ok = false;
        result.errorMessage = QStringLiteral("Güven iptali için açık kullanıcı onayı gereklidir.");
        return result;
    }
    if (!m_pairingManager || !m_registry) {
        result.ok = false;
        result.errorMessage = QStringLiteral("Eşleştirme veya cihaz kaydı servisi hazır değil.");
        return result;
    }

    const DeviceError err = m_pairingManager->revokeDeviceTrust(deviceId);
    if (!err.isOk()) {
        result.ok = false;
        result.errorMessage = err.message;
        return result;
    }

    NotificationEvent ev;
    ev.sourceModule = QStringLiteral("SecurityAuditService");
    ev.deviceId = deviceId;
    ev.severity = NotificationSeverity::Warning;
    ev.title = QStringLiteral("Cihaz güveni iptal edildi");
    ev.description = QStringLiteral("Cihaz Revoked durumuna alındı, tüm izinler ve doğrulanmış parmak izi temizlendi.");
    ev.relatedAction = NotificationAction::OpenSecurity;
    ev.actionTarget = deviceId;

    QString auditWarn;
    const bool persisted = publishSecurityAuditEvent(ev, &auditWarn);

    result.ok = true;
    result.auditRecorded = persisted;
    result.eventId = ev.eventId;
    result.auditWarning = auditWarn;
    emit securityStateChanged();
    return result;
}

} // namespace zethropol::devicecenter
