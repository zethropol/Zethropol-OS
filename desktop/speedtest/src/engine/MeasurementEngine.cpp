#include "MeasurementEngine.h"

#include <QBuffer>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>

namespace zethropol::speedtest {

namespace {

constexpr int kDiscardChunkSize = 64 * 1024; // 64 KiB fixed scratch buffer

QNetworkRequest makeRequest(const QUrl &url, int timeoutMs)
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("ZethropolSpeedtest/0.1 (https://github.com/zethropol/Zethropol-OS)"));
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(timeoutMs);
    return req;
}

double medianOf(QVector<double> v)
{
    if (v.isEmpty()) {
        return 0.0;
    }
    std::sort(v.begin(), v.end());
    const int n = v.size();
    return (n % 2 == 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

} // namespace

MeasurementEngine::MeasurementEngine(QObject *parent)
    : QObject(parent)
    , m_discardBuffer(kDiscardChunkSize, Qt::Uninitialized)
{
    m_sampleTimer.setSingleShot(false);
    connect(&m_sampleTimer, &QTimer::timeout, this, &MeasurementEngine::onSampleTick);

    m_loadedProbeTimer.setSingleShot(false);
    connect(&m_loadedProbeTimer, &QTimer::timeout, this, &MeasurementEngine::onLoadedProbeTick);

    m_phaseEndTimer.setSingleShot(true);
    connect(&m_phaseEndTimer, &QTimer::timeout, this, [this]() {
        if (m_phase == TestPhase::Download) {
            finishTransferPhase(false);
        } else if (m_phase == TestPhase::Upload) {
            finishTransferPhase(true);
        }
    });
}

MeasurementEngine::~MeasurementEngine()
{
    abortAllReplies();
}

bool MeasurementEngine::isRunning() const
{
    return m_phase == TestPhase::Latency
        || m_phase == TestPhase::Download
        || m_phase == TestPhase::Upload
        || m_phase == TestPhase::Computing;
}

double MeasurementEngine::computeJitterMs(const QVector<double> &rttsMs)
{
    if (rttsMs.size() < 2) {
        return 0.0;
    }
    double sumDiff = 0.0;
    for (int i = 1; i < rttsMs.size(); ++i) {
        sumDiff += std::abs(rttsMs[i] - rttsMs[i - 1]);
    }
    return sumDiff / static_cast<double>(rttsMs.size() - 1);
}

double MeasurementEngine::computeTrimmedMean(QVector<double> values)
{
    if (values.isEmpty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const int n = values.size();
    const int trim = (n >= 6) ? (n / 10) : 0;
    double sum = 0.0;
    int count = 0;
    for (int i = trim; i < n - trim; ++i) {
        sum += values[i];
        ++count;
    }
    return count > 0 ? (sum / static_cast<double>(count)) : 0.0;
}

void MeasurementEngine::startTest(const ServerEndpoint &endpoint, const MeasurementConfig &config)
{
    abortAllReplies();

    m_endpoint = endpoint;
    m_config = config;
    m_result = MeasurementResult{};
    m_result.timestampUtc = QDateTime::currentDateTimeUtc();
    m_result.server = endpoint;
    m_result.packetLossSupported = endpoint.supportsUdpLoss;
    m_result.packetLossPct = -1.0;

    if (!endpoint.pingUrl.isValid() || !endpoint.downloadUrl.isValid() || !endpoint.uploadUrl.isValid()) {
        failWithError(QStringLiteral("Geçersiz test sunucusu uç noktası."));
        return;
    }

    // Pre-generate incompressible upload payload once (reused zero-copy across streams)
    const int chunkBytes = std::max(64 * 1024, m_config.uploadChunkBytes);
    if (m_uploadPayload.size() != chunkBytes) {
        m_uploadPayload.resize(chunkBytes);
        auto *dst = reinterpret_cast<quint32 *>(m_uploadPayload.data());
        const int words = chunkBytes / static_cast<int>(sizeof(quint32));
        QRandomGenerator *rng = QRandomGenerator::global();
        for (int i = 0; i < words; ++i) {
            dst[i] = rng->generate();
        }
    }

    m_latencySent = 0;
    m_latencyRtts.clear();
    m_dlThroughputSamples.clear();
    m_ulThroughputSamples.clear();
    m_dlLoadedRtts.clear();
    m_ulLoadedRtts.clear();

    setPhase(TestPhase::Latency);
    runNextLatencyProbe();
}

void MeasurementEngine::cancelTest()
{
    if (!isRunning()) {
        return;
    }
    abortAllReplies();
    m_result.success = false;
    m_result.cancelled = true;
    m_result.errorMessage = QStringLiteral("Test kullanıcı tarafından iptal edildi.");
    setPhase(TestPhase::Cancelled);
    emit testFinished(m_result);
}

void MeasurementEngine::setPhase(TestPhase p)
{
    if (m_phase != p) {
        m_phase = p;
        emit phaseChanged(p);
    }
}

void MeasurementEngine::abortAllReplies()
{
    m_sampleTimer.stop();
    m_loadedProbeTimer.stop();
    m_phaseEndTimer.stop();

    if (m_latencyReply) {
        QNetworkReply *r = m_latencyReply;
        m_latencyReply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
    if (m_loadedProbeReply) {
        QNetworkReply *r = m_loadedProbeReply;
        m_loadedProbeReply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
    const QList<QNetworkReply *> streams = m_activeStreams.values();
    m_activeStreams.clear();
    for (QNetworkReply *r : streams) {
        if (r) {
            r->disconnect(this);
            r->abort();
            r->deleteLater();
        }
    }
}

void MeasurementEngine::failWithError(const QString &msg)
{
    abortAllReplies();
    m_result.success = false;
    m_result.cancelled = false;
    m_result.errorMessage = msg;
    setPhase(TestPhase::Error);
    emit testFinished(m_result);
}

void MeasurementEngine::runNextLatencyProbe()
{
    if (m_phase != TestPhase::Latency) {
        return;
    }
    if (m_latencySent >= std::max(3, m_config.latencySamples)) {
        if (m_latencyRtts.isEmpty()) {
            failWithError(QStringLiteral("Sunucuya gecikme ölçümü yapılamadı."));
            return;
        }
        m_result.pingMs = medianOf(m_latencyRtts);
        m_result.pingMinMs = *std::min_element(m_latencyRtts.begin(), m_latencyRtts.end());
        m_result.jitterMs = computeJitterMs(m_latencyRtts);
        startTransferPhase(false);
        return;
    }

    ++m_latencySent;
    QUrl url = m_endpoint.pingUrl;
    QUrlQuery q(url);
    q.addQueryItem(QStringLiteral("r"), QString::number(QRandomGenerator::global()->generate()));
    url.setQuery(q);

    m_probeTimer.restart();
    m_latencyReply = m_nam.get(makeRequest(url, m_config.requestTimeoutMs));
    connect(m_latencyReply, &QNetworkReply::finished, this, [this]() {
        if (!m_latencyReply) {
            return;
        }
        QNetworkReply *reply = m_latencyReply;
        m_latencyReply = nullptr;
        const double rttMs = static_cast<double>(m_probeTimer.nsecsElapsed()) / 1e6;
        const auto err = reply->error();
        reply->deleteLater();

        if (m_phase != TestPhase::Latency) {
            return;
        }
        if (err == QNetworkReply::NoError) {
            m_latencyRtts.append(rttMs);
            const double prog = static_cast<double>(m_latencySent) / std::max(3, m_config.latencySamples);
            emit liveMetricsUpdated(0.0, medianOf(m_latencyRtts), computeJitterMs(m_latencyRtts), 0.0, 1, prog, 0);
        } else if (m_latencyRtts.isEmpty() && m_latencySent >= 3) {
            failWithError(QStringLiteral("Sunucu yanıt vermiyor (%1).").arg(static_cast<int>(err)));
            return;
        }
        runNextLatencyProbe();
    });
}

void MeasurementEngine::startTransferPhase(bool isUpload)
{
    abortAllReplies();
    m_inUploadPhase = isUpload;
    m_targetStreams = std::max(1, m_config.initialStreams);
    m_phaseBytes = 0;
    m_lastTickBytes = 0;
    m_lastTickElapsedMs = 0;
    m_lastScaleEvalMbps = 0.0;
    m_lastScaleEvalMs = 0;

    setPhase(isUpload ? TestPhase::Upload : TestPhase::Download);
    m_phaseTimer.restart();

    for (int i = 0; i < m_targetStreams; ++i) {
        spawnTransferStream(isUpload);
    }

    const int durationMs = isUpload ? m_config.uploadDurationMs : m_config.downloadDurationMs;
    m_sampleTimer.start(std::max(50, m_config.sampleIntervalMs));
    m_loadedProbeTimer.start(std::max(150, m_config.loadedProbeIntervalMs));
    m_phaseEndTimer.start(std::max(500, durationMs));
}

void MeasurementEngine::spawnTransferStream(bool isUpload)
{
    if ((isUpload && m_phase != TestPhase::Upload) || (!isUpload && m_phase != TestPhase::Download)) {
        return;
    }

    QUrl url = isUpload ? m_endpoint.uploadUrl : m_endpoint.downloadUrl;
    QUrlQuery q(url);
    q.addQueryItem(QStringLiteral("r"), QString::number(QRandomGenerator::global()->generate()));
    url.setQuery(q);

    QNetworkReply *reply = nullptr;
    if (!isUpload) {
        reply = m_nam.get(makeRequest(url, m_config.requestTimeoutMs));
        connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
            // Read into fixed scratch buffer and discard immediately (zero heap accumulation)
            while (reply->bytesAvailable() > 0) {
                const qint64 n = reply->read(m_discardBuffer.data(), m_discardBuffer.size());
                if (n <= 0) {
                    break;
                }
                m_phaseBytes += n;
            }
        });
    } else {
        auto *buf = new QBuffer();
        buf->setData(m_uploadPayload); // Implicitly shared QByteArray (zero-copy)
        buf->open(QIODevice::ReadOnly);

        QNetworkRequest req = makeRequest(url, m_config.requestTimeoutMs);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
        req.setHeader(QNetworkRequest::ContentLengthHeader, m_uploadPayload.size());
        reply = m_nam.post(req, buf);
        buf->setParent(reply);

        auto *lastReported = new qint64(0);
        connect(reply, &QNetworkReply::uploadProgress, this, [this, lastReported](qint64 sent, qint64) {
            if (sent > *lastReported) {
                m_phaseBytes += (sent - *lastReported);
                *lastReported = sent;
            }
        });
        connect(reply, &QObject::destroyed, this, [lastReported]() { delete lastReported; });
    }

    m_activeStreams.insert(reply);
    if (isUpload) {
        m_result.peakUploadStreams = std::max(m_result.peakUploadStreams, static_cast<int>(m_activeStreams.size()));
    } else {
        m_result.peakDownloadStreams = std::max(m_result.peakDownloadStreams, static_cast<int>(m_activeStreams.size()));
    }

    connect(reply, &QNetworkReply::finished, this, [this, reply, isUpload]() {
        m_activeStreams.remove(reply);
        const auto err = reply->error();
        reply->deleteLater();

        const bool stillInPhase = (isUpload && m_phase == TestPhase::Upload)
                               || (!isUpload && m_phase == TestPhase::Download);
        if (!stillInPhase) {
            return;
        }
        if (err != QNetworkReply::NoError && m_phaseBytes == 0 && m_activeStreams.isEmpty()) {
            failWithError(QStringLiteral("Aktarım sırasında bağlantı hatası (%1).").arg(static_cast<int>(err)));
            return;
        }
        // Keep streaming continuously until the time-based phase ends
        while (m_activeStreams.size() < m_targetStreams) {
            spawnTransferStream(isUpload);
        }
    });
}

void MeasurementEngine::evaluateAdaptiveScaling(double recentMbps)
{
    const qint64 elapsedMs = m_phaseTimer.elapsed();
    if (elapsedMs - m_lastScaleEvalMs < 900) {
        return;
    }

    // Scale up dynamically if throughput is growing significantly or high bandwidth is detected
    // No hardcoded 32-stream ceiling when maxStreamsOverride == 0
    const bool allowedToGrow = (m_config.maxStreamsOverride <= 0) || (m_targetStreams < m_config.maxStreamsOverride);
    if (allowedToGrow && recentMbps > 10.0) {
        const bool firstEval = (m_lastScaleEvalMs == 0);
        const bool meaningfulGain = (m_lastScaleEvalMbps > 0.0 && recentMbps >= m_lastScaleEvalMbps * 1.12);
        if (firstEval || meaningfulGain) {
            int nextStreams = m_targetStreams * 2;
            if (m_config.maxStreamsOverride > 0) {
                nextStreams = std::min(nextStreams, m_config.maxStreamsOverride);
            }
            m_targetStreams = nextStreams;
            while (m_activeStreams.size() < m_targetStreams) {
                spawnTransferStream(m_inUploadPhase);
            }
        }
    }

    m_lastScaleEvalMbps = recentMbps;
    m_lastScaleEvalMs = elapsedMs;
}

void MeasurementEngine::onSampleTick()
{
    const qint64 elapsedMs = m_phaseTimer.elapsed();
    const qint64 deltaMs = elapsedMs - m_lastTickElapsedMs;
    if (deltaMs <= 0) {
        return;
    }

    const qint64 deltaBytes = m_phaseBytes - m_lastTickBytes;
    const double instantMbps = (static_cast<double>(deltaBytes) * 8.0) / (static_cast<double>(deltaMs) * 1000.0);

    m_lastTickBytes = m_phaseBytes;
    m_lastTickElapsedMs = elapsedMs;

    if (elapsedMs >= m_config.warmupMs) {
        if (m_inUploadPhase) {
            m_ulThroughputSamples.append(instantMbps);
        } else {
            m_dlThroughputSamples.append(instantMbps);
        }
    }

    evaluateAdaptiveScaling(instantMbps);

    const int totalDur = m_inUploadPhase ? m_config.uploadDurationMs : m_config.downloadDurationMs;
    const double prog = std::min(1.0, static_cast<double>(elapsedMs) / std::max(1, totalDur));
    const double loadedPing = m_inUploadPhase ? medianOf(m_ulLoadedRtts) : medianOf(m_dlLoadedRtts);

    emit sampleRecorded(m_inUploadPhase, static_cast<double>(elapsedMs) / 1000.0, instantMbps);
    emit liveMetricsUpdated(instantMbps,
                            m_result.pingMs,
                            m_result.jitterMs,
                            loadedPing,
                            static_cast<int>(m_activeStreams.size()),
                            prog,
                            m_phaseBytes);
}

void MeasurementEngine::onLoadedProbeTick()
{
    if (m_loadedProbeReply || (m_phase != TestPhase::Download && m_phase != TestPhase::Upload)) {
        return;
    }

    QUrl url = m_endpoint.pingUrl;
    QUrlQuery q(url);
    q.addQueryItem(QStringLiteral("lp"), QString::number(QRandomGenerator::global()->generate()));
    url.setQuery(q);

    const bool forUpload = (m_phase == TestPhase::Upload);
    m_loadedProbeTimerClock.restart();
    m_loadedProbeReply = m_nam.get(makeRequest(url, m_config.requestTimeoutMs));
    connect(m_loadedProbeReply, &QNetworkReply::finished, this, [this, forUpload]() {
        if (!m_loadedProbeReply) {
            return;
        }
        QNetworkReply *reply = m_loadedProbeReply;
        m_loadedProbeReply = nullptr;
        const double rttMs = static_cast<double>(m_loadedProbeTimerClock.nsecsElapsed()) / 1e6;
        const auto err = reply->error();
        reply->deleteLater();

        if (err == QNetworkReply::NoError) {
            if (forUpload) {
                m_ulLoadedRtts.append(rttMs);
            } else {
                m_dlLoadedRtts.append(rttMs);
            }
        }
    });
}

void MeasurementEngine::finishTransferPhase(bool isUpload)
{
    const qint64 totalBytes = m_phaseBytes;
    const qint64 elapsedMs = std::max<qint64>(1, m_phaseTimer.elapsed());
    abortAllReplies();

    if (!isUpload) {
        m_result.bytesDownloaded = totalBytes;
        m_result.loadedPingDownloadMs = medianOf(m_dlLoadedRtts);
        if (!m_dlThroughputSamples.isEmpty()) {
            m_result.downloadMbps = computeTrimmedMean(m_dlThroughputSamples);
            m_result.downloadMinMbps = *std::min_element(m_dlThroughputSamples.begin(), m_dlThroughputSamples.end());
            m_result.downloadMaxMbps = *std::max_element(m_dlThroughputSamples.begin(), m_dlThroughputSamples.end());
        } else {
            const double avg = (static_cast<double>(totalBytes) * 8.0) / (static_cast<double>(elapsedMs) * 1000.0);
            m_result.downloadMbps = avg;
            m_result.downloadMinMbps = avg;
            m_result.downloadMaxMbps = avg;
        }
        startTransferPhase(true);
    } else {
        m_result.bytesUploaded = totalBytes;
        m_result.loadedPingUploadMs = medianOf(m_ulLoadedRtts);
        if (!m_ulThroughputSamples.isEmpty()) {
            m_result.uploadMbps = computeTrimmedMean(m_ulThroughputSamples);
            m_result.uploadMinMbps = *std::min_element(m_ulThroughputSamples.begin(), m_ulThroughputSamples.end());
            m_result.uploadMaxMbps = *std::max_element(m_ulThroughputSamples.begin(), m_ulThroughputSamples.end());
        } else {
            const double avg = (static_cast<double>(totalBytes) * 8.0) / (static_cast<double>(elapsedMs) * 1000.0);
            m_result.uploadMbps = avg;
            m_result.uploadMinMbps = avg;
            m_result.uploadMaxMbps = avg;
        }
        finalizeAndEmit();
    }
}

void MeasurementEngine::finalizeAndEmit()
{
    setPhase(TestPhase::Computing);
    m_result.success = true;
    m_result.cancelled = false;
    setPhase(TestPhase::Completed);
    emit testFinished(m_result);
}

} // namespace zethropol::speedtest
