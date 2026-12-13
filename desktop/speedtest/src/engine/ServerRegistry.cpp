#include "ServerRegistry.h"

#include <QElapsedTimer>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <algorithm>

namespace zethropol::speedtest {

QVector<ServerEndpoint> LibreSpeedProvider::defaultServers() const
{
    auto makeLibre = [](const QString &id,
                        const QString &name,
                        const QString &loc,
                        const QString &base,
                        int capMbps) {
        ServerEndpoint ep;
        ep.id = id;
        ep.name = name;
        ep.location = loc;
        ep.provider = QStringLiteral("LibreSpeed");
        ep.pingUrl = QUrl(base + QStringLiteral("/empty.php"));
        ep.downloadUrl = QUrl(base + QStringLiteral("/garbage.php?ckSize=64"));
        ep.uploadUrl = QUrl(base + QStringLiteral("/empty.php"));
        ep.supportsDownload = true;
        ep.supportsUpload = true;
        ep.supportsUdpLoss = false;
        ep.capacityTierMbps = capMbps;
        return ep;
    };

    return {
        makeLibre(QStringLiteral("ls-fra-clouvider"),
                  QStringLiteral("Clouvider Frankfurt"),
                  QStringLiteral("Frankfurt, Almanya"),
                  QStringLiteral("https://fra.speedtest.clouvider.net/backend"),
                  10000),
        makeLibre(QStringLiteral("ls-ams-clouvider"),
                  QStringLiteral("Clouvider Amsterdam"),
                  QStringLiteral("Amsterdam, Hollanda"),
                  QStringLiteral("https://ams.speedtest.clouvider.net/backend"),
                  10000),
        makeLibre(QStringLiteral("ls-lon-clouvider"),
                  QStringLiteral("Clouvider London"),
                  QStringLiteral("Londra, Birleşik Krallık"),
                  QStringLiteral("https://lon.speedtest.clouvider.net/backend"),
                  10000),
        makeLibre(QStringLiteral("ls-nyc-clouvider"),
                  QStringLiteral("Clouvider New York"),
                  QStringLiteral("New York, ABD"),
                  QStringLiteral("https://nyc.speedtest.clouvider.net/backend"),
                  10000),
    };
}

ServerRegistry::ServerRegistry(QObject *parent)
    : QObject(parent)
{
}

void ServerRegistry::registerProvider(ISpeedTestProvider *provider)
{
    if (!provider) {
        return;
    }
    m_providers.append(provider);
    const QVector<ServerEndpoint> defaults = provider->defaultServers();
    for (const ServerEndpoint &ep : defaults) {
        if (ep.pingUrl.isValid() && ep.downloadUrl.isValid() && ep.uploadUrl.isValid()) {
            m_servers.append(ep);
        }
    }
    if (m_selectedId.isEmpty() && !m_servers.isEmpty()) {
        m_selectedId = m_servers.first().id;
    }
    emit serversUpdated();
    emit selectionChanged();
}

void ServerRegistry::setServers(const QVector<ServerEndpoint> &servers)
{
    m_servers = servers;
    if (!m_servers.isEmpty()) {
        bool found = false;
        for (const ServerEndpoint &s : m_servers) {
            if (s.id == m_selectedId) {
                found = true;
                break;
            }
        }
        if (!found) {
            m_selectedId = m_servers.first().id;
        }
    } else {
        m_selectedId.clear();
    }
    emit serversUpdated();
    emit selectionChanged();
}

void ServerRegistry::addCustomServer(const QString &name, const QString &location, const QString &baseUrl)
{
    const QString trimmed = baseUrl.endsWith(QLatin1Char('/')) ? baseUrl.chopped(1) : baseUrl.trimmed();
    const QUrl parsed(trimmed);
    if (!parsed.isValid() || (parsed.scheme() != QLatin1String("https") && parsed.scheme() != QLatin1String("http"))) {
        return;
    }
    ServerEndpoint ep;
    ep.id = QStringLiteral("custom-%1").arg(m_servers.size() + 1);
    ep.name = name.trimmed().isEmpty() ? parsed.host() : name.trimmed();
    ep.location = location.trimmed().isEmpty() ? QStringLiteral("Özel Sunucu") : location.trimmed();
    ep.provider = QStringLiteral("Custom");
    ep.pingUrl = QUrl(trimmed + QStringLiteral("/empty.php"));
    ep.downloadUrl = QUrl(trimmed + QStringLiteral("/garbage.php?ckSize=64"));
    ep.uploadUrl = QUrl(trimmed + QStringLiteral("/empty.php"));
    ep.supportsDownload = true;
    ep.supportsUpload = true;
    ep.supportsUdpLoss = false;
    m_servers.append(ep);
    emit serversUpdated();
}

void ServerRegistry::setAutoSelectEnabled(bool enabled)
{
    if (m_autoSelect != enabled) {
        m_autoSelect = enabled;
        emit selectionChanged();
    }
}

bool ServerRegistry::selectServerById(const QString &id)
{
    for (const ServerEndpoint &s : m_servers) {
        if (s.id == id) {
            m_selectedId = id;
            m_autoSelect = false;
            emit selectionChanged();
            return true;
        }
    }
    return false;
}

double ServerRegistry::scoreServer(const ServerEndpoint &s)
{
    if (!s.reachable || s.latencyMs < 0.0) {
        return 1e9;
    }
    // Lower score is better. Balance latency with capacity tier so a 10 Gbps server
    // with slightly higher ping can beat a congested low-capacity server.
    double score = s.latencyMs;
    if (s.capacityTierMbps >= 10000) {
        score *= 0.85;
    } else if (s.capacityTierMbps >= 1000) {
        score *= 0.95;
    }
    return score;
}

QVector<ServerEndpoint> ServerRegistry::rankedCandidates(const QStringList &excludeIds) const
{
    QVector<ServerEndpoint> list;
    for (const ServerEndpoint &s : m_servers) {
        if (excludeIds.contains(s.id)) {
            continue;
        }
        list.append(s);
    }
    std::sort(list.begin(), list.end(), [](const ServerEndpoint &a, const ServerEndpoint &b) {
        if (a.reachable != b.reachable) {
            return a.reachable;
        }
        return scoreServer(a) < scoreServer(b);
    });
    return list;
}

ServerEndpoint ServerRegistry::activeServer() const
{
    if (!m_autoSelect && !m_selectedId.isEmpty()) {
        for (const ServerEndpoint &s : m_servers) {
            if (s.id == m_selectedId) {
                return s;
            }
        }
    }
    const QVector<ServerEndpoint> ranked = rankedCandidates();
    return ranked.isEmpty() ? ServerEndpoint{} : ranked.first();
}

void ServerRegistry::probeAllServers(int timeoutMs)
{
    if (m_servers.isEmpty()) {
        emit probingFinished();
        return;
    }
    m_pendingProbes = m_servers.size();

    for (int i = 0; i < m_servers.size(); ++i) {
        const QString serverId = m_servers[i].id;
        QUrl url = m_servers[i].pingUrl;
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("ZethropolSpeedtest/0.2 (https://github.com/zethropol/Zethropol-OS)"));
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setTransferTimeout(std::max(500, timeoutMs));

        auto *timer = new QElapsedTimer();
        timer->start();
        QNetworkReply *reply = m_nam.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, timer, serverId]() {
            const double rtt = static_cast<double>(timer->nsecsElapsed()) / 1e6;
            delete timer;
            const bool ok = (reply->error() == QNetworkReply::NoError);
            reply->deleteLater();

            for (ServerEndpoint &s : m_servers) {
                if (s.id == serverId) {
                    s.reachable = ok;
                    s.latencyMs = ok ? rtt : -1.0;
                    break;
                }
            }
            emit serversUpdated();

            --m_pendingProbes;
            if (m_pendingProbes <= 0) {
                m_pendingProbes = 0;
                if (m_autoSelect) {
                    const ServerEndpoint best = activeServer();
                    if (!best.id.isEmpty()) {
                        m_selectedId = best.id;
                    }
                    emit selectionChanged();
                }
                emit probingFinished();
            }
        });
    }
}

} // namespace zethropol::speedtest
