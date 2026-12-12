#pragma once

#include "core/DeviceRegistry.h"
#include "core/PairingManager.h"
#include "notifications/NotificationService.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

namespace zethropol::devicecenter {

struct SecurityAuditResult {
    bool ok = false;
    bool noOp = false;
    bool auditRecorded = false;
    QString eventId;
    QString errorMessage;
    QString auditWarning;

    [[nodiscard]] QVariantMap toVariantMap() const
    {
        return QVariantMap{
            {QStringLiteral("ok"), ok},
            {QStringLiteral("noOp"), noOp},
            {QStringLiteral("auditRecorded"), auditRecorded},
            {QStringLiteral("eventId"), eventId},
            {QStringLiteral("error"), errorMessage},
            {QStringLiteral("auditWarning"), auditWarning}
        };
    }
};

class SecurityAuditService : public QObject {
    Q_OBJECT
public:
    explicit SecurityAuditService(DeviceRegistry *registry,
                                  PairingManager *pairingManager,
                                  NotificationService *notificationService,
                                  QObject *parent = nullptr);

    [[nodiscard]] QVariantList securityDeviceSummaries() const;

    SecurityAuditResult setPermissionWithAudit(const QString &deviceId,
                                               Capability capability,
                                               bool grant,
                                               bool userConfirmed);

    SecurityAuditResult revokeTrustWithAudit(const QString &deviceId,
                                             bool userConfirmed);

    [[nodiscard]] static QString capabilityDisplayName(Capability cap);
    [[nodiscard]] static QString trustStateDisplayName(TrustState state);

signals:
    void securityStateChanged();

private:
    bool publishSecurityAuditEvent(NotificationEvent &ev, QString *auditWarningOut);

    DeviceRegistry *m_registry = nullptr;
    PairingManager *m_pairingManager = nullptr;
    NotificationService *m_notificationService = nullptr;
};

} // namespace zethropol::devicecenter
