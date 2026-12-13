#pragma once

#include "MeasurementTypes.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QVector>

namespace zethropol::speedtest {

class ISpeedTestProvider
{
public:
    virtual ~ISpeedTestProvider() = default;
    virtual QString providerName() const = 0;
    virtual QVector<ServerEndpoint> defaultServers() const = 0;
};

class LibreSpeedProvider : public ISpeedTestProvider
{
public:
    QString providerName() const override { return QStringLiteral("LibreSpeed"); }
    QVector<ServerEndpoint> defaultServers() const override;
};

class ServerRegistry : public QObject
{
    Q_OBJECT

public:
    explicit ServerRegistry(QObject *parent = nullptr);

    void registerProvider(ISpeedTestProvider *provider);
    void setServers(const QVector<ServerEndpoint> &servers);
    void addCustomServer(const QString &name, const QString &location, const QString &baseUrl);

    QVector<ServerEndpoint> servers() const { return m_servers; }
    bool autoSelectEnabled() const { return m_autoSelect; }
    void setAutoSelectEnabled(bool enabled);

    QString selectedServerId() const { return m_selectedId; }
    bool selectServerById(const QString &id);
    ServerEndpoint activeServer() const;

    /// Returns ranked list of reachable servers (best first, balancing latency + capacity).
    QVector<ServerEndpoint> rankedCandidates(const QStringList &excludeIds = {}) const;

    /// Asynchronously probes all registered servers for reachability and HTTP/TCP latency.
    void probeAllServers(int timeoutMs = 4000);
    bool isProbing() const { return m_pendingProbes > 0; }

    static double scoreServer(const ServerEndpoint &s);

signals:
    void serversUpdated();
    void selectionChanged();
    void probingFinished();

private:
    QNetworkAccessManager m_nam;
    QVector<ISpeedTestProvider *> m_providers;
    QVector<ServerEndpoint> m_servers;
    bool m_autoSelect = true;
    QString m_selectedId;
    int m_pendingProbes = 0;
};

} // namespace zethropol::speedtest
