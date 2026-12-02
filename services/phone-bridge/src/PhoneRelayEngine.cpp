#include "PhoneRelayEngine.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QProcess>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QUrl>
#include <QUuid>

namespace zethropol::phonebridge {

namespace {

bool parseHostPort(const QString &endpoint, QString *hostOut, quint16 *portOut)
{
    QString candidate = endpoint.trimmed();
    if (!candidate.contains(QStringLiteral("://"))) {
        candidate.prepend(QStringLiteral("http://"));
    }
    const QUrl url(candidate);
    if (!url.isValid() || url.host().isEmpty()) {
        return false;
    }
    const int port = url.port(17160);
    if (port < 1024 || port > 65535) {
        return false;
    }
    if (hostOut) *hostOut = url.host();
    if (portOut) *portOut = static_cast<quint16>(port);
    return true;
}

bool probeTcpEndpoint(const QString &endpoint, int timeoutMs, QString *detailOut)
{
    QString host;
    quint16 port = 0;
    if (!parseHostPort(endpoint, &host, &port)) {
        if (detailOut) *detailOut = QStringLiteral("Uç nokta ayrıştırılamadı.");
        return false;
    }

    QTcpSocket socket;
    socket.connectToHost(host, port);
    if (!socket.waitForConnected(timeoutMs)) {
        if (detailOut) *detailOut = socket.errorString();
        return false;
    }
    socket.disconnectFromHost();
    if (detailOut) *detailOut = QStringLiteral("TCP bağlantısı doğrulandı (%1:%2)").arg(host).arg(port);
    return true;
}

bool sendViaKdeConnectCli(const QString &kdeDeviceId, const RelayNotification &n, QString *detailOut)
{
    const QString cli = QStandardPaths::findExecutable(QStringLiteral("kdeconnect-cli"));
    if (cli.isEmpty()) {
        if (detailOut) *detailOut = QStringLiteral("kdeconnect-cli sistemde bulunamadı.");
        return false;
    }
    if (kdeDeviceId.trimmed().isEmpty()) {
        if (detailOut) *detailOut = QStringLiteral("KDE Connect cihaz kimliği tanımlı değil.");
        return false;
    }

    QProcess proc;
    const QString msg = QStringLiteral("[%1] %2: %3").arg(n.sourceService, n.title, n.body);
    proc.start(cli, {QStringLiteral("-d"), kdeDeviceId.trimmed(), QStringLiteral("--ping-msg"), msg});
    if (!proc.waitForFinished(3000)) {
        proc.kill();
        if (detailOut) *detailOut = QStringLiteral("kdeconnect-cli zaman aşımına uğradı.");
        return false;
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        if (detailOut) {
            const QString err = QString::fromUtf8(proc.readAllStandardError()).trimmed();
            *detailOut = err.isEmpty() ? QStringLiteral("kdeconnect-cli başarısız oldu.") : err;
        }
        return false;
    }
    if (detailOut) *detailOut = QStringLiteral("KDE Connect üzerinden iletildi.");
    return true;
}

} // namespace

SystemRelayTransport::SystemRelayTransport(bool allowLiveNetwork)
    : m_allowLiveNetwork(allowLiveNetwork)
{
}

TransportProbeResult SystemRelayTransport::probe(const DeviceProfile &profile) const
{
    TransportProbeResult res;
    const EndpointValidationResult tsValid = validateRelayEndpoint(profile.tailscaleEndpoint);
    const EndpointValidationResult lanValid = validateRelayEndpoint(profile.localLanEndpoint);

    if (!m_allowLiveNetwork) {
        if (tsValid.valid && tsValid.isTailscale) {
            res.reachable = false;
            res.activeTransport = TransportKind::TailscaleRelay;
            res.endpoint = tsValid.normalizedEndpoint;
            res.detail = QStringLiteral("Canlı ağ yoklaması kapalı (çevrimdışı kuyruk modu).");
            return res;
        }
        res.detail = QStringLiteral("Geçerli uç nokta bulunamadı.");
        return res;
    }

    const bool tryTailscaleFirst = (profile.preferredTransport != TransportKind::LocalKdeConnect);
    if (tryTailscaleFirst && tsValid.valid && tsValid.isTailscale) {
        QString detail;
        if (probeTcpEndpoint(tsValid.normalizedEndpoint, 700, &detail)) {
            res.reachable = true;
            res.activeTransport = TransportKind::TailscaleRelay;
            res.endpoint = tsValid.normalizedEndpoint;
            res.detail = QStringLiteral("Tailscale rölesi erişilebilir: %1").arg(detail);
            return res;
        }
        res.endpoint = tsValid.normalizedEndpoint;
        res.detail = QStringLiteral("Tailscale uç noktası şu an erişilemiyor: %1").arg(detail);
    }

    if (profile.preferredTransport != TransportKind::TailscaleRelay && lanValid.valid && lanValid.isLocalLan) {
        QString detail;
        if (probeTcpEndpoint(lanValid.normalizedEndpoint, 400, &detail)) {
            res.reachable = true;
            res.activeTransport = TransportKind::LocalKdeConnect;
            res.endpoint = lanValid.normalizedEndpoint;
            res.detail = QStringLiteral("Yerel LAN / KDE Connect erişilebilir: %1").arg(detail);
            return res;
        }
        if (res.detail.isEmpty()) {
            res.endpoint = lanValid.normalizedEndpoint;
            res.detail = QStringLiteral("Yerel LAN uç noktası erişilemiyor: %1").arg(detail);
        }
    }

    if (res.detail.isEmpty()) {
        res.detail = QStringLiteral("Geçerli Tailscale veya yerel LAN uç noktası bulunamadı.");
    }
    return res;
}

TransportSendResult SystemRelayTransport::deliver(const DeviceProfile &profile, const RelayNotification &notification) const
{
    TransportSendResult res;
    const EndpointValidationResult tsValid = validateRelayEndpoint(profile.tailscaleEndpoint);
    const EndpointValidationResult lanValid = validateRelayEndpoint(profile.localLanEndpoint);

    if (!m_allowLiveNetwork) {
        res.delivered = false;
        res.usedTransport = TransportKind::TailscaleRelay;
        res.detail = QStringLiteral("Çevrimdışı mod; bildirim kuyruğa alındı.");
        return res;
    }

    const bool tryTailscaleFirst = (profile.preferredTransport != TransportKind::LocalKdeConnect);
    if (tryTailscaleFirst && tsValid.valid && tsValid.isTailscale) {
        QString host;
        quint16 port = 0;
        if (parseHostPort(tsValid.normalizedEndpoint, &host, &port)) {
            QTcpSocket sock;
            sock.connectToHost(host, port);
            if (sock.waitForConnected(900)) {
                const QByteArray payload = QJsonDocument(notification.toJson()).toJson(QJsonDocument::Compact) + "\n";
                sock.write(payload);
                sock.waitForBytesWritten(500);
                sock.disconnectFromHost();
                res.delivered = true;
                res.usedTransport = TransportKind::TailscaleRelay;
                res.detail = QStringLiteral("Tailscale rölesi ile gönderildi (%1)").arg(tsValid.normalizedEndpoint);
                return res;
            }
            res.detail = QStringLiteral("Tailscale rölesi erişilemiyor: %1").arg(sock.errorString());
        }
    }

    if (profile.preferredTransport != TransportKind::TailscaleRelay && lanValid.valid && lanValid.isLocalLan) {
        QString kdeDetail;
        if (sendViaKdeConnectCli(profile.kdeConnectDeviceId, notification, &kdeDetail)) {
            res.delivered = true;
            res.usedTransport = TransportKind::LocalKdeConnect;
            res.detail = kdeDetail;
            return res;
        }
        if (res.detail.isEmpty()) {
            res.detail = kdeDetail;
        } else {
            res.detail.append(QStringLiteral(" | LAN: ") + kdeDetail);
        }
    }

    if (res.detail.isEmpty()) {
        res.detail = QStringLiteral("Uygun taşıma kanalı erişilebilir değil.");
    }
    return res;
}

PhoneRelayEngine::PhoneRelayEngine(const QString &dataDir, std::shared_ptr<IRelayTransport> transport)
    : m_store(dataDir)
    , m_transport(transport ? std::move(transport) : std::make_shared<SystemRelayTransport>(true))
{
    reload(nullptr);
}

void PhoneRelayEngine::setTransport(std::shared_ptr<IRelayTransport> transport)
{
    if (transport) {
        m_transport = std::move(transport);
    }
}

bool PhoneRelayEngine::reload(QString *errorOut)
{
    BridgePersistedState loaded;
    if (!m_store.load(&loaded, errorOut)) {
        return false;
    }
    m_state = loaded;
    return true;
}

bool PhoneRelayEngine::persist(QString *errorOut)
{
    return m_store.save(m_state, errorOut);
}

void PhoneRelayEngine::appendHistory(const RelayNotification &item)
{
    m_state.history.prepend(item);
    constexpr int kMaxHistory = 200;
    while (m_state.history.size() > kMaxHistory) {
        m_state.history.removeLast();
    }
}

bool PhoneRelayEngine::updateEndpoints(const QString &tailscaleEndpoint,
                                       const QString &localLanEndpoint,
                                       TransportKind preferredTransport,
                                       QString *errorOut)
{
    const QString tsTrim = tailscaleEndpoint.trimmed();
    const QString lanTrim = localLanEndpoint.trimmed();

    if (!tsTrim.isEmpty()) {
        const EndpointValidationResult tsRes = validateRelayEndpoint(tsTrim);
        if (!tsRes.valid || !tsRes.isTailscale) {
            if (errorOut) {
                *errorOut = tsRes.valid
                    ? QStringLiteral("Tailscale uç noktası Tailscale ağına (100.64.0.0/10, fd7a:115c:a1e0::/48 veya *.ts.net) ait olmalıdır.")
                    : tsRes.reason;
            }
            return false;
        }
        m_state.device.tailscaleEndpoint = tsRes.normalizedEndpoint;
    }

    if (!lanTrim.isEmpty()) {
        const EndpointValidationResult lanRes = validateRelayEndpoint(lanTrim);
        if (!lanRes.valid || !lanRes.isLocalLan) {
            if (errorOut) {
                *errorOut = lanRes.valid
                    ? QStringLiteral("Yerel LAN uç noktası özel LAN aralığında olmalıdır (192.168.x.x, 10.x.x.x, 172.16-31.x.x).")
                    : lanRes.reason;
            }
            return false;
        }
        m_state.device.localLanEndpoint = lanRes.normalizedEndpoint;
    }

    m_state.device.preferredTransport = preferredTransport;
    return persist(errorOut);
}

bool PhoneRelayEngine::updateKdeConnectDeviceId(const QString &kdeDeviceId, QString *errorOut)
{
    m_state.device.kdeConnectDeviceId = kdeDeviceId.trimmed();
    return persist(errorOut);
}

bool PhoneRelayEngine::updateFilterPolicy(const RelayFilterPolicy &policy, QString *errorOut)
{
    m_state.filterPolicy = policy;
    m_state.filterPolicy.maxQueueSize = qBound(10, m_state.filterPolicy.maxQueueSize, 2000);
    return persist(errorOut);
}

bool PhoneRelayEngine::pairDevice(const QString &tailscaleEndpoint,
                                  const QString &kdeConnectDeviceId,
                                  QString *pairingCodeOut,
                                  QString *errorOut)
{
    const QString tsTarget = tailscaleEndpoint.trimmed().isEmpty()
        ? m_state.device.tailscaleEndpoint
        : tailscaleEndpoint.trimmed();

    const EndpointValidationResult tsRes = validateRelayEndpoint(tsTarget);
    if (!tsRes.valid || !tsRes.isTailscale) {
        if (errorOut) {
            *errorOut = tsRes.valid
                ? QStringLiteral("Eşleştirme için geçerli bir Tailscale uç noktası gereklidir.")
                : tsRes.reason;
        }
        return false;
    }

    const quint32 codeNum = QRandomGenerator::system()->bounded(100000u, 999999u);
    const QString code = QString::number(codeNum);

    m_state.device.tailscaleEndpoint = tsRes.normalizedEndpoint;
    if (!kdeConnectDeviceId.trimmed().isEmpty()) {
        m_state.device.kdeConnectDeviceId = kdeConnectDeviceId.trimmed();
    }
    m_state.device.passiveOnly = true;
    m_state.device.paired = true;
    m_state.device.pairingCode = code;
    m_state.device.pairedAtUtc = QDateTime::currentDateTimeUtc();

    if (!persist(errorOut)) {
        return false;
    }
    if (pairingCodeOut) {
        *pairingCodeOut = code;
    }
    return true;
}

bool PhoneRelayEngine::unpairDevice(QString *errorOut)
{
    m_state.device.paired = false;
    m_state.device.pairingCode.clear();
    m_state.device.pairedAtUtc = QDateTime();
    return persist(errorOut);
}

FilterDecision PhoneRelayEngine::evaluateFilter(EventCategory category, EventSeverity severity) const
{
    const RelayFilterPolicy &p = m_state.filterPolicy;

    if (category == EventCategory::DesktopControl && (p.blockDesktopControl || m_state.device.passiveOnly)) {
        return {false, QStringLiteral("Pasif köprü politikası: Masaüstü kontrol komutları telefon üzerinden engellenir; tam uzak kontrol için Lenovo G50-80 veya ASUS D515DA (Tailscale + RustDesk) kullanın.")};
    }
    if (category == EventCategory::Noise && p.dropNoise) {
        return {false, QStringLiteral("Düşük öncelikli gürültü/telemetri olayı filtrelendi.")};
    }
    if (category == EventCategory::SystemEvent && !p.allowSystemEvents) {
        return {false, QStringLiteral("Sistem olayları filtresi kapalı.")};
    }
    if (category == EventCategory::ServiceAlert && !p.allowServiceAlerts) {
        return {false, QStringLiteral("Servis uyarıları filtresi kapalı.")};
    }
    if (category == EventCategory::TaskComplete && !p.allowTaskComplete) {
        return {false, QStringLiteral("Görev tamamlanma bildirimleri filtresi kapalı.")};
    }
    if (category == EventCategory::RemoteHandoff && !p.allowRemoteHandoff) {
        return {false, QStringLiteral("Uzaktan erişim aracı bildirimleri filtresi kapalı.")};
    }
    if (static_cast<int>(severity) < static_cast<int>(p.minimumSeverity)) {
        return {false, QStringLiteral("Önem derecesi (%1) minimum eşiğin (%2) altında.")
                           .arg(severityToString(severity), severityToString(p.minimumSeverity))};
    }
    return {true, QStringLiteral("Pasif bildirim filtresinden geçti.")};
}

RelayNotification PhoneRelayEngine::sendNotification(const QString &title,
                                                     const QString &body,
                                                     EventCategory category,
                                                     EventSeverity severity,
                                                     const QString &sourceService,
                                                     QString *errorOut)
{
    RelayNotification n;
    n.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    n.title = title.trimmed().isEmpty() ? QStringLiteral("Zethropol Bildirimi") : title.trimmed();
    n.body = body.trimmed();
    n.sourceService = sourceService.trimmed().isEmpty() ? m_state.device.sourceHost : sourceService.trimmed();
    n.category = category;
    n.severity = severity;
    n.createdAtUtc = QDateTime::currentDateTimeUtc();

    const FilterDecision decision = evaluateFilter(category, severity);
    if (!decision.allowed) {
        n.status = DeliveryStatus::Filtered;
        n.statusDetail = decision.reason;
        appendHistory(n);
        persist(errorOut);
        return n;
    }

    if (!m_state.device.paired) {
        n.status = DeliveryStatus::Queued;
        n.statusDetail = QStringLiteral("Cihaz eşleştirilmediği için çevrimdışı kuyruğa alındı.");
        if (m_state.queue.size() >= m_state.filterPolicy.maxQueueSize) {
            m_state.queue.removeFirst();
        }
        m_state.queue.append(n);
        persist(errorOut);
        return n;
    }

    n.attempts = 1;
    const TransportSendResult sendRes = m_transport->deliver(m_state.device, n);
    n.transportUsed = sendRes.usedTransport;
    if (sendRes.delivered) {
        n.status = DeliveryStatus::Delivered;
        n.deliveredAtUtc = QDateTime::currentDateTimeUtc();
        n.statusDetail = sendRes.detail;
        m_state.device.lastSeenUtc = n.deliveredAtUtc;
        appendHistory(n);
    } else {
        n.status = DeliveryStatus::Queued;
        n.statusDetail = QStringLiteral("Çevrimdışı kuyruğa alındı: %1").arg(sendRes.detail);
        if (m_state.queue.size() >= m_state.filterPolicy.maxQueueSize) {
            m_state.queue.removeFirst();
        }
        m_state.queue.append(n);
    }

    persist(errorOut);
    return n;
}

int PhoneRelayEngine::flushQueue(QString *errorOut)
{
    if (!m_state.device.paired || m_state.queue.isEmpty()) {
        return 0;
    }

    int deliveredNow = 0;
    QList<RelayNotification> remaining;

    for (RelayNotification item : m_state.queue) {
        item.attempts += 1;
        const TransportSendResult sendRes = m_transport->deliver(m_state.device, item);
        item.transportUsed = sendRes.usedTransport;
        if (sendRes.delivered) {
            item.status = DeliveryStatus::Delivered;
            item.deliveredAtUtc = QDateTime::currentDateTimeUtc();
            item.statusDetail = sendRes.detail;
            m_state.device.lastSeenUtc = item.deliveredAtUtc;
            appendHistory(item);
            deliveredNow += 1;
        } else {
            item.status = DeliveryStatus::Queued;
            item.statusDetail = QStringLiteral("Beklemede (deneme %1): %2").arg(item.attempts).arg(sendRes.detail);
            remaining.append(item);
        }
    }

    m_state.queue = remaining;
    persist(errorOut);
    return deliveredNow;
}

RelayTestReport PhoneRelayEngine::testRelay()
{
    RelayTestReport report;
    const EndpointValidationResult tsRes = validateRelayEndpoint(m_state.device.tailscaleEndpoint);
    const EndpointValidationResult lanRes = validateRelayEndpoint(m_state.device.localLanEndpoint);

    report.tailscaleEndpointValid = tsRes.valid && tsRes.isTailscale;
    report.localLanEndpointValid = lanRes.valid && lanRes.isLocalLan;

    const TransportProbeResult probeRes = m_transport->probe(m_state.device);
    report.reachable = probeRes.reachable;
    report.selectedTransport = probeRes.activeTransport;
    report.ok = report.tailscaleEndpointValid && probeRes.reachable;

    if (probeRes.reachable) {
        m_state.device.lastSeenUtc = QDateTime::currentDateTimeUtc();
        persist(nullptr);
    }

    report.summary = QStringLiteral("Tailscale=%1 | LAN=%2 | Erişim=%3 (%4)")
                         .arg(report.tailscaleEndpointValid ? QStringLiteral("geçerli") : QStringLiteral("geçersiz"),
                              report.localLanEndpointValid ? QStringLiteral("geçerli") : QStringLiteral("geçersiz"),
                              report.reachable ? QStringLiteral("çevrimiçi") : QStringLiteral("çevrimdışı"),
                              probeRes.detail);
    return report;
}

int PhoneRelayEngine::deliveredCount() const
{
    int count = 0;
    for (const RelayNotification &n : m_state.history) {
        if (n.status == DeliveryStatus::Delivered) {
            ++count;
        }
    }
    return count;
}

int PhoneRelayEngine::filteredCount() const
{
    int count = 0;
    for (const RelayNotification &n : m_state.history) {
        if (n.status == DeliveryStatus::Filtered) {
            ++count;
        }
    }
    return count;
}

int PhoneRelayEngine::queuedCount() const
{
    return m_state.queue.size();
}

} // namespace zethropol::phonebridge
