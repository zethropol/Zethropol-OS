#pragma once

#include "core/DeviceStore.h"
#include "core/DeviceTypes.h"
#include "core/PermissionPolicy.h"

#include <QList>
#include <QString>
#include <optional>

namespace zethropol::devicecenter {

class DeviceRegistry {
public:
    explicit DeviceRegistry(const QString &baseDirOverride = QString());

    const DeviceStore &store() const { return m_store; }
    const QList<DeviceRecord> &devices() const { return m_devices; }
    int count() const { return m_devices.size(); }

    DeviceError reload();
    DeviceError save() const;

    DeviceError addDevice(DeviceRecord record, QString *assignedDeviceIdOut = nullptr);
    DeviceError updateDevice(const DeviceRecord &updatedRecord);
    DeviceError removeDevice(const QString &deviceId);

    std::optional<DeviceRecord> findByDeviceId(const QString &deviceId) const;
    std::optional<DeviceRecord> findByTransportId(TransportType transport, const QString &transportDeviceId) const;
    QStringList findDeviceIdsByTrustedEvidence(const IdentityEvidence &evidence) const;

    DeviceError checkIdentityConflict(const QString &deviceId,
                                      const QList<IdentityEvidence> &incomingEvidences) const;
    DeviceError addIdentityEvidence(const QString &deviceId, const IdentityEvidence &evidence);

    DeviceError linkConnection(const QString &deviceId, const DeviceConnectionInfo &connection);
    DeviceError unlinkConnection(const QString &deviceId, TransportType transport, const QString &transportDeviceId);
    DeviceError unlinkTransport(const QString &deviceId, TransportType transport);
    DeviceError reassignKdeConnectTransport(const QString &sourceDeviceId,
                                            const QString &targetDeviceId,
                                            bool updateDisplayName,
                                            bool *sourceRemovedOut = nullptr);

    DeviceError grantPermission(const QString &deviceId, Capability capability);
    DeviceError revokePermission(const QString &deviceId, Capability capability);
    DeviceError revokeAllPermissions(const QString &deviceId);

    DeviceError setTrustState(const QString &deviceId,
                              TrustState newState,
                              const QString &verifiedFingerprint = QString());
    DeviceError revokeTrust(const QString &deviceId);

private:
    int indexOfDeviceId(const QString &deviceId) const;
    int indexOfTransportBinding(TransportType transport, const QString &transportDeviceId) const;

    DeviceStore m_store;
    QList<DeviceRecord> m_devices;
};

} // namespace zethropol::devicecenter
