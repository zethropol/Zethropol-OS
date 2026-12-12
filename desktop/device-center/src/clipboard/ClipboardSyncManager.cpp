#include "clipboard/ClipboardSyncManager.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QVariantMap>
#include <cmath>

namespace zethropol::devicecenter {

ClipboardSyncManager::ClipboardSyncManager(DeviceRegistry *registry,
                                           ConnectionManager *connectionManager,
                                           QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
    , m_clock([]() { return QDateTime::currentDateTimeUtc(); })
{
    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::connectionStatusChanged,
                this, [this](const QString &, TransportType, ConnectionState) {
                    updateClipboardConnection();
                    emit stateChanged();
                });
    }
}

ClipboardSyncManager::~ClipboardSyncManager()
{
    cancelAll();
}

void ClipboardSyncManager::setClock(ClockFn clockFn)
{
    m_clock = clockFn ? std::move(clockFn) : []() { return QDateTime::currentDateTimeUtc(); };
}

QDateTime ClipboardSyncManager::currentUtcTime() const
{
    return m_clock ? m_clock().toUTC() : QDateTime::currentDateTimeUtc();
}

void ClipboardSyncManager::registerAdapter(IClipboardAdapter *adapter)
{
    if (!adapter) return;
    m_adapters.insert(adapter->transportType(), adapter);
    connect(adapter, &IClipboardAdapter::remoteClipboardReceived,
            this, &ClipboardSyncManager::handleRemotePayload,
            Qt::UniqueConnection);
    updateClipboardConnection();
    emit stateChanged();
}

IClipboardAdapter *ClipboardSyncManager::adapter(TransportType transport) const
{
    return m_adapters.value(transport, nullptr);
}

void ClipboardSyncManager::setEnabled(bool enabled)
{
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!m_enabled) {
        cancelAll();
        m_lastStatusMessage = QStringLiteral("Pano eşitleme kapalı.");
    } else {
        m_lastStatusMessage = QStringLiteral("Pano eşitleme etkin.");
        updateClipboardConnection();
    }
    emit stateChanged();
}

void ClipboardSyncManager::setTargetDeviceEnabled(const QString &deviceId, bool enabled)
{
    const QString id = deviceId.trimmed();
    if (id.isEmpty()) return;
    if (enabled) {
        m_selectedTargetDevices.insert(id);
    } else {
        m_selectedTargetDevices.remove(id);
    }
    updateClipboardConnection();
    emit stateChanged();
}

bool ClipboardSyncManager::isTargetDeviceEnabled(const QString &deviceId) const
{
    return m_selectedTargetDevices.contains(deviceId.trimmed());
}

QStringList ClipboardSyncManager::enabledTargetDeviceIds() const
{
    return m_selectedTargetDevices.values();
}

bool ClipboardSyncManager::isDeviceOnline(const QString &deviceId) const
{
    return m_connectionManager
        && m_connectionManager->deviceConnectionState(deviceId) == ConnectionState::Connected;
}

bool ClipboardSyncManager::isDeviceEligible(const QString &deviceId, QString *reasonOut) const
{
    if (!m_registry) {
        if (reasonOut) *reasonOut = QStringLiteral("Cihaz kaydı hazır değil.");
        return false;
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        if (reasonOut) *reasonOut = QStringLiteral("Cihaz bulunamadı.");
        return false;
    }
    const DeviceRecord &rec = recOpt.value();
    IClipboardAdapter *ad = m_adapters.value(rec.preferredTransport, nullptr);
    if (!ad || !ad->isSupported()) {
        if (reasonOut) *reasonOut = QStringLiteral("Desteklenmiyor: bu platform/bağlantı için pano aktarım adaptörü yok.");
        return false;
    }
    if (rec.trustState != TrustState::Trusted) {
        if (reasonOut) *reasonOut = QStringLiteral("Cihaz güvenilir (Trusted) değil.");
        return false;
    }
    if (!PermissionPolicy::isGranted(rec.permissions, Capability::ClipboardSync)) {
        if (reasonOut) *reasonOut = QStringLiteral("Pano Eşitleme izni verilmemiş.");
        return false;
    }
    if (!isDeviceOnline(deviceId)) {
        if (reasonOut) *reasonOut = QStringLiteral("Cihaz çevrimdışı.");
        return false;
    }
    return true;
}

QVariantList ClipboardSyncManager::targetDeviceStatuses() const
{
    QVariantList out;
    if (!m_registry) return out;

    for (const auto &d : m_registry->devices()) {
        QString reason;
        const bool eligible = isDeviceEligible(d.deviceId, &reason);
        IClipboardAdapter *ad = m_adapters.value(d.preferredTransport, nullptr);
        const bool supported = ad && ad->isSupported();
        out.append(QVariantMap{
            {QStringLiteral("deviceId"), d.deviceId},
            {QStringLiteral("displayName"), d.displayName},
            {QStringLiteral("isOnline"), isDeviceOnline(d.deviceId)},
            {QStringLiteral("isTrusted"), d.trustState == TrustState::Trusted},
            {QStringLiteral("hasPermission"), PermissionPolicy::isGranted(d.permissions, Capability::ClipboardSync)},
            {QStringLiteral("adapterSupported"), supported},
            {QStringLiteral("eligible"), eligible},
            {QStringLiteral("selected"), m_selectedTargetDevices.contains(d.deviceId)},
            {QStringLiteral("statusMessage"), eligible ? QStringLiteral("Hazır") : reason}
        });
    }
    return out;
}

void ClipboardSyncManager::updateClipboardConnection()
{
    QClipboard *cb = QGuiApplication::clipboard();
    if (!cb) {
        m_clipboardConnected = false;
        return;
    }

    bool hasActiveEligibleTarget = false;
    if (m_enabled) {
        for (const QString &id : m_selectedTargetDevices) {
            if (isDeviceEligible(id)) {
                hasActiveEligibleTarget = true;
                break;
            }
        }
    }

    if (hasActiveEligibleTarget && !m_clipboardConnected) {
        connect(cb, &QClipboard::dataChanged,
                this, &ClipboardSyncManager::onSystemClipboardChanged,
                Qt::UniqueConnection);
        m_clipboardConnected = true;
    } else if (!hasActiveEligibleTarget && m_clipboardConnected) {
        disconnect(cb, &QClipboard::dataChanged,
                   this, &ClipboardSyncManager::onSystemClipboardChanged);
        m_clipboardConnected = false;
    }
}

void ClipboardSyncManager::onSystemClipboardChanged()
{
    if (!m_enabled) return;
    if (m_suppressNextLocalEcho) {
        m_suppressNextLocalEcho = false;
        ++m_suppressedLoopCount;
        emit stateChanged();
        return;
    }
    QClipboard *cb = QGuiApplication::clipboard();
    if (!cb) return;
    handleLocalMimeData(cb->mimeData());
}

QList<ClipboardSendResult> ClipboardSyncManager::handleLocalMimeData(const QMimeData *mimeData)
{
    QList<ClipboardSendResult> results;
    if (!m_enabled || !mimeData) {
        return results;
    }

    // Strict text/plain ONLY: reject images, files/URLs, HTML/rich text.
    if (mimeData->hasImage() || mimeData->hasUrls() || mimeData->hasHtml() || !mimeData->hasText()) {
        m_lastStatusMessage = QStringLiteral("Yalnızca düz metin (text/plain) pano içeriği eşitlenebilir.");
        emit syncRejected(m_lastStatusMessage);
        emit stateChanged();
        return results;
    }

    const QString text = mimeData->text();
    const QByteArray utf8 = text.toUtf8();
    if (utf8.isEmpty()) {
        return results;
    }
    if (utf8.size() > m_config.maxPayloadBytes) {
        m_lastStatusMessage = QStringLiteral("Pano içeriği 256 KiB boyut sınırını aştığı için reddedildi.");
        emit syncRejected(m_lastStatusMessage);
        emit stateChanged();
        return results;
    }

    const QString hash = computeClipboardSha256Hex(text);
    // Echo/loop suppression: do not re-broadcast content that just arrived from a remote device
    if (!m_lastAppliedRemoteMeta.contentHash.isEmpty()
        && m_lastAppliedRemoteMeta.contentHash == hash
        && !m_lastAppliedRemoteMeta.originDeviceId.isEmpty()) {
        ++m_suppressedLoopCount;
        emit stateChanged();
        return results;
    }

    ClipboardPayload payload;
    payload.text = text;
    payload.meta.originDeviceId = QStringLiteral("local");
    payload.meta.contentHash = hash;
    payload.meta.changeId = generateClipboardChangeId();
    payload.meta.timestampUtc = currentUtcTime();
    payload.meta.sizeBytes = utf8.size();
    payload.meta.mimeType = QStringLiteral("text/plain");

    m_lastLocalMeta = payload.meta;
    m_seenChangeIds.insert(payload.meta.changeId);

    for (const QString &deviceId : m_selectedTargetDevices) {
        QString reason;
        if (!isDeviceEligible(deviceId, &reason)) {
            ClipboardSendResult r;
            r.ok = false;
            r.deviceId = deviceId;
            r.errorMessage = reason;
            const auto recOpt = m_registry ? m_registry->findByDeviceId(deviceId) : std::nullopt;
            if (recOpt.has_value()) {
                IClipboardAdapter *ad = m_adapters.value(recOpt->preferredTransport, nullptr);
                r.unsupported = (!ad || !ad->isSupported());
            }
            results.append(r);
            continue;
        }

        const auto recOpt = m_registry->findByDeviceId(deviceId);
        IClipboardAdapter *ad = m_adapters.value(recOpt->preferredTransport, nullptr);
        QString endpointId;
        for (const auto &ci : recOpt->connections) {
            if (ci.transport == recOpt->preferredTransport) {
                endpointId = ci.transportDeviceId;
                break;
            }
        }
        const ClipboardSendResult r = ad->sendClipboardText(deviceId, endpointId, payload);
        results.append(r);
        if (r.ok) {
            m_lastSyncTimestampUtc = payload.meta.timestampUtc;
            m_lastStatusMessage = QStringLiteral("Metin panosu eşitlendi.");
            emit syncCompleted(deviceId, m_lastSyncTimestampUtc);
        }
    }

    emit stateChanged();
    return results;
}

bool ClipboardSyncManager::handleRemotePayload(const QString &sourceDeviceId,
                                               const ClipboardPayload &payload)
{
    if (!m_enabled) {
        return false;
    }

    QString reason;
    if (!isDeviceEligible(sourceDeviceId, &reason) || !m_selectedTargetDevices.contains(sourceDeviceId)) {
        return false;
    }

    if (payload.meta.mimeType != QLatin1String("text/plain")) {
        emit syncRejected(QStringLiteral("Desteklenmeyen pano MIME türü reddedildi."));
        return false;
    }

    const QByteArray utf8 = payload.text.toUtf8();
    if (utf8.isEmpty() || utf8.size() > m_config.maxPayloadBytes) {
        emit syncRejected(QStringLiteral("Uzak pano içeriği boyut sınırını aştığı için reddedildi."));
        return false;
    }

    // Prevent replaying the same changeId
    if (!payload.meta.changeId.isEmpty() && m_seenChangeIds.contains(payload.meta.changeId)) {
        ++m_suppressedLoopCount;
        emit stateChanged();
        return false;
    }

    const QString computedHash = computeClipboardSha256Hex(payload.text);
    // Echo suppression against identical local content
    if (!m_lastLocalMeta.contentHash.isEmpty() && m_lastLocalMeta.contentHash == computedHash) {
        if (!payload.meta.changeId.isEmpty()) {
            m_seenChangeIds.insert(payload.meta.changeId);
        }
        ++m_suppressedLoopCount;
        emit stateChanged();
        return false;
    }

    // Conflict detection: do NOT blindly overwrite if local change occurred within conflict window
    // or if clock skew makes ordering ambiguous (remote timestamp <= local timestamp).
    if (m_lastLocalMeta.timestampUtc.isValid() && payload.meta.timestampUtc.isValid()) {
        const qint64 deltaSecs = m_lastLocalMeta.timestampUtc.secsTo(payload.meta.timestampUtc);
        if (deltaSecs <= 0 || std::abs(deltaSecs) <= m_config.conflictWindowSeconds) {
            m_conflict.hasConflict = true;
            m_conflict.localMeta = m_lastLocalMeta;
            m_conflict.remotePayload = payload;
            m_conflict.remotePayload.meta.contentHash = computedHash;
            m_conflict.reason = QStringLiteral("Yerel ve uzak panoda eşzamanlı veya saat farkı nedeniyle belirsiz değişiklik algılandı.");
            m_lastStatusMessage = m_conflict.reason;
            emit conflictChanged();
            emit stateChanged();
            return false; // Wait for explicit user decision; do NOT overwrite local clipboard!
        }
    }

    ClipboardChangeMetadata appliedMeta = payload.meta;
    appliedMeta.originDeviceId = sourceDeviceId;
    appliedMeta.contentHash = computedHash;
    if (!appliedMeta.changeId.isEmpty()) {
        m_seenChangeIds.insert(appliedMeta.changeId);
    }

    applyTextToSystemClipboard(payload.text, appliedMeta);
    m_lastSyncTimestampUtc = currentUtcTime();
    m_lastStatusMessage = QStringLiteral("Uzak metin panosu uygulandı.");
    emit syncCompleted(sourceDeviceId, m_lastSyncTimestampUtc);
    emit stateChanged();
    return true;
}

void ClipboardSyncManager::applyTextToSystemClipboard(const QString &text,
                                                      const ClipboardChangeMetadata &meta)
{
    m_lastAppliedRemoteMeta = meta;
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        m_suppressNextLocalEcho = true;
        cb->setText(text);
    }
}

bool ClipboardSyncManager::resolveConflictKeepLocal()
{
    if (!m_conflict.hasConflict) return false;
    if (!m_conflict.remotePayload.meta.changeId.isEmpty()) {
        m_seenChangeIds.insert(m_conflict.remotePayload.meta.changeId);
    }
    m_conflict = ClipboardConflictState{};
    m_lastStatusMessage = QStringLiteral("Çakışma çözüldü: yerel pano korundu.");
    emit conflictChanged();
    emit stateChanged();
    return true;
}

bool ClipboardSyncManager::resolveConflictApplyRemote()
{
    if (!m_conflict.hasConflict) return false;
    const ClipboardPayload remote = m_conflict.remotePayload;
    m_conflict = ClipboardConflictState{};
    if (!remote.meta.changeId.isEmpty()) {
        m_seenChangeIds.insert(remote.meta.changeId);
    }
    applyTextToSystemClipboard(remote.text, remote.meta);
    m_lastSyncTimestampUtc = currentUtcTime();
    m_lastStatusMessage = QStringLiteral("Çakışma çözüldü: uzak pano uygulandı.");
    emit conflictChanged();
    emit stateChanged();
    return true;
}

void ClipboardSyncManager::cancelAll()
{
    if (m_clipboardConnected) {
        if (QClipboard *cb = QGuiApplication::clipboard()) {
            disconnect(cb, &QClipboard::dataChanged,
                       this, &ClipboardSyncManager::onSystemClipboardChanged);
        }
        m_clipboardConnected = false;
    }
    for (const auto &ad : m_adapters) {
        if (ad) ad->cancelAll();
    }
    if (m_conflict.hasConflict) {
        m_conflict = ClipboardConflictState{};
        emit conflictChanged();
    }
}

} // namespace zethropol::devicecenter
