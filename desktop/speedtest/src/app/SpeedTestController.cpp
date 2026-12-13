#include "SpeedTestController.h"

#include <QVariantMap>

namespace zethropol::speedtest {

SpeedTestController::SpeedTestController(QObject *parent)
    : QObject(parent)
{
    m_registry.registerProvider(&m_libreProvider);
    const ServerEndpoint initial = m_registry.activeServer();
    m_serverName = initial.name;
    m_serverLocation = initial.location;

    if (m_history.open()) {
        refreshHistory();
    } else {
        m_historyError = m_history.lastError();
    }

    connect(&m_registry, &ServerRegistry::serversUpdated, this, &SpeedTestController::serversChanged);
    connect(&m_registry, &ServerRegistry::probingFinished, this, &SpeedTestController::serversChanged);
    connect(&m_registry, &ServerRegistry::selectionChanged, this, [this]() {
        const ServerEndpoint ep = m_registry.activeServer();
        m_serverName = ep.name;
        m_serverLocation = ep.location;
        emit serversChanged();
        emit stateChanged();
    });

    connect(&m_network, &NetworkInspector::snapshotChanged,
            this, [this](const NetworkSnapshot &, const NetworkSnapshot &curr) {
        emit networkChanged();
        if (m_engine.isRunning()) {
            m_abortedByNetworkChange = true;
            m_engine.cancelTest();
            m_errorMessage = curr.online
                ? QStringLiteral("Test sırasında ağ arayüzü veya IP değişti; ölçüm güvenilirliği için test durduruldu.")
                : QStringLiteral("Test sırasında ağ bağlantısı koptu; ölçüm iptal edildi.");
            emit stateChanged();
        }
    });

    connect(&m_engine, &MeasurementEngine::phaseChanged, this, [this](TestPhase) {
        emit stateChanged();
    });

    connect(&m_engine, &MeasurementEngine::liveMetricsUpdated,
            this, [this](double mbps, double ping, double jitter, double loadedPing,
                         int streams, double prog, qint64) {
        m_currentMbps = mbps;
        m_pingMs = ping;
        m_jitterMs = jitter;
        if (m_engine.phase() == TestPhase::Download) {
            m_downloadMbps = mbps;
            m_loadedPingDlMs = loadedPing;
        } else if (m_engine.phase() == TestPhase::Upload) {
            m_uploadMbps = mbps;
            m_loadedPingUlMs = loadedPing;
        }
        m_activeStreams = streams;
        m_progress = prog;
        emit metricsChanged();
    });

    connect(&m_engine, &MeasurementEngine::sampleRecorded,
            this, [this](bool isUpload, double, double mbps) {
        if (isUpload) {
            m_uploadSamples.append(mbps);
        } else {
            m_downloadSamples.append(mbps);
        }
        emit samplesChanged();
    });

    connect(&m_engine, &MeasurementEngine::testFinished,
            this, [this](const MeasurementResult &res) {
        if (!res.success && !res.cancelled && !m_abortedByNetworkChange && m_registry.autoSelectEnabled()) {
            // Automatic failover to next ranked candidate
            if (!m_activeServerId.isEmpty() && !m_failedServerIds.contains(m_activeServerId)) {
                m_failedServerIds.append(m_activeServerId);
            }
            const QVector<ServerEndpoint> candidates = m_registry.rankedCandidates(m_failedServerIds);
            if (!candidates.isEmpty()) {
                beginWithEndpoint(candidates.first());
                return;
            }
        }

        m_network.stopMonitoring();
        if (!m_abortedByNetworkChange) {
            m_errorMessage = res.errorMessage;
        }
        if (res.success) {
            m_pingMs = res.pingMs;
            m_jitterMs = res.jitterMs;
            m_downloadMbps = res.downloadMbps;
            m_uploadMbps = res.uploadMbps;
            m_loadedPingDlMs = res.loadedPingDownloadMs;
            m_loadedPingUlMs = res.loadedPingUploadMs;
            m_currentMbps = res.downloadMbps;
            m_progress = 1.0;
        } else {
            m_currentMbps = 0.0;
            m_progress = 0.0;
        }
        recordResultToHistory(res);
        emit metricsChanged();
        emit stateChanged();
    });
}

QString SpeedTestController::phaseId() const
{
    switch (m_engine.phase()) {
    case TestPhase::Idle:      return QStringLiteral("idle");
    case TestPhase::Latency:   return QStringLiteral("latency");
    case TestPhase::Download:  return QStringLiteral("download");
    case TestPhase::Upload:    return QStringLiteral("upload");
    case TestPhase::Computing: return QStringLiteral("computing");
    case TestPhase::Completed: return QStringLiteral("completed");
    case TestPhase::Cancelled: return QStringLiteral("cancelled");
    case TestPhase::Error:     return QStringLiteral("error");
    }
    return QStringLiteral("idle");
}

QString SpeedTestController::phaseLabel() const
{
    switch (m_engine.phase()) {
    case TestPhase::Idle:      return QStringLiteral("Hazır");
    case TestPhase::Latency:   return QStringLiteral("HTTP/TCP Gecikme Ölçülüyor...");
    case TestPhase::Download:  return QStringLiteral("İndirme Hızı Ölçülüyor...");
    case TestPhase::Upload:    return QStringLiteral("Yükleme Hızı Ölçülüyor...");
    case TestPhase::Computing: return QStringLiteral("Sonuçlar Hesaplanıyor...");
    case TestPhase::Completed: return QStringLiteral("Test Tamamlandı");
    case TestPhase::Cancelled: return QStringLiteral("Test İptal Edildi");
    case TestPhase::Error:     return QStringLiteral("Ölçüm Hatası");
    }
    return QStringLiteral("Hazır");
}

QVariantList SpeedTestController::serverList() const
{
    QVariantList out;
    for (const ServerEndpoint &s : m_registry.servers()) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), s.id);
        m.insert(QStringLiteral("name"), s.name);
        m.insert(QStringLiteral("location"), s.location);
        m.insert(QStringLiteral("provider"), s.provider);
        m.insert(QStringLiteral("reachable"), s.reachable);
        m.insert(QStringLiteral("latencyMs"), s.latencyMs);
        m.insert(QStringLiteral("capacityTierMbps"), s.capacityTierMbps);
        m.insert(QStringLiteral("supportsUdpLoss"), s.supportsUdpLoss);
        out.append(m);
    }
    return out;
}

void SpeedTestController::setAutoSelectServer(bool enabled)
{
    m_registry.setAutoSelectEnabled(enabled);
}

QString SpeedTestController::ipProtocolSummary() const
{
    const NetworkSnapshot s = m_network.snapshot();
    if (s.hasIpv4 && s.hasIpv6) return QStringLiteral("IPv4 + IPv6");
    if (s.hasIpv4) return QStringLiteral("IPv4");
    if (s.hasIpv6) return QStringLiteral("IPv6");
    return QStringLiteral("Yok");
}

void SpeedTestController::resetLiveMetrics()
{
    m_currentMbps = 0.0;
    m_downloadMbps = 0.0;
    m_uploadMbps = 0.0;
    m_pingMs = 0.0;
    m_jitterMs = 0.0;
    m_loadedPingDlMs = 0.0;
    m_loadedPingUlMs = 0.0;
    m_activeStreams = 0;
    m_progress = 0.0;
    m_errorMessage.clear();
    m_downloadSamples.clear();
    m_uploadSamples.clear();
    emit samplesChanged();
    emit metricsChanged();
}

void SpeedTestController::beginWithEndpoint(const ServerEndpoint &ep)
{
    resetLiveMetrics();
    m_activeServerId = ep.id;
    m_serverName = ep.name;
    m_serverLocation = ep.location;
    emit stateChanged();

    MeasurementConfig cfg = m_hasTestConfig ? m_testConfigOverride : MeasurementConfig{};
    if (ep.providerMaxStreams > 0 && cfg.maxStreamsOverride == 0) {
        cfg.maxStreamsOverride = ep.providerMaxStreams;
    }
    m_engine.startTest(ep, cfg);
}

void SpeedTestController::startTest()
{
    m_failedServerIds.clear();
    m_abortedByNetworkChange = false;
    m_network.refresh();
    m_network.startMonitoring(500);

    const ServerEndpoint ep = m_registry.activeServer();
    if (ep.id.isEmpty()) {
        m_errorMessage = QStringLiteral("Kullanılabilir test sunucusu bulunamadı.");
        emit stateChanged();
        return;
    }
    beginWithEndpoint(ep);
}

void SpeedTestController::startCustomTest(const QString &baseUrl, const QString &name)
{
    m_failedServerIds.clear();
    m_abortedByNetworkChange = false;
    m_network.startMonitoring(500);

    const QString trimmed = baseUrl.endsWith(QLatin1Char('/')) ? baseUrl.chopped(1) : baseUrl;
    ServerEndpoint ep;
    ep.id = QStringLiteral("custom-direct");
    ep.name = name.isEmpty() ? baseUrl : name;
    ep.location = ep.name;
    ep.provider = QStringLiteral("Custom");
    ep.pingUrl = QUrl(trimmed + QStringLiteral("/empty.php"));
    ep.downloadUrl = QUrl(trimmed + QStringLiteral("/garbage.php?ckSize=64"));
    ep.uploadUrl = QUrl(trimmed + QStringLiteral("/empty.php"));
    beginWithEndpoint(ep);
}

void SpeedTestController::cancelTest()
{
    m_network.stopMonitoring();
    m_engine.cancelTest();
}

void SpeedTestController::probeServers()
{
    m_registry.probeAllServers();
    emit serversChanged();
}

void SpeedTestController::selectServer(const QString &id)
{
    m_registry.selectServerById(id);
}

void SpeedTestController::addCustomServer(const QString &name, const QString &location, const QString &baseUrl)
{
    m_registry.addCustomServer(name, location, baseUrl);
}

void SpeedTestController::recordResultToHistory(const MeasurementResult &res)
{
    if (!m_history.isOpen()) {
        return;
    }
    HistoryRecord rec;
    rec.timestampUtc = res.timestampUtc.isValid() ? res.timestampUtc : QDateTime::currentDateTimeUtc();
    if (res.success) {
        rec.status = QStringLiteral("completed");
    } else if (res.cancelled || m_abortedByNetworkChange) {
        rec.status = QStringLiteral("cancelled");
    } else {
        rec.status = QStringLiteral("error");
    }
    rec.errorMessage = m_abortedByNetworkChange ? m_errorMessage : res.errorMessage;
    rec.downloadMbps = res.downloadMbps;
    rec.downloadMinMbps = res.downloadMinMbps;
    rec.downloadMaxMbps = res.downloadMaxMbps;
    rec.uploadMbps = res.uploadMbps;
    rec.uploadMinMbps = res.uploadMinMbps;
    rec.uploadMaxMbps = res.uploadMaxMbps;
    rec.pingMs = res.pingMs;
    rec.jitterMs = res.jitterMs;
    rec.loadedPingDlMs = res.loadedPingDownloadMs;
    rec.loadedPingUlMs = res.loadedPingUploadMs;
    rec.bytesDownloaded = res.bytesDownloaded;
    rec.bytesUploaded = res.bytesUploaded;
    rec.serverId = res.server.id;
    rec.serverName = res.server.name;
    rec.serverLocation = res.server.location;
    rec.serverProvider = res.server.provider;

    const NetworkSnapshot net = m_network.snapshot();
    rec.interfaceName = net.interfaceName;
    rec.connectionType = net.connectionType;
    rec.ipProtocol = ipProtocolSummary();
    rec.vpnDetected = net.vpnDetected;

    if (m_history.insertRecord(rec) < 0) {
        m_historyError = m_history.lastError();
    }
    refreshHistory(0, m_lastHistoryFilter.serverQuery, m_lastHistoryFilter.limit);
}

void SpeedTestController::refreshHistory(int daysBack, const QString &serverQuery, int limit)
{
    HistoryFilter f;
    if (daysBack > 0) {
        f.fromUtc = QDateTime::currentDateTimeUtc().addDays(-daysBack);
    }
    f.serverQuery = serverQuery;
    f.limit = limit;
    m_lastHistoryFilter = f;

    m_historyRecords.clear();
    m_historyTrendDl.clear();
    m_historyTrendUl.clear();
    m_historyTrendPing.clear();

    const QVector<HistoryRecord> rows = m_history.queryRecords(f);
    for (const HistoryRecord &r : rows) {
        m_historyRecords.append(HistoryStore::recordToVariantMap(r));
    }
    // Chronological order (oldest -> newest) for trend charts using only completed runs
    for (int i = rows.size() - 1; i >= 0; --i) {
        if (rows[i].status == QLatin1String("completed")) {
            m_historyTrendDl.append(rows[i].downloadMbps);
            m_historyTrendUl.append(rows[i].uploadMbps);
            m_historyTrendPing.append(rows[i].pingMs);
        }
    }
    m_historySummary = HistoryStore::summaryToVariantMap(m_history.computeSummary(f));
    m_historyError = m_history.lastError();
    emit historyChanged();
}

bool SpeedTestController::deleteHistoryRecord(qint64 id)
{
    const bool ok = m_history.deleteRecord(id);
    refreshHistory(0, m_lastHistoryFilter.serverQuery, m_lastHistoryFilter.limit);
    return ok;
}

bool SpeedTestController::clearHistory()
{
    const bool ok = m_history.clearAll();
    refreshHistory();
    return ok;
}

bool SpeedTestController::exportHistoryCsv(const QString &fileUrlOrPath)
{
    const QUrl u(fileUrlOrPath);
    const QString path = u.isLocalFile() ? u.toLocalFile() : fileUrlOrPath;
    const bool ok = m_history.exportCsv(path, m_lastHistoryFilter);
    m_historyError = ok ? QString() : m_history.lastError();
    emit historyChanged();
    return ok;
}

bool SpeedTestController::exportHistoryJson(const QString &fileUrlOrPath)
{
    const QUrl u(fileUrlOrPath);
    const QString path = u.isLocalFile() ? u.toLocalFile() : fileUrlOrPath;
    const bool ok = m_history.exportJson(path, m_lastHistoryFilter);
    m_historyError = ok ? QString() : m_history.lastError();
    emit historyChanged();
    return ok;
}

} // namespace zethropol::speedtest
