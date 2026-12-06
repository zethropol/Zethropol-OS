#pragma once

#include "IZepicaBackend.h"

#include <QJsonObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

class QObject;

namespace zethropol::zepica {

enum class RemoteCapacityState {
    Verified = 0,
    Unverified = 1
};

/**
 * Engine-owned, thread-safe per-endpoint quarantine state (no global singleton).
 * Tracks normalized endpoint keys with a monotonic epoch so post-switch aborts/timeouts
 * from an older HttpWorkerBackend instance are never lost when returning to the same endpoint,
 * while stale refreshes from older epochs can never clear a newer quarantine.
 */
class HttpEndpointQuarantineState {
public:
    uint64_t markUnverified(const QString &normalizedEndpointKey);
    bool markVerifiedIfEpochMatches(const QString &normalizedEndpointKey, uint64_t expectedEpoch);
    bool isUnverified(const QString &normalizedEndpointKey) const;
    uint64_t endpointEpoch(const QString &normalizedEndpointKey) const;

private:
    struct Entry {
        bool unverified = false;
        uint64_t epoch = 1;
    };

    mutable std::mutex m_mutex;
    std::map<QString, Entry> m_entries;
};

struct HttpWorkerCapabilitiesSnapshot {
    bool probed = false;
    bool handshakeAvailable = false;
    bool valid = false;
    bool strictValid = false;
    bool hardwareKnown = false;
    int httpStatus = 0;
    QString errorDetail;
    QStringList schemaErrors;

    QString endpointUrl;
    QString capabilitiesUrl;
    std::chrono::steady_clock::time_point fetchedAt{};

    QString workerId;
    QString workerVersion;
    QString health;
    QStringList supportedBackends;
    QStringList supportedFormats;
    QStringList supportedTaskTypes;
    QStringList modelIds;

    int cpuCores = -1;
    qint64 totalRamMb = -1;
    qint64 availableRamMb = -1;
    QVector<BackendDeviceDescriptor> gpus;

    int activeTasks = -1;
    int maxConcurrentTasks = -1;
    bool workerDeclaredCancel = false; // Remote worker's declaration (NOT sufficient for adapter supportsCancel)
    bool supportsProgress = false;
    bool supportsOffload = false;
};

/**
 * Real HTTP worker backend adapter implementing IZepicaBackend.
 *
 * Contract (2.2-C-2-B-1-R1):
 * - Preserves existing ZEPICA HTTP worker JSON request and PNG / JSON-base64 response protocol.
 * - Remote cancellation is NOT claimed (`supportsCancel` is always `false`) until a real remote
 *   jobId + cancel endpoint + terminal-state verification protocol exists.
 * - After client timeout or abort, remote worker capacity is marked `RemoteCapacityState::Unverified`
 *   and new submissions to the same worker are blocked until capacity is re-verified.
 * - `probe()`, `discoverDevices()`, `capabilities()`, and `validateModelCompatibility()` NEVER
 *   run synchronous network I/O or nested QEventLoop on the caller/GUI thread; they only read
 *   the cached snapshot populated asynchronously via `refreshCapabilitiesAsync()`.
 * - Single-flight deduplication ensures concurrent capability callers trigger only ONE HTTP GET.
 */
class HttpWorkerBackend : public IZepicaBackend {
public:
    static constexpr int kDefaultCapabilitiesTtlMs = 30000;

    explicit HttpWorkerBackend(const QString &endpointUrl,
                               int timeoutMs = 10000,
                               bool strictMode = false,
                               const QString &capabilitiesUrlOverride = QString(),
                               int capabilitiesTtlMs = kDefaultCapabilitiesTtlMs,
                               std::shared_ptr<HttpEndpointQuarantineState> quarantineState = nullptr);
    ~HttpWorkerBackend() override;

    QString endpointUrl() const;
    QString capabilitiesUrl() const;
    int timeoutMs() const;
    bool strictMode() const;

    int capabilitiesTtlMs() const;
    void setCapabilitiesTtlMs(int ttlMs);
    bool isCapabilitiesExpired() const;

    RemoteCapacityState remoteCapacityState() const;
    uint64_t capacityEpoch() const;
    void markRemoteCapacityUnverified();
    void confirmRemoteCapacityVerified();

    // Asynchronous, single-flight GET /v1/capabilities on a dedicated worker thread (never blocks GUI).
    // If a refresh is already in-flight, `callback` is queued onto the same request.
    // If `receiver` is provided, `callback` is dispatched to `receiver`'s thread via Qt::QueuedConnection.
    void refreshCapabilitiesAsync(std::function<void(const HttpWorkerCapabilitiesSnapshot &)> callback = nullptr,
                                  QObject *receiver = nullptr,
                                  int timeoutMsOverride = -1);

    HttpWorkerCapabilitiesSnapshot cachedCapabilities() const;

    // IZepicaBackend interface (strictly non-blocking snapshot reads; no nested QEventLoop)
    QString backendId() const override;
    QString displayName() const override;
    BackendProbeResult probe() const override;
    QVector<BackendDeviceDescriptor> discoverDevices() const override;
    BackendCapabilities capabilities() const override;

    bool validateModelCompatibility(const ModelCatalogEntry &model,
                                    const GenerationRequest &request,
                                    const BackendDeviceDescriptor &device,
                                    QString *reasonOut = nullptr) const override;

    ResourceEstimateBreakdown estimatedResourceUsage(const ModelCatalogEntry &model,
                                                     const GenerationRequest &request,
                                                     const BackendDeviceDescriptor &device) const override;

    BackendExecutionResult executePlan(const GenerationExecutionPlan &plan,
                                       const GenerationRequest &request,
                                       const std::atomic_bool &cancelRequested,
                                       const std::function<void(int)> &onProgress) override;

    static QString deriveCapabilitiesUrl(const QString &endpointUrl);
    static QString normalizeEndpointKey(const QString &endpointUrl);
    static HttpWorkerCapabilitiesSnapshot parseCapabilitiesJson(const QByteArray &rawJson,
                                                                int httpStatus,
                                                                const QString &endpointUrl = QString(),
                                                                const QString &capabilitiesUrl = QString());

private:
    struct Waiter {
        QPointer<QObject> receiver;
        bool hasReceiver = false;
        std::function<void(const HttpWorkerCapabilitiesSnapshot &)> callback;
    };

    struct SharedState {
        std::mutex mutex;
        HttpWorkerCapabilitiesSnapshot cachedCaps;
        RemoteCapacityState remoteCapacity = RemoteCapacityState::Verified;
        uint64_t capacityEpoch = 1;
        std::map<uint64_t, std::vector<Waiter>> inFlightByEpoch;
        int ttlMs = kDefaultCapabilitiesTtlMs;
    };

    QString m_endpointUrl;
    QString m_normalizedEndpointKey;
    QString m_capabilitiesUrl;
    int m_timeoutMs = 10000;
    bool m_strictMode = false;
    std::shared_ptr<SharedState> m_state;
    std::shared_ptr<HttpEndpointQuarantineState> m_quarantineState;
};

} // namespace zethropol::zepica
