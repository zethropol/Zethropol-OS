#include "transports/ConnectionManager.h"

#include <QRandomGenerator>

namespace zethropol::devicecenter {

ConnectionManager::ConnectionManager(DeviceRegistry *registry, QObject *parent)
    : QObject(parent)
    , m_registry(registry)
{
}

void ConnectionManager::registerAdapter(IConnectionAdapter *adapter)
{
    if (!adapter) {
        return;
    }
    const TransportType t = adapter->transportType();
    m_adapters.insert(t, adapter);
    m_adapterStates.insert(t, adapter->state());

    connect(adapter, &IConnectionAdapter::stateChanged, this,
            [this](TransportType transport, AdapterState st) {
                m_adapterStates.insert(transport, st);
                emit adapterStateChanged(transport, st);
            });
    connect(adapter, &IConnectionAdapter::discoveryFinished, this,
            &ConnectionManager::onAdapterDiscoveryFinished);
}

IConnectionAdapter *ConnectionManager::adapter(TransportType transport) const
{
    return m_adapters.value(transport, nullptr);
}

AdapterState ConnectionManager::adapterState(TransportType transport) const
{
    return m_adapterStates.value(transport, AdapterState::Unknown);
}

void ConnectionManager::discoverAll(int timeoutMs)
{
    for (auto it = m_adapters.constBegin(); it != m_adapters.constEnd(); ++it) {
        if (it.value()) {
            it.value()->startDiscovery(timeoutMs);
        }
    }
}

void ConnectionManager::discoverTransport(TransportType transport, int timeoutMs)
{
    if (IConnectionAdapter *ad = m_adapters.value(transport, nullptr)) {
        ad->startDiscovery(timeoutMs);
    }
}

void ConnectionManager::cancelAll()
{
    for (auto it = m_reconnectTimers.begin(); it != m_reconnectTimers.end(); ++it) {
        if (it.value()) {
            it.value()->stop();
            it.value()->deleteLater();
        }
    }
    m_reconnectTimers.clear();

    for (auto it = m_adapters.constBegin(); it != m_adapters.constEnd(); ++it) {
        if (it.value()) {
            it.value()->cancel();
        }
    }
}

QList<DiscoveredEndpoint> ConnectionManager::discoveredEndpoints(TransportType transport) const
{
    return m_discovered.value(transport);
}

QList<DiscoveredEndpoint> ConnectionManager::unmatchedEndpoints() const
{
    QList<DiscoveredEndpoint> out;
    if (!m_registry) {
        return out;
    }
    for (auto it = m_discovered.constBegin(); it != m_discovered.constEnd(); ++it) {
        for (const DiscoveredEndpoint &ep : it.value()) {
            if (!m_registry->findByTransportId(ep.transport, ep.transportDeviceId).has_value()) {
                out.append(ep);
            }
        }
    }
    return out;
}

DeviceError ConnectionManager::linkDiscoveredEndpoint(const QString &deviceId,
                                                      const DiscoveredEndpoint &endpoint,
                                                      bool userConfirmed)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }

    // 1. Always reject conflicting TrustedUnique identity evidence, even on user confirmation.
    const DeviceError conflictErr = m_registry->checkIdentityConflict(deviceId, endpoint.identityEvidences);
    if (!conflictErr.isOk()) {
        return conflictErr;
    }

    // 2. Check for an exact TrustedUnique match between endpoint and target device.
    IdentityEvidence matchedTrusted;
    for (const IdentityEvidence &inc : endpoint.identityEvidences) {
        if (inc.tier != IdentityEvidenceTier::TrustedUnique || !inc.isValid()) {
            continue;
        }
        const QStringList owners = m_registry->findDeviceIdsByTrustedEvidence(inc);
        if (owners.size() == 1 && owners.first() == recOpt->deviceId) {
            matchedTrusted = inc;
            break;
        }
    }

    if (!userConfirmed && !matchedTrusted.isValid()) {
        return DeviceError::make(
            DeviceErrorCode::InvalidArgument,
            QStringLiteral("Güvenilir kimlik kanıtı olmadan otomatik ilişkilendirme yapılamaz; kullanıcı onayı gereklidir."));
    }

    DeviceConnectionInfo info;
    info.transport = endpoint.transport;
    info.transportDeviceId = endpoint.transportDeviceId;
    info.endpointLabel = endpoint.endpointLabel;
    info.enabled = true;
    info.lastSeenUtc = QDateTime::currentDateTimeUtc();

    if (matchedTrusted.isValid()) {
        info.linkEvidence = matchedTrusted;
        if (!info.linkEvidence.recordedAtUtc.isValid()) {
            info.linkEvidence.recordedAtUtc = info.lastSeenUtc;
        }
    } else {
        info.linkEvidence.tier = IdentityEvidenceTier::UserConfirmed;
        info.linkEvidence.kind = QStringLiteral("user_confirmation");
        info.linkEvidence.value = endpoint.transportDeviceId.trimmed();
        info.linkEvidence.source = QStringLiteral("user");
        info.linkEvidence.recordedAtUtc = info.lastSeenUtc;
    }

    return m_registry->linkConnection(deviceId, info);
}

DeviceError ConnectionManager::unlinkEndpoint(const QString &deviceId,
                                              TransportType transport,
                                              const QString &transportDeviceId)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    return m_registry->unlinkConnection(deviceId, transport, transportDeviceId);
}

QList<DeviceConnectionInfo> ConnectionManager::linkedConnections(const QString &deviceId) const
{
    if (!m_registry) {
        return {};
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return {};
    }
    return recOpt->connections;
}

QStringList ConnectionManager::suggestMatchesForEndpoint(const DiscoveredEndpoint &endpoint) const
{
    QStringList suggestions;
    if (!m_registry) {
        return suggestions;
    }
    if (m_registry->findByTransportId(endpoint.transport, endpoint.transportDeviceId).has_value()) {
        return suggestions;
    }
    const QString epName = endpoint.displayName.trimmed();
    for (const DeviceRecord &rec : m_registry->devices()) {
        // Never suggest a device that has conflicting TrustedUnique evidence
        if (!m_registry->checkIdentityConflict(rec.deviceId, endpoint.identityEvidences).isOk()) {
            continue;
        }
        if (!epName.isEmpty() && rec.displayName.compare(epName, Qt::CaseInsensitive) == 0) {
            suggestions.append(rec.deviceId);
        }
    }
    return suggestions;
}

DeviceError ConnectionManager::setPreferredTransport(const QString &deviceId, TransportType transport)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    if (hasActiveTransfer(deviceId)) {
        return DeviceError::make(
            DeviceErrorCode::InvalidArgument,
            QStringLiteral("Aktif dosya aktarımı sırasında bağlantı yöntemi değiştirilemez."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    DeviceRecord updated = *recOpt;
    updated.preferredTransport = transport;
    updated.autoSwitchTransport = false;
    return m_registry->updateDevice(updated);
}

DeviceError ConnectionManager::checkSelectedTransport(const QString &deviceId) const
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const TransportType preferred = recOpt->preferredTransport;
    const AdapterState st = adapterState(preferred);
    if (st != AdapterState::Available) {
        return DeviceError::make(
            DeviceErrorCode::NotFound,
            QStringLiteral("Seçili bağlantı yöntemi (%1) şu anda kullanılamıyor; otomatik geçiş yapılmadı.")
                .arg(transportTypeToString(preferred)));
    }

    // Check whether any bound connection of preferredTransport is currently Online
    const QList<DiscoveredEndpoint> liveList = m_discovered.value(preferred);
    for (const DeviceConnectionInfo &conn : recOpt->connections) {
        if (conn.transport != preferred || !conn.enabled) {
            continue;
        }
        for (const DiscoveredEndpoint &ep : liveList) {
            if (ep.transportDeviceId == conn.transportDeviceId && ep.state == DiscoveredDeviceState::Online) {
                return DeviceError::ok();
            }
        }
    }

    return DeviceError::make(
        DeviceErrorCode::NotFound,
        QStringLiteral("Cihaz seçili bağlantı yönteminde (%1) çevrimiçi değil; otomatik geçiş yapılmadı.")
            .arg(transportTypeToString(preferred)));
}

void ConnectionManager::setActiveTransfer(const QString &deviceId, bool active)
{
    const QString id = deviceId.trimmed();
    if (id.isEmpty()) {
        return;
    }
    if (active) {
        m_activeTransfers.insert(id);
    } else {
        m_activeTransfers.remove(id);
    }
}

bool ConnectionManager::hasActiveTransfer(const QString &deviceId) const
{
    return m_activeTransfers.contains(deviceId.trimmed());
}

QString ConnectionManager::statusKey(const QString &deviceId, TransportType transport)
{
    return deviceId.trimmed() + QLatin1Char(':') + transportTypeToString(transport);
}

int ConnectionManager::computeBackoffMs(int attempt, int baseMs, int maxMs, int jitterPercent)
{
    const int clampedAttempt = qBound(1, attempt, 10);
    const int safeBase = qMax(100, baseMs);
    const int safeMax = qMax(safeBase, maxMs);
    qint64 expDelay = static_cast<qint64>(safeBase) << (clampedAttempt - 1);
    if (expDelay > safeMax) {
        expDelay = safeMax;
    }
    const int pct = (jitterPercent >= 0) ? qBound(0, jitterPercent, 25) : QRandomGenerator::global()->bounded(0, 26);
    const qint64 jitter = (expDelay * pct) / 100;
    return static_cast<int>(qMin<qint64>(safeMax, expDelay + jitter));
}

ConnectionError ConnectionManager::classifyAdapterError(const AdapterDiscoveryResult &result,
                                                        const QString &deviceId)
{
    if (result.error.isOk()) {
        return ConnectionError::ok();
    }
    if (result.cancelled) {
        return ConnectionError::make(
            ConnectionErrorCategory::Cancelled,
            QStringLiteral("CANCELLED"),
            QStringLiteral("Bağlantı işlemi iptal edildi."),
            QStringLiteral("İsterseniz bağlantıyı yeniden başlatabilirsiniz."),
            false, result.transport, deviceId);
    }
    if (result.timedOut) {
        return ConnectionError::make(
            ConnectionErrorCategory::Timeout,
            QStringLiteral("TIMEOUT"),
            QStringLiteral("Bağlantı zaman aşımına uğradı."),
            QStringLiteral("Ağ bağlantısını ve cihazın açık olduğunu kontrol edip yeniden deneyin."),
            true, result.transport, deviceId);
    }
    if (result.adapterState == AdapterState::MissingTool) {
        return ConnectionError::make(
            ConnectionErrorCategory::ToolMissing,
            QStringLiteral("TOOL_MISSING"),
            QStringLiteral("Gerekli sistem aracı bulunamadı (%1).").arg(transportTypeToString(result.transport)),
            QStringLiteral("İlgili bağlantı aracının sistemde kurulu olduğundan emin olun."),
            false, result.transport, deviceId);
    }
    if (result.adapterState == AdapterState::DaemonStopped) {
        return ConnectionError::make(
            ConnectionErrorCategory::NoNetwork,
            QStringLiteral("DAEMON_STOPPED"),
            QStringLiteral("Bağlantı servisi çalışmıyor (%1).").arg(transportTypeToString(result.transport)),
            QStringLiteral("Servisin etkin olduğunu doğrulayın."),
            true, result.transport, deviceId);
    }
    if (result.error.code == DeviceErrorCode::CorruptedData) {
        return ConnectionError::make(
            ConnectionErrorCategory::MalformedResponse,
            QStringLiteral("MALFORMED_RESPONSE"),
            QStringLiteral("Adaptörden bozuk veya beklenmeyen yanıt alındı."),
            QStringLiteral("Tekrar deneyin; sorun sürerse adaptör sürümünü kontrol edin."),
            true, result.transport, deviceId);
    }
    return ConnectionError::make(
        ConnectionErrorCategory::SystemError,
        QStringLiteral("SYSTEM_ERROR"),
        QStringLiteral("Beklenmeyen sistem hatası oluştu."),
        QStringLiteral("Bağlantıyı yeniden deneyin."),
        true, result.transport, deviceId);
}

ConnectionState ConnectionManager::deviceConnectionState(const QString &deviceId) const
{
    if (!m_registry) {
        return ConnectionState::Disconnected;
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return ConnectionState::Disconnected;
    }
    if (recOpt->trustState == TrustState::Revoked) {
        return ConnectionState::Unauthorized;
    }
    if (m_agentConnectedSessions.contains(deviceId)) {
        return ConnectionState::Connected;
    }
    return transportStatus(deviceId, recOpt->preferredTransport).state;
}

void ConnectionManager::setAgentSessionConnected(const QString &deviceId, const QByteArray &connSessionId)
{
    if (deviceId.isEmpty() || connSessionId.isEmpty()) {
        return;
    }
    m_agentConnectedSessions.insert(deviceId, connSessionId);
    emit connectionStatusChanged(deviceId, TransportType::Tailscale, ConnectionState::Connected);
}

void ConnectionManager::setAgentSessionDisconnected(const QString &deviceId, const QByteArray &connSessionId)
{
    if (deviceId.isEmpty() || !m_agentConnectedSessions.contains(deviceId)) {
        return;
    }
    if (!connSessionId.isEmpty() && m_agentConnectedSessions.value(deviceId) != connSessionId) {
        // Ignore stale disconnect from an older conn_session_id
        return;
    }
    m_agentConnectedSessions.remove(deviceId);
    emit connectionStatusChanged(deviceId, TransportType::Tailscale, deviceConnectionState(deviceId));
}

bool ConnectionManager::isAgentSessionConnected(const QString &deviceId) const
{
    return m_agentConnectedSessions.contains(deviceId);
}

void ConnectionManager::migrateTransportStatus(const QString &sourceDeviceId,
                                               const QString &targetDeviceId,
                                               TransportType transport)
{
    if (sourceDeviceId.isEmpty() || targetDeviceId.isEmpty() || sourceDeviceId == targetDeviceId) {
        return;
    }
    const QString srcKey = statusKey(sourceDeviceId, transport);
    const QString dstKey = statusKey(targetDeviceId, transport);

    // Clear any stale target entry first; source status is authoritative for the moved transport
    m_transportStatuses.remove(dstKey);

    if (m_transportStatuses.contains(srcKey)) {
        TransportConnectionStatus moved = m_transportStatuses.take(srcKey);
        m_transportStatuses.insert(dstKey, moved);
        emit connectionStatusChanged(targetDeviceId, transport, moved.state);
    } else {
        emit connectionStatusChanged(targetDeviceId, transport, ConnectionState::Disconnected);
    }
}

TransportConnectionStatus ConnectionManager::transportStatus(const QString &deviceId, TransportType transport) const
{
    const QString key = statusKey(deviceId, transport);
    if (m_transportStatuses.contains(key)) {
        return m_transportStatuses.value(key);
    }
    TransportConnectionStatus st;
    st.transport = transport;
    st.state = ConnectionState::Disconnected;
    st.quality = ConnectionQuality::Unknown;
    return st;
}

QList<TransportConnectionStatus> ConnectionManager::transportStatuses(const QString &deviceId) const
{
    QList<TransportConnectionStatus> out;
    if (!m_registry) {
        return out;
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return out;
    }
    QSet<TransportType> seen;
    for (const DeviceConnectionInfo &c : recOpt->connections) {
        if (seen.contains(c.transport)) {
            continue;
        }
        seen.insert(c.transport);
        TransportConnectionStatus st = transportStatus(deviceId, c.transport);
        if (st.transportDeviceId.isEmpty()) {
            st.transportDeviceId = c.transportDeviceId;
        }
        out.append(st);
    }
    return out;
}

ConnectionError ConnectionManager::lastErrorForDevice(const QString &deviceId) const
{
    if (!m_registry) {
        return ConnectionError::ok();
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return ConnectionError::ok();
    }
    return transportStatus(deviceId, recOpt->preferredTransport).lastError;
}

void ConnectionManager::cancelReconnectTimer(const QString &key)
{
    auto it = m_reconnectTimers.find(key);
    if (it != m_reconnectTimers.end()) {
        if (it.value()) {
            it.value()->stop();
            it.value()->deleteLater();
        }
        m_reconnectTimers.erase(it);
    }
}

void ConnectionManager::scheduleReconnectIfAllowed(const QString &deviceId, TransportType transport)
{
    if (!m_registry) {
        return;
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value() || recOpt->trustState == TrustState::Revoked) {
        return;
    }
    const QString key = statusKey(deviceId, transport);
    auto &st = m_transportStatuses[key];
    if (st.reconnectPaused || !st.lastError.retryable || st.reconnectAttempt >= st.maxReconnectAttempts) {
        return;
    }
    if (m_reconnectTimers.contains(key)) {
        return;
    }

    st.reconnectAttempt += 1;
    st.state = ConnectionState::Reconnecting;
    emit connectionStatusChanged(deviceId, transport, st.state);

    const int delayMs = computeBackoffMs(st.reconnectAttempt);
    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    m_reconnectTimers.insert(key, timer);
    connect(timer, &QTimer::timeout, this, [this, key, transport]() {
        cancelReconnectTimer(key);
        discoverTransport(transport);
    });
    timer->start(delayMs);
}

DeviceError ConnectionManager::retryConnection(const QString &deviceId)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    if (recOpt->trustState == TrustState::Revoked) {
        return DeviceError::make(
            DeviceErrorCode::AuthenticationFailed,
            QStringLiteral("Güveni iptal edilen cihaz yeniden bağlanamaz; yeni eşleştirme gerekir."));
    }
    const TransportType preferred = recOpt->preferredTransport;
    const QString key = statusKey(deviceId, preferred);
    cancelReconnectTimer(key);
    auto &st = m_transportStatuses[key];
    st.transport = preferred;
    st.reconnectPaused = false;
    st.reconnectAttempt = 0;
    st.state = ConnectionState::Connecting;
    emit connectionStatusChanged(deviceId, preferred, st.state);
    discoverTransport(preferred);
    return DeviceError::ok();
}

DeviceError ConnectionManager::disconnectDevice(const QString &deviceId)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    const TransportType preferred = recOpt->preferredTransport;
    const QString key = statusKey(deviceId, preferred);
    cancelReconnectTimer(key);
    auto &st = m_transportStatuses[key];
    st.transport = preferred;
    st.reconnectPaused = true;
    st.reconnectAttempt = 0;
    st.state = ConnectionState::Disconnected;
    st.lastError = ConnectionError::make(
        ConnectionErrorCategory::Cancelled,
        QStringLiteral("USER_DISCONNECTED"),
        QStringLiteral("Bağlantı kullanıcı tarafından durduruldu."),
        QStringLiteral("Tekrar bağlanmak için Yeniden Dene düğmesini kullanın."),
        false, preferred, deviceId);
    emit connectionStatusChanged(deviceId, preferred, st.state);
    return DeviceError::ok();
}

void ConnectionManager::onAdapterDiscoveryFinished(const AdapterDiscoveryResult &result)
{
    m_adapterStates.insert(result.transport, result.adapterState);
    if (result.error.isOk()) {
        m_discovered.insert(result.transport, result.endpoints);

        // Auto-correlate ONLY when a discovered endpoint carries a TrustedUnique evidence
        // that uniquely matches exactly one existing DeviceRecord without any conflict.
        // Auxiliary hints (name, model, IP) or missing evidence are NEVER auto-linked.
        if (m_registry) {
            for (const DiscoveredEndpoint &ep : result.endpoints) {
                if (m_registry->findByTransportId(ep.transport, ep.transportDeviceId).has_value()) {
                    continue;
                }
                QString uniqueMatchedDeviceId;
                bool ambiguous = false;
                for (const IdentityEvidence &ev : ep.identityEvidences) {
                    if (ev.tier != IdentityEvidenceTier::TrustedUnique || !ev.isValid()) {
                        continue;
                    }
                    const QStringList owners = m_registry->findDeviceIdsByTrustedEvidence(ev);
                    if (owners.size() == 1) {
                        if (uniqueMatchedDeviceId.isEmpty()) {
                            uniqueMatchedDeviceId = owners.first();
                        } else if (uniqueMatchedDeviceId != owners.first()) {
                            ambiguous = true;
                            break;
                        }
                    } else if (owners.size() > 1) {
                        ambiguous = true;
                        break;
                    }
                }
                if (!ambiguous && !uniqueMatchedDeviceId.isEmpty()) {
                    linkDiscoveredEndpoint(uniqueMatchedDeviceId, ep, /*userConfirmed=*/false);
                }
            }
        }
    }
    emit transportDiscoveryCompleted(result);

    // Update per-device, per-transport status & notify on unavailable selected transport or active transfer loss,
    // WITHOUT ever modifying preferredTransport or deleting device/trust records.
    if (m_registry) {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        for (const DeviceRecord &rec : m_registry->devices()) {
            const QString key = statusKey(rec.deviceId, result.transport);
            TransportConnectionStatus st = m_transportStatuses.value(key);
            st.transport = result.transport;
            const ConnectionState prevState = st.state;

            if (!result.error.isOk()) {
                st.lastError = classifyAdapterError(result, rec.deviceId);
                st.state = (result.adapterState == AdapterState::MissingTool)
                    ? ConnectionState::Unavailable
                    : (result.cancelled ? ConnectionState::Disconnected : ConnectionState::Error);
                m_transportStatuses.insert(key, st);
                if (prevState != st.state) {
                    emit connectionStatusChanged(rec.deviceId, result.transport, st.state);
                }
                if (prevState == ConnectionState::Connected && hasActiveTransfer(rec.deviceId)
                    && rec.preferredTransport == result.transport) {
                    emit activeTransferConnectionLost(rec.deviceId, result.transport, st.lastError);
                }
                if (prevState == ConnectionState::Connected && rec.preferredTransport == result.transport) {
                    scheduleReconnectIfAllowed(rec.deviceId, result.transport);
                }
            } else {
                // Match bound connections for this transport
                bool matched = false;
                for (const DeviceConnectionInfo &conn : rec.connections) {
                    if (conn.transport != result.transport || !conn.enabled) {
                        continue;
                    }
                    for (const DiscoveredEndpoint &ep : result.endpoints) {
                        if (ep.transportDeviceId != conn.transportDeviceId) {
                            continue;
                        }
                        matched = true;
                        st.transportDeviceId = conn.transportDeviceId;
                        st.lastDiscoveredUtc = now;
                        if (rec.trustState == TrustState::Revoked) {
                            st.state = ConnectionState::Unauthorized;
                            st.lastError = ConnectionError::make(
                                ConnectionErrorCategory::Unauthorized,
                                QStringLiteral("TRUST_REVOKED"),
                                QStringLiteral("Cihaz güveni iptal edilmiş."),
                                QStringLiteral("Yeniden eşleştirme yapın."),
                                false, result.transport, rec.deviceId);
                        } else if (ep.state == DiscoveredDeviceState::Online) {
                            cancelReconnectTimer(key);
                            st.state = ConnectionState::Connected;
                            st.lastSuccessfulCommsUtc = now;
                            st.reconnectAttempt = 0;
                            st.lastError = ConnectionError::ok();
                            // Quality is ONLY computed from real signal measurements; otherwise Unknown.
                            if (ep.signalQualityPercent >= 0) {
                                if (ep.signalQualityPercent >= 80) st.quality = ConnectionQuality::Excellent;
                                else if (ep.signalQualityPercent >= 60) st.quality = ConnectionQuality::Good;
                                else if (ep.signalQualityPercent >= 35) st.quality = ConnectionQuality::Fair;
                                else st.quality = ConnectionQuality::Poor;
                            } else {
                                st.quality = ConnectionQuality::Unknown;
                            }
                        } else if (ep.state == DiscoveredDeviceState::Unauthorized) {
                            st.state = ConnectionState::AuthenticationRequired;
                            st.lastError = ConnectionError::make(
                                ConnectionErrorCategory::AuthRequired,
                                QStringLiteral("AUTH_REQUIRED"),
                                QStringLiteral("Cihazda yetkilendirme onayı gerekiyor."),
                                QStringLiteral("Cihaz ekranındaki yetkilendirme isteğini onaylayın."),
                                false, result.transport, rec.deviceId);
                        } else {
                            st.state = ConnectionState::Disconnected;
                            st.lastError = ConnectionError::make(
                                ConnectionErrorCategory::DeviceOffline,
                                QStringLiteral("DEVICE_OFFLINE"),
                                QStringLiteral("Cihaz şu anda çevrimdışı."),
                                QStringLiteral("Cihazın açık ve aynı ağda olduğunu kontrol edin."),
                                false, result.transport, rec.deviceId);
                        }
                        break;
                    }
                    if (matched) break;
                }
                if (!matched) {
                    st.state = ConnectionState::Disconnected;
                    st.lastError = ConnectionError::make(
                        ConnectionErrorCategory::DeviceOffline,
                        QStringLiteral("DEVICE_OFFLINE"),
                        QStringLiteral("Cihaz bu taşıma yönteminde bulunamadı."),
                        QStringLiteral("Cihazın bağlantısını kontrol edin."),
                        false, result.transport, rec.deviceId);
                }
                m_transportStatuses.insert(key, st);
                if (prevState != st.state) {
                    emit connectionStatusChanged(rec.deviceId, result.transport, st.state);
                }
                if (prevState == ConnectionState::Connected && st.state != ConnectionState::Connected
                    && hasActiveTransfer(rec.deviceId) && rec.preferredTransport == result.transport) {
                    emit activeTransferConnectionLost(rec.deviceId, result.transport, st.lastError);
                }
            }

            if (rec.preferredTransport == result.transport) {
                const DeviceError check = checkSelectedTransport(rec.deviceId);
                if (!check.isOk()) {
                    emit selectedTransportUnavailable(rec.deviceId, rec.preferredTransport, check.message);
                }
            }
        }
    }
}

} // namespace zethropol::devicecenter
