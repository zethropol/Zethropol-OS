#pragma once

#include "MeasurementTypes.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QVector>

namespace zethropol::speedtest {

/// Asynchronous, UI-independent internet speed measurement engine.
/// Supports adaptive multi-stream HTTP/HTTPS download & upload with no artificial speed cap,
/// HTTP/TCP RTT latency, RFC 3550 jitter, and loaded latency probes.
class MeasurementEngine : public QObject
{
    Q_OBJECT

public:
    explicit MeasurementEngine(QObject *parent = nullptr);
    ~MeasurementEngine() override;

    bool isRunning() const;
    TestPhase phase() const { return m_phase; }
    MeasurementResult lastResult() const { return m_result; }

    void startTest(const ServerEndpoint &endpoint, const MeasurementConfig &config = {});
    void cancelTest();

    static double computeJitterMs(const QVector<double> &rttsMs);
    static double computeTrimmedMean(QVector<double> values);

signals:
    void phaseChanged(zethropol::speedtest::TestPhase phase);
    void liveMetricsUpdated(double currentMbps,
                            double pingMs,
                            double jitterMs,
                            double loadedPingMs,
                            int activeStreams,
                            double progress01,
                            qint64 bytesTransferred);
    void sampleRecorded(bool isUpload, double elapsedSec, double mbps);
    void testFinished(const zethropol::speedtest::MeasurementResult &result);

private:
    void setPhase(TestPhase p);
    void abortAllReplies();
    void failWithError(const QString &msg);

    // Phase 1: Latency
    void runNextLatencyProbe();

    // Phase 2 & 3: Download / Upload
    void startTransferPhase(bool isUpload);
    void spawnTransferStream(bool isUpload);
    void onSampleTick();
    void onLoadedProbeTick();
    void finishTransferPhase(bool isUpload);
    void evaluateAdaptiveScaling(double recentMbps);
    void finalizeAndEmit();

    QNetworkAccessManager m_nam;
    ServerEndpoint m_endpoint;
    MeasurementConfig m_config;
    TestPhase m_phase = TestPhase::Idle;
    MeasurementResult m_result;

    // Shared incompressible upload buffer (zero-copy across parallel streams)
    QByteArray m_uploadPayload;
    QByteArray m_discardBuffer;

    // Latency state
    int m_latencySent = 0;
    QVector<double> m_latencyRtts;
    QElapsedTimer m_probeTimer;
    QPointer<QNetworkReply> m_latencyReply;

    // Transfer phase state
    bool m_inUploadPhase = false;
    int m_targetStreams = 4;
    qint64 m_phaseBytes = 0;
    qint64 m_lastTickBytes = 0;
    qint64 m_lastTickElapsedMs = 0;
    double m_lastScaleEvalMbps = 0.0;
    qint64 m_lastScaleEvalMs = 0;
    QElapsedTimer m_phaseTimer;
    QTimer m_sampleTimer;
    QTimer m_loadedProbeTimer;
    QTimer m_phaseEndTimer;

    QSet<QNetworkReply *> m_activeStreams;
    QPointer<QNetworkReply> m_loadedProbeReply;
    QElapsedTimer m_loadedProbeTimerClock;

    QVector<double> m_dlThroughputSamples;
    QVector<double> m_ulThroughputSamples;
    QVector<double> m_dlLoadedRtts;
    QVector<double> m_ulLoadedRtts;
};

} // namespace zethropol::speedtest
