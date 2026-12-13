#pragma once

#include <QDateTime>
#include <QString>
#include <QUrl>
#include <QVector>

namespace zethropol::speedtest {

enum class TestPhase {
    Idle = 0,
    Latency,
    Download,
    Upload,
    Computing,
    Completed,
    Cancelled,
    Error
};

struct ServerEndpoint {
    QString id;
    QString name;
    QString location;
    QString provider;          // e.g. "LibreSpeed", "Zethropol", "Custom"
    QUrl pingUrl;
    QUrl downloadUrl;
    QUrl uploadUrl;
    bool supportsDownload = true;
    bool supportsUpload = true;
    bool supportsUdpLoss = false;
    int capacityTierMbps = 0;  // 0 = unknown; >0 = advertised capacity hint (e.g. 1000, 10000)
    int providerMaxStreams = 0; // 0 = no provider-imposed limit
    bool reachable = false;
    double latencyMs = -1.0;
};

struct NetworkSnapshot {
    bool online = false;
    QString interfaceName;
    QString connectionType; // "Ethernet", "Wi-Fi", "VPN", "Bilinmiyor"
    bool vpnDetected = false;
    QString vpnInterface;
    bool hasIpv4 = false;
    bool hasIpv6 = false;
    QString ipv4Address;
    QString ipv6Address;
    int activeInterfaceCount = 0;

    bool operator==(const NetworkSnapshot &o) const
    {
        return online == o.online
            && interfaceName == o.interfaceName
            && connectionType == o.connectionType
            && vpnDetected == o.vpnDetected
            && ipv4Address == o.ipv4Address
            && ipv6Address == o.ipv6Address;
    }
    bool operator!=(const NetworkSnapshot &o) const { return !(*this == o); }
};

struct MeasurementConfig {
    int latencySamples = 12;
    int downloadDurationMs = 8000;
    int uploadDurationMs = 8000;
    int warmupMs = 1200;
    int sampleIntervalMs = 150;
    int loadedProbeIntervalMs = 350;
    int requestTimeoutMs = 10000;
    int initialStreams = 4;
    /// 0 = uncapped adaptive scaling (scales dynamically based on throughput gain & RTT)
    int maxStreamsOverride = 0;
    int uploadChunkBytes = 2 * 1024 * 1024; // 2 MiB per POST chunk
};

struct SpeedSample {
    qint64 elapsedMs = 0;
    double mbps = 0.0;
    int activeStreams = 0;
};

struct MeasurementResult {
    bool success = false;
    bool cancelled = false;
    QString errorMessage;
    QDateTime timestampUtc;
    ServerEndpoint server;

    double pingMs = 0.0;
    double pingMinMs = 0.0;
    double jitterMs = 0.0;
    bool packetLossSupported = false;
    double packetLossPct = -1.0;

    double downloadMbps = 0.0;
    double downloadMinMbps = 0.0;
    double downloadMaxMbps = 0.0;
    double loadedPingDownloadMs = 0.0;
    qint64 bytesDownloaded = 0;

    double uploadMbps = 0.0;
    double uploadMinMbps = 0.0;
    double uploadMaxMbps = 0.0;
    double loadedPingUploadMs = 0.0;
    qint64 bytesUploaded = 0;

    int peakDownloadStreams = 0;
    int peakUploadStreams = 0;
};

} // namespace zethropol::speedtest
