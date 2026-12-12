#include "core/DeviceRegistry.h"

#include <QUuid>

namespace zethropol::devicecenter {

DeviceRegistry::DeviceRegistry(const QString &baseDirOverride)
    : m_store(baseDirOverride)
{
}

DeviceError DeviceRegistry::reload()
{
    DeviceError err;
    const QList<DeviceRecord> loaded = m_store.loadRegistry(&err);
    if (!err.isOk()) {
        return err;
    }
    m_devices = loaded;
    return DeviceError::ok();
}

DeviceError DeviceRegistry::save() const
{
    return m_store.saveRegistry(m_devices);
}

int DeviceRegistry::indexOfDeviceId(const QString &deviceId) const
{
    const QString target = deviceId.trimmed();
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices.at(i).deviceId == target) {
            return i;
        }
    }
    return -1;
}

int DeviceRegistry::indexOfTransportBinding(TransportType transport, const QString &transportDeviceId) const
{
    const QString target = transportDeviceId.trimmed();
    if (target.isEmpty()) {
        return -1;
    }
    for (int i = 0; i < m_devices.size(); ++i) {
        for (const DeviceConnectionInfo &c : m_devices.at(i).connections) {
            if (c.transport == transport && c.transportDeviceId == target) {
                return i;
            }
        }
    }
    return -1;
}

DeviceError DeviceRegistry::addDevice(DeviceRecord record, QString *assignedDeviceIdOut)
{
    record.displayName = record.displayName.trimmed();
    if (record.displayName.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Cihaz adı boş olamaz."));
    }

    if (record.deviceId.trimmed().isEmpty()) {
        record.deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    } else {
        record.deviceId = record.deviceId.trimmed();
    }

    if (indexOfDeviceId(record.deviceId) >= 0) {
        return DeviceError::make(
            DeviceErrorCode::DuplicateDevice,
            QStringLiteral("Bu deviceId zaten kayıtlı: %1").arg(record.deviceId));
    }

    // Prevent registering the same physical device twice via any existing transport identity,
    // and ensure physical deviceId is never equal to any transportDeviceId.
    for (DeviceConnectionInfo &c : record.connections) {
        c.transportDeviceId = c.transportDeviceId.trimmed();
        if (c.transportDeviceId.isEmpty()) {
            return DeviceError::make(
                DeviceErrorCode::InvalidArgument,
                QStringLiteral("Bağlantı kimliği (transportDeviceId) boş olamaz."));
        }
        if (c.transportDeviceId == record.deviceId) {
            return DeviceError::make(
                DeviceErrorCode::InvalidArgument,
                QStringLiteral("Fiziksel cihaz kimliği (deviceId) bir taşıma kimliğine eşit olamaz."));
        }
        if (indexOfTransportBinding(c.transport, c.transportDeviceId) >= 0) {
            return DeviceError::make(
                DeviceErrorCode::DuplicateDevice,
                QStringLiteral("Bu taşıma kimliği zaten başka bir cihaza bağlı."));
        }
    }

    record.autoSwitchTransport = false;
    record.permissions.remoteInput = false;
    record.permissions.screenMirroring = false;
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (!record.createdAtUtc.isValid()) {
        record.createdAtUtc = now;
    }
    record.updatedAtUtc = now;

    m_devices.append(record);
    const DeviceError saveErr = save();
    if (!saveErr.isOk()) {
        m_devices.removeLast();
        return saveErr;
    }
    if (assignedDeviceIdOut) {
        *assignedDeviceIdOut = record.deviceId;
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::updateDevice(const DeviceRecord &updatedRecord)
{
    const int idx = indexOfDeviceId(updatedRecord.deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    if (updatedRecord.displayName.trimmed().isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Cihaz adı boş olamaz."));
    }

    for (const DeviceConnectionInfo &c : updatedRecord.connections) {
        const int owner = indexOfTransportBinding(c.transport, c.transportDeviceId);
        if (owner >= 0 && owner != idx) {
            return DeviceError::make(
                DeviceErrorCode::DuplicateDevice,
                QStringLiteral("Bağlantı kimliği başka bir cihaza ait."));
        }
    }

    DeviceRecord clean = updatedRecord;
    clean.displayName = clean.displayName.trimmed();
    clean.autoSwitchTransport = false;
    clean.permissions.remoteInput = false;
    clean.permissions.screenMirroring = false;
    clean.createdAtUtc = m_devices.at(idx).createdAtUtc;
    clean.updatedAtUtc = QDateTime::currentDateTimeUtc();
    m_devices[idx] = clean;
    return save();
}

DeviceError DeviceRegistry::removeDevice(const QString &deviceId)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Silinecek cihaz bulunamadı."));
    }
    m_devices.removeAt(idx);
    return save();
}

std::optional<DeviceRecord> DeviceRegistry::findByDeviceId(const QString &deviceId) const
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return std::nullopt;
    }
    return m_devices.at(idx);
}

std::optional<DeviceRecord> DeviceRegistry::findByTransportId(TransportType transport,
                                                              const QString &transportDeviceId) const
{
    const int idx = indexOfTransportBinding(transport, transportDeviceId);
    if (idx < 0) {
        return std::nullopt;
    }
    return m_devices.at(idx);
}

QStringList DeviceRegistry::findDeviceIdsByTrustedEvidence(const IdentityEvidence &evidence) const
{
    QStringList matches;
    if (evidence.tier != IdentityEvidenceTier::TrustedUnique || !evidence.isValid()) {
        return matches;
    }
    const QString k = evidence.kind.trimmed().toLower();
    const QString v = evidence.value.trimmed();
    for (const DeviceRecord &rec : m_devices) {
        for (const IdentityEvidence &existing : rec.identityEvidences) {
            if (existing.tier == IdentityEvidenceTier::TrustedUnique
                && existing.kind.trimmed().toLower() == k
                && existing.value.trimmed() == v) {
                matches.append(rec.deviceId);
                break;
            }
        }
    }
    return matches;
}

DeviceError DeviceRegistry::checkIdentityConflict(const QString &deviceId,
                                                  const QList<IdentityEvidence> &incomingEvidences) const
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const DeviceRecord &rec = m_devices.at(idx);
    for (const IdentityEvidence &inc : incomingEvidences) {
        if (inc.tier != IdentityEvidenceTier::TrustedUnique || !inc.isValid()) {
            continue;
        }
        const QString incKind = inc.kind.trimmed().toLower();
        const QString incVal = inc.value.trimmed();
        for (const IdentityEvidence &ex : rec.identityEvidences) {
            if (ex.tier == IdentityEvidenceTier::TrustedUnique
                && ex.kind.trimmed().toLower() == incKind
                && ex.value.trimmed() != incVal) {
                return DeviceError::make(
                    DeviceErrorCode::IdentityConflict,
                    QStringLiteral("Çelişkili kimlik kanıtı (%1): mevcut değer ile gelen değer uyuşmuyor.")
                        .arg(inc.kind.trimmed()));
            }
        }
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::addIdentityEvidence(const QString &deviceId, const IdentityEvidence &evidence)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    if (!evidence.isValid()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Kimlik kanıtı geçersiz."));
    }
    const DeviceError conflictErr = checkIdentityConflict(deviceId, {evidence});
    if (!conflictErr.isOk()) {
        return conflictErr;
    }

    const DeviceRecord backup = m_devices.at(idx);
    IdentityEvidence clean = evidence;
    clean.kind = clean.kind.trimmed();
    clean.value = clean.value.trimmed();
    clean.source = clean.source.trimmed();
    if (!clean.recordedAtUtc.isValid()) {
        clean.recordedAtUtc = QDateTime::currentDateTimeUtc();
    }

    auto &evs = m_devices[idx].identityEvidences;
    bool updated = false;
    for (IdentityEvidence &ex : evs) {
        if (ex.tier == clean.tier
            && ex.kind.compare(clean.kind, Qt::CaseInsensitive) == 0
            && ex.value == clean.value) {
            ex = clean;
            updated = true;
            break;
        }
    }
    if (!updated) {
        evs.append(clean);
    }
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    const DeviceError saveErr = save();
    if (!saveErr.isOk()) {
        m_devices[idx] = backup;
        return saveErr;
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::linkConnection(const QString &deviceId, const DeviceConnectionInfo &connection)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const QString tid = connection.transportDeviceId.trimmed();
    if (tid.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("transportDeviceId boş olamaz."));
    }
    if (tid == m_devices.at(idx).deviceId) {
        return DeviceError::make(
            DeviceErrorCode::InvalidArgument,
            QStringLiteral("Fiziksel cihaz kimliği (deviceId) bir taşıma kimliğine eşit olamaz."));
    }

    const int owner = indexOfTransportBinding(connection.transport, tid);
    if (owner >= 0 && owner != idx) {
        return DeviceError::make(
            DeviceErrorCode::DuplicateDevice,
            QStringLiteral("Bu bağlantı kimliği başka bir cihaza bağlı."));
    }

    const DeviceRecord backup = m_devices.at(idx);
    DeviceConnectionInfo clean = connection;
    clean.transportDeviceId = tid;
    clean.endpointLabel = clean.endpointLabel.trimmed();

    auto &conns = m_devices[idx].connections;
    bool updated = false;
    for (int i = 0; i < conns.size(); ++i) {
        if (conns[i].transport == clean.transport && conns[i].transportDeviceId == clean.transportDeviceId) {
            conns[i] = clean;
            updated = true;
            break;
        }
    }
    if (!updated) {
        conns.append(clean);
    }
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    const DeviceError saveErr = save();
    if (!saveErr.isOk()) {
        m_devices[idx] = backup;
        return saveErr;
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::unlinkConnection(const QString &deviceId,
                                             TransportType transport,
                                             const QString &transportDeviceId)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const DeviceRecord backup = m_devices.at(idx);
    auto &conns = m_devices[idx].connections;
    for (int i = 0; i < conns.size(); ++i) {
        if (conns[i].transport == transport && conns[i].transportDeviceId == transportDeviceId.trimmed()) {
            conns.removeAt(i);
            m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
            const DeviceError saveErr = save();
            if (!saveErr.isOk()) {
                m_devices[idx] = backup;
                return saveErr;
            }
            return DeviceError::ok();
        }
    }
    return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Bağlantı kaydı bulunamadı."));
}

DeviceError DeviceRegistry::grantPermission(const QString &deviceId, Capability capability)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const DeviceError err = PermissionPolicy::grant(m_devices[idx].permissions, capability);
    if (!err.isOk()) {
        return err;
    }
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    return save();
}

DeviceError DeviceRegistry::unlinkTransport(const QString &deviceId, TransportType transport)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const QList<DeviceRecord> backup = m_devices;
    auto &conns = m_devices[idx].connections;
    int removed = 0;
    for (int i = conns.size() - 1; i >= 0; --i) {
        if (conns.at(i).transport == transport) {
            conns.removeAt(i);
            ++removed;
        }
    }
    if (removed == 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Belirtilen taşıma bağlantısı bulunamadı."));
    }
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    const DeviceError saveErr = save();
    if (!saveErr.isOk()) {
        m_devices = backup;
        return saveErr;
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::reassignKdeConnectTransport(const QString &sourceDeviceId,
                                                        const QString &targetDeviceId,
                                                        bool updateDisplayName,
                                                        bool *sourceRemovedOut)
{
    if (sourceRemovedOut) {
        *sourceRemovedOut = false;
    }
    const QString srcId = sourceDeviceId.trimmed();
    const QString dstId = targetDeviceId.trimmed();
    if (srcId.isEmpty() || dstId.isEmpty() || srcId == dstId) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Kaynak ve hedef cihaz kimlikleri geçerli ve farklı olmalıdır."));
    }
    const int srcIdx = indexOfDeviceId(srcId);
    const int dstIdx = indexOfDeviceId(dstId);
    if (srcIdx < 0 || dstIdx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound,
                                 QStringLiteral("Kaynak veya hedef cihaz kaydı bulunamadı."));
    }

    // Find KDE Connect connection on source
    int srcKdeIdx = -1;
    for (int i = 0; i < m_devices[srcIdx].connections.size(); ++i) {
        if (m_devices[srcIdx].connections.at(i).transport == TransportType::KdeConnect) {
            srcKdeIdx = i;
            break;
        }
    }
    if (srcKdeIdx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound,
                                 QStringLiteral("Kaynak cihazda taşınacak KDE Connect bağlantısı bulunamadı."));
    }

    // Reject if target already has ANY KDE Connect connection
    for (const DeviceConnectionInfo &ci : m_devices[dstIdx].connections) {
        if (ci.transport == TransportType::KdeConnect) {
            return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                     QStringLiteral("Hedef cihazda zaten bir KDE Connect bağlantısı mevcut."));
        }
    }

    const QList<DeviceRecord> backup = m_devices;
    const QDateTime now = QDateTime::currentDateTimeUtc();

    DeviceConnectionInfo movedConn = m_devices[srcIdx].connections.takeAt(srcKdeIdx);
    movedConn.lastSeenUtc = now;
    // Preserve target's TrustState, identityEvidences, permissions, and verifiedFingerprint untouched!
    m_devices[dstIdx].connections.append(movedConn);
    if (updateDisplayName) {
        const QString candidateName = m_devices[srcIdx].displayName.trimmed();
        if (!candidateName.isEmpty()) {
            m_devices[dstIdx].displayName = candidateName;
        }
    }
    m_devices[dstIdx].updatedAtUtc = now;
    m_devices[srcIdx].updatedAtUtc = now;

    // Only delete source record if Untrusted, no remaining connections, and no TrustedUnique evidences
    bool hasTrustedUnique = false;
    for (const IdentityEvidence &ev : m_devices[srcIdx].identityEvidences) {
        if (ev.tier == IdentityEvidenceTier::TrustedUnique) {
            hasTrustedUnique = true;
            break;
        }
    }
    const bool canSafelyRemoveSource =
        (m_devices[srcIdx].trustState == TrustState::Untrusted)
        && m_devices[srcIdx].connections.isEmpty()
        && !hasTrustedUnique;

    if (canSafelyRemoveSource) {
        m_devices.removeAt(srcIdx);
    }

    const DeviceError saveErr = save();
    if (!saveErr.isOk()) {
        m_devices = backup;
        return saveErr;
    }
    if (sourceRemovedOut) {
        *sourceRemovedOut = canSafelyRemoveSource;
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::revokePermission(const QString &deviceId, Capability capability)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    PermissionPolicy::revoke(m_devices[idx].permissions, capability);
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    return save();
}

DeviceError DeviceRegistry::revokeAllPermissions(const QString &deviceId)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    PermissionPolicy::revokeAll(m_devices[idx].permissions);
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    return save();
}

DeviceError DeviceRegistry::setTrustState(const QString &deviceId,
                                          TrustState newState,
                                          const QString &verifiedFingerprint)
{
    const int idx = indexOfDeviceId(deviceId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const DeviceRecord backup = m_devices.at(idx);
    // Revoked device MUST NOT jump straight to Trusted without a new PendingPairing flow.
    if (backup.trustState == TrustState::Revoked && newState == TrustState::Trusted) {
        return DeviceError::make(
            DeviceErrorCode::AuthenticationFailed,
            QStringLiteral("İptal edilen cihazın güveni otomatik geri yüklenemez; yeni eşleştirme gerekir."));
    }
    m_devices[idx].trustState = newState;
    if (newState == TrustState::Trusted) {
        if (!verifiedFingerprint.trimmed().isEmpty()) {
            m_devices[idx].verifiedFingerprint = verifiedFingerprint.trimmed();
        }
        m_devices[idx].trustedAtUtc = QDateTime::currentDateTimeUtc();
    } else if (newState == TrustState::Revoked) {
        PermissionPolicy::revokeAll(m_devices[idx].permissions);
        m_devices[idx].verifiedFingerprint.clear();
        m_devices[idx].trustedAtUtc = QDateTime();
        // Remove revoked pairing_fingerprint TrustedUnique evidences while preserving
        // other independent transport/hardware identity evidences.
        auto &evs = m_devices[idx].identityEvidences;
        evs.erase(std::remove_if(evs.begin(), evs.end(), [](const IdentityEvidence &ev) {
                      return ev.tier == IdentityEvidenceTier::TrustedUnique
                             && ev.kind.compare(QStringLiteral("pairing_fingerprint"), Qt::CaseInsensitive) == 0;
                  }),
                  evs.end());
    }
    m_devices[idx].updatedAtUtc = QDateTime::currentDateTimeUtc();
    const DeviceError saveErr = save();
    if (!saveErr.isOk()) {
        m_devices[idx] = backup;
        return saveErr;
    }
    return DeviceError::ok();
}

DeviceError DeviceRegistry::revokeTrust(const QString &deviceId)
{
    return setTrustState(deviceId, TrustState::Revoked);
}

} // namespace zethropol::devicecenter
