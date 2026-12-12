#include "transports/TailscaleAdapter.h"

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace zethropol::devicecenter {

TailscaleAdapter::TailscaleAdapter(IProcessRunner *runner, QObject *parent)
    : IConnectionAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

void TailscaleAdapter::setState(AdapterState s)
{
    if (m_state != s) {
        m_state = s;
        emit stateChanged(TransportType::Tailscale, m_state);
    }
}

void TailscaleAdapter::cancel()
{
    ++m_discoveryGeneration;
    if (m_runner) {
        m_runner->cancel();
    }
}

bool TailscaleAdapter::isValidTailscaleIp(const QString &ipStr)
{
    QHostAddress addr;
    if (!addr.setAddress(ipStr.trimmed())) {
        return false;
    }
    if (addr.protocol() == QAbstractSocket::IPv4Protocol) {
        const quint32 ip = addr.toIPv4Address();
        // 100.64.0.0/10
        return (ip & 0xFFC00000u) == 0x64400000u;
    }
    if (addr.protocol() == QAbstractSocket::IPv6Protocol) {
        const Q_IPV6ADDR ip6 = addr.toIPv6Address();
        // fd7a:115c:a1e0::/48
        return ip6[0] == 0xfd && ip6[1] == 0x7a && ip6[2] == 0x11
               && ip6[3] == 0x5c && ip6[4] == 0xa1 && ip6[5] == 0xe0;
    }
    return false;
}

QList<DiscoveredEndpoint> TailscaleAdapter::parseStatusJson(const QByteArray &rawJson,
                                                            bool *daemonRunningOut,
                                                            bool *jsonValidOut)
{
    if (daemonRunningOut) *daemonRunningOut = false;
    if (jsonValidOut) *jsonValidOut = false;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return {};
    }
    const QJsonObject root = doc.object();
    if (!root.contains(QStringLiteral("BackendState"))
        || !root.value(QStringLiteral("BackendState")).isString()) {
        return {};
    }
    if (jsonValidOut) *jsonValidOut = true;

    const QString backendState = root.value(QStringLiteral("BackendState")).toString();
    const bool running = (backendState == QStringLiteral("Running"));
    if (daemonRunningOut) *daemonRunningOut = running;
    if (!running) {
        return {};
    }

    QList<DiscoveredEndpoint> out;
    const QJsonObject peers = root.value(QStringLiteral("Peer")).toObject();
    for (auto it = peers.constBegin(); it != peers.constEnd(); ++it) {
        const QJsonObject peer = it.value().toObject();
        const QJsonArray ips = peer.value(QStringLiteral("TailscaleIPs")).toArray();
        QString validIp;
        for (const QJsonValue &v : ips) {
            const QString candidate = v.toString().trimmed();
            if (isValidTailscaleIp(candidate)) {
                validIp = candidate;
                break;
            }
        }
        if (validIp.isEmpty()) {
            continue;
        }
        DiscoveredEndpoint ep;
        ep.transport = TransportType::Tailscale;
        ep.transportDeviceId = validIp;
        const QString host = peer.value(QStringLiteral("HostName")).toString().trimmed();
        ep.displayName = host.isEmpty() ? validIp : host;
        const QString dns = peer.value(QStringLiteral("DNSName")).toString().trimmed();
        ep.endpointLabel = dns.isEmpty() ? validIp : dns;
        ep.isWireless = true;
        ep.state = peer.value(QStringLiteral("Online")).toBool(false)
            ? DiscoveredDeviceState::Online
            : DiscoveredDeviceState::Offline;
        const QString stableNodeId = peer.value(QStringLiteral("ID")).toString().trimmed();
        if (!stableNodeId.isEmpty()) {
            ep.identityEvidences.append({
                IdentityEvidenceTier::PlatformStable,
                QStringLiteral("tailscale_node_id"),
                stableNodeId,
                QStringLiteral("tailscale"),
                {}
            });
        }
        ep.identityEvidences.append({
            IdentityEvidenceTier::AuxiliaryHint,
            QStringLiteral("tailscale_ip"),
            validIp,
            QStringLiteral("tailscale"),
            {}
        });
        if (!host.isEmpty()) {
            ep.identityEvidences.append({
                IdentityEvidenceTier::AuxiliaryHint,
                QStringLiteral("hostname"),
                host,
                QStringLiteral("tailscale"),
                {}
            });
        }
        out.append(ep);
    }
    return out;
}

void TailscaleAdapter::startDiscovery(int timeoutMs)
{
    if (isBusy()) {
        return;
    }
    const QString bin = m_runner->findExecutable(QStringLiteral("tailscale"));
    if (bin.isEmpty()) {
        setState(AdapterState::MissingTool);
        AdapterDiscoveryResult res;
        res.transport = TransportType::Tailscale;
        res.adapterState = AdapterState::MissingTool;
        res.error = DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("tailscale CLI sistemde bulunamadı."));
        emit discoveryFinished(res);
        return;
    }

    const quint64 generation = ++m_discoveryGeneration;
    m_runner->runAsync(bin, {QStringLiteral("status"), QStringLiteral("--json")}, timeoutMs,
                       [this, generation](const ProcessRunResult &pr) {
                           if (generation != m_discoveryGeneration && !pr.cancelled) {
                               return;
                           }
                           AdapterDiscoveryResult res;
                           res.transport = TransportType::Tailscale;
                           res.timedOut = pr.timedOut;
                           res.cancelled = pr.cancelled;

                           if (pr.cancelled) {
                               res.adapterState = m_state;
                               res.error = DeviceError::make(DeviceErrorCode::InvalidArgument, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.timedOut || !pr.started) {
                               setState(AdapterState::Error);
                               res.adapterState = AdapterState::Error;
                               res.error = DeviceError::make(DeviceErrorCode::StorageReadError, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.exitCode != 0) {
                               setState(AdapterState::DaemonStopped);
                               res.adapterState = AdapterState::DaemonStopped;
                               res.error = DeviceError::make(DeviceErrorCode::NotFound,
                                                             QStringLiteral("tailscaled servisi çalışmıyor veya erişilemiyor."));
                               emit discoveryFinished(res);
                               return;
                           }

                           bool daemonRunning = false;
                           bool jsonValid = false;
                           const QList<DiscoveredEndpoint> eps = parseStatusJson(pr.stdOut.toUtf8(), &daemonRunning, &jsonValid);
                           if (!jsonValid) {
                               setState(AdapterState::Error);
                               res.adapterState = AdapterState::Error;
                               res.error = DeviceError::make(DeviceErrorCode::CorruptedData,
                                                             QStringLiteral("Tailscale JSON çıktısı geçersiz veya eksik."));
                               emit discoveryFinished(res);
                               return;
                           }
                           if (!daemonRunning) {
                               setState(AdapterState::DaemonStopped);
                               res.adapterState = AdapterState::DaemonStopped;
                               res.error = DeviceError::make(DeviceErrorCode::NotFound,
                                                             QStringLiteral("Tailscale bağlantısı etkin değil."));
                               emit discoveryFinished(res);
                               return;
                           }

                           setState(AdapterState::Available);
                           res.adapterState = AdapterState::Available;
                           res.endpoints = eps;
                           emit discoveryFinished(res);
                       });
}

} // namespace zethropol::devicecenter
