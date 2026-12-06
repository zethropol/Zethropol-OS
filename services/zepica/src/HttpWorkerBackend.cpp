#include "HttpWorkerBackend.h"
#include "ZepicaResourcePlanner.h"

#include <QCryptographicHash>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace zethropol::zepica {

namespace {

bool isValidHttpUrl(const QUrl &url)
{
    return url.isValid() && (url.scheme() == QStringLiteral("http") || url.scheme() == QStringLiteral("https"));
}

QString readRequiredString(const QJsonObject &obj,
                           const QString &primaryKey,
                           const QString &altKey,
                           const QString &fieldLabel,
                           QStringList &schemaErrors)
{
    const bool hasPrimary = obj.contains(primaryKey);
    const bool hasAlt = !altKey.isEmpty() && obj.contains(altKey);
    if (!hasPrimary && !hasAlt) {
        schemaErrors.push_back(QStringLiteral("Eksik zorunlu alan: %1").arg(fieldLabel));
        return {};
    }
    const QJsonValue v = hasPrimary ? obj.value(primaryKey) : obj.value(altKey);
    if (!v.isString()) {
        schemaErrors.push_back(QStringLiteral("Yanlış tipte alan (%1 string olmalı).").arg(fieldLabel));
        return {};
    }
    const QString s = v.toString().trimmed();
    if (s.isEmpty()) {
        schemaErrors.push_back(QStringLiteral("Boş zorunlu alan: %1").arg(fieldLabel));
        return {};
    }
    return s;
}

QStringList readRequiredStringList(const QJsonObject &obj,
                                   const QString &primaryKey,
                                   const QString &altKey,
                                   const QString &fieldLabel,
                                   QStringList &schemaErrors)
{
    const bool hasPrimary = obj.contains(primaryKey);
    const bool hasAlt = !altKey.isEmpty() && obj.contains(altKey);
    if (!hasPrimary && !hasAlt) {
        schemaErrors.push_back(QStringLiteral("Eksik zorunlu liste alanı: %1").arg(fieldLabel));
        return {};
    }
    const QJsonValue v = hasPrimary ? obj.value(primaryKey) : obj.value(altKey);
    if (!v.isArray()) {
        schemaErrors.push_back(QStringLiteral("Yanlış tipte alan (%1 dizi olmalı).").arg(fieldLabel));
        return {};
    }
    QStringList out;
    const QJsonArray arr = v.toArray();
    for (const QJsonValue &item : arr) {
        if (!item.isString()) {
            schemaErrors.push_back(QStringLiteral("Yanlış tipte liste öğesi (%1 yalnızca string içermeli).").arg(fieldLabel));
            return {};
        }
        const QString s = item.toString().trimmed();
        if (!s.isEmpty()) {
            out.push_back(s);
        }
    }
    if (out.isEmpty()) {
        schemaErrors.push_back(QStringLiteral("Boş zorunlu liste alanı: %1").arg(fieldLabel));
    }
    return out;
}

qint64 readOptionalNonNegativeInt64(const QJsonObject &obj,
                                    const QString &key,
                                    QStringList &schemaErrors,
                                    qint64 fallback = -1)
{
    if (!obj.contains(key)) {
        return fallback;
    }
    const QJsonValue v = obj.value(key);
    if (!v.isDouble()) {
        schemaErrors.push_back(QStringLiteral("Yanlış tipte sayısal alan: %1").arg(key));
        return fallback;
    }
    const qint64 val = static_cast<qint64>(v.toDouble());
    if (val < 0) {
        schemaErrors.push_back(QStringLiteral("Negatif olamaz: %1").arg(key));
        return fallback;
    }
    return val;
}

int readOptionalNonNegativeInt(const QJsonObject &obj,
                               const QString &key,
                               QStringList &schemaErrors,
                               int fallback = -1)
{
    if (!obj.contains(key)) {
        return fallback;
    }
    const QJsonValue v = obj.value(key);
    if (!v.isDouble()) {
        schemaErrors.push_back(QStringLiteral("Yanlış tipte tamsayı alanı: %1").arg(key));
        return fallback;
    }
    const int val = v.toInt(-1);
    if (val < 0) {
        schemaErrors.push_back(QStringLiteral("Negatif olamaz: %1").arg(key));
        return fallback;
    }
    return val;
}

bool readOptionalBool(const QJsonObject &obj,
                      const QString &key,
                      QStringList &schemaErrors,
                      bool fallback = false)
{
    if (!obj.contains(key)) {
        return fallback;
    }
    const QJsonValue v = obj.value(key);
    if (!v.isBool()) {
        schemaErrors.push_back(QStringLiteral("Yanlış tipte mantıksal alan: %1").arg(key));
        return fallback;
    }
    return v.toBool(fallback);
}

QStringList extractModelFormats(const ModelCatalogEntry &model)
{
    QStringList formats;
    auto collectExt = [&](const QString &path) {
        const QString ext = QFileInfo(path).suffix().trimmed().toLower();
        if (!ext.isEmpty() && !formats.contains(ext)) {
            formats.push_back(ext);
        }
    };
    for (const QString &f : model.expectedFiles) {
        collectExt(f);
    }
    for (const ModelComponentRecord &c : model.components) {
        collectExt(c.relativePath);
    }
    return formats;
}

} // namespace

// --- HttpEndpointQuarantineState ---

uint64_t HttpEndpointQuarantineState::markUnverified(const QString &normalizedEndpointKey)
{
    if (normalizedEndpointKey.isEmpty()) {
        return 0;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    Entry &e = m_entries[normalizedEndpointKey];
    e.epoch += 1;
    e.unverified = true;
    return e.epoch;
}

bool HttpEndpointQuarantineState::markVerifiedIfEpochMatches(const QString &normalizedEndpointKey,
                                                             uint64_t expectedEpoch)
{
    if (normalizedEndpointKey.isEmpty()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_entries.find(normalizedEndpointKey);
    if (it == m_entries.end()) {
        return true;
    }
    if (it->second.epoch != expectedEpoch) {
        return false;
    }
    it->second.unverified = false;
    return true;
}

bool HttpEndpointQuarantineState::isUnverified(const QString &normalizedEndpointKey) const
{
    if (normalizedEndpointKey.isEmpty()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto it = m_entries.find(normalizedEndpointKey);
    return (it != m_entries.end()) && it->second.unverified;
}

uint64_t HttpEndpointQuarantineState::endpointEpoch(const QString &normalizedEndpointKey) const
{
    if (normalizedEndpointKey.isEmpty()) {
        return 1;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto it = m_entries.find(normalizedEndpointKey);
    return (it != m_entries.end()) ? it->second.epoch : 1;
}

// --- HttpWorkerBackend ---

HttpWorkerBackend::HttpWorkerBackend(const QString &endpointUrl,
                                     int timeoutMs,
                                     bool strictMode,
                                     const QString &capabilitiesUrlOverride,
                                     int capabilitiesTtlMs,
                                     std::shared_ptr<HttpEndpointQuarantineState> quarantineState)
    : m_endpointUrl(endpointUrl.trimmed())
    , m_normalizedEndpointKey(normalizeEndpointKey(endpointUrl.trimmed()))
    , m_capabilitiesUrl(capabilitiesUrlOverride.trimmed().isEmpty()
                            ? deriveCapabilitiesUrl(endpointUrl.trimmed())
                            : capabilitiesUrlOverride.trimmed())
    , m_timeoutMs(std::clamp(timeoutMs, 200, 600000))
    , m_strictMode(strictMode)
    , m_state(std::make_shared<SharedState>())
    , m_quarantineState(std::move(quarantineState))
{
    m_state->ttlMs = std::max(0, capabilitiesTtlMs);
    m_state->cachedCaps.endpointUrl = m_endpointUrl;
    m_state->cachedCaps.capabilitiesUrl = m_capabilitiesUrl;
    if (m_quarantineState && !m_normalizedEndpointKey.isEmpty()
        && m_quarantineState->isUnverified(m_normalizedEndpointKey)) {
        m_state->remoteCapacity = RemoteCapacityState::Unverified;
    }
}

HttpWorkerBackend::~HttpWorkerBackend() = default;

QString HttpWorkerBackend::endpointUrl() const
{
    return m_endpointUrl;
}

QString HttpWorkerBackend::capabilitiesUrl() const
{
    return m_capabilitiesUrl;
}

int HttpWorkerBackend::timeoutMs() const
{
    return m_timeoutMs;
}

bool HttpWorkerBackend::strictMode() const
{
    return m_strictMode;
}

int HttpWorkerBackend::capabilitiesTtlMs() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->ttlMs;
}

void HttpWorkerBackend::setCapabilitiesTtlMs(int ttlMs)
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->ttlMs = std::max(0, ttlMs);
}

bool HttpWorkerBackend::isCapabilitiesExpired() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    if (!m_state->cachedCaps.probed || m_state->ttlMs <= 0) {
        return false;
    }
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - m_state->cachedCaps.fetchedAt).count();
    return elapsedMs >= m_state->ttlMs;
}

RemoteCapacityState HttpWorkerBackend::remoteCapacityState() const
{
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        if (m_state->remoteCapacity == RemoteCapacityState::Unverified) {
            return RemoteCapacityState::Unverified;
        }
    }
    if (m_quarantineState && !m_normalizedEndpointKey.isEmpty()
        && m_quarantineState->isUnverified(m_normalizedEndpointKey)) {
        return RemoteCapacityState::Unverified;
    }
    return RemoteCapacityState::Verified;
}

uint64_t HttpWorkerBackend::capacityEpoch() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->capacityEpoch;
}

void HttpWorkerBackend::markRemoteCapacityUnverified()
{
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->capacityEpoch += 1;
        m_state->remoteCapacity = RemoteCapacityState::Unverified;
    }
    if (m_quarantineState && !m_normalizedEndpointKey.isEmpty()) {
        m_quarantineState->markUnverified(m_normalizedEndpointKey);
    }
}

void HttpWorkerBackend::confirmRemoteCapacityVerified()
{
    uint64_t qEpoch = 1;
    if (m_quarantineState && !m_normalizedEndpointKey.isEmpty()) {
        qEpoch = m_quarantineState->endpointEpoch(m_normalizedEndpointKey);
        m_quarantineState->markVerifiedIfEpochMatches(m_normalizedEndpointKey, qEpoch);
    }
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->remoteCapacity = RemoteCapacityState::Verified;
}

QString HttpWorkerBackend::normalizeEndpointKey(const QString &endpointUrl)
{
    const QUrl url(endpointUrl.trimmed());
    if (!isValidHttpUrl(url)) {
        return {};
    }
    const QString scheme = url.scheme().toLower();
    QString host = url.host().toLower();
    if (host == QStringLiteral("localhost")
        || host == QStringLiteral("::1")
        || host == QStringLiteral("[::1]")) {
        host = QStringLiteral("127.0.0.1");
    }
    const int port = url.port((scheme == QStringLiteral("https")) ? 443 : 80);
    QString path = url.path();
    while (path.size() > 1 && path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    if (path.isEmpty()) {
        path = QStringLiteral("/");
    }
    // Intentionally excludes userinfo, query, and fragment so credentials/tokens never leak
    // and query/fragment variations cannot bypass quarantine for the same endpoint.
    return QStringLiteral("%1://%2:%3%4").arg(scheme, host).arg(port).arg(path);
}

QString HttpWorkerBackend::deriveCapabilitiesUrl(const QString &endpointUrl)
{
    QUrl url(endpointUrl.trimmed());
    if (!isValidHttpUrl(url)) {
        return {};
    }
    url.setPath(QStringLiteral("/v1/capabilities"));
    url.setQuery(QString());
    url.setFragment(QString());
    return url.toString();
}

HttpWorkerCapabilitiesSnapshot HttpWorkerBackend::parseCapabilitiesJson(const QByteArray &rawJson,
                                                                        int httpStatus,
                                                                        const QString &endpointUrl,
                                                                        const QString &capabilitiesUrl)
{
    HttpWorkerCapabilitiesSnapshot snap;
    snap.probed = true;
    snap.httpStatus = httpStatus;
    snap.endpointUrl = endpointUrl;
    snap.capabilitiesUrl = capabilitiesUrl;
    snap.fetchedAt = std::chrono::steady_clock::now();

    if (httpStatus < 200 || httpStatus >= 300) {
        snap.errorDetail = QStringLiteral("HTTP %1").arg(httpStatus);
        return snap;
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson, &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        snap.errorDetail = QStringLiteral("Geçersiz capability JSON yanıtı: %1").arg(parseErr.errorString());
        return snap;
    }

    const QJsonObject root = doc.object();
    snap.workerId = readRequiredString(root, QStringLiteral("workerId"), QStringLiteral("worker_id"),
                                       QStringLiteral("workerId"), snap.schemaErrors);
    snap.workerVersion = readRequiredString(root, QStringLiteral("version"), QStringLiteral("workerVersion"),
                                            QStringLiteral("version"), snap.schemaErrors);
    snap.health = readRequiredString(root, QStringLiteral("health"), QStringLiteral("status"),
                                     QStringLiteral("health"), snap.schemaErrors).toLower();

    snap.supportedBackends = readRequiredStringList(root, QStringLiteral("supportedBackends"), QStringLiteral("backends"),
                                                    QStringLiteral("supportedBackends"), snap.schemaErrors);
    snap.supportedFormats = readRequiredStringList(root, QStringLiteral("supportedFormats"), QStringLiteral("formats"),
                                                   QStringLiteral("supportedFormats"), snap.schemaErrors);
    snap.supportedTaskTypes = readRequiredStringList(root, QStringLiteral("supportedTaskTypes"), QStringLiteral("taskTypes"),
                                                     QStringLiteral("supportedTaskTypes"), snap.schemaErrors);
    snap.modelIds = readRequiredStringList(root, QStringLiteral("modelIds"), QStringLiteral("models"),
                                           QStringLiteral("modelIds"), snap.schemaErrors);

    snap.cpuCores = readOptionalNonNegativeInt(root, QStringLiteral("cpuCores"), snap.schemaErrors);
    snap.totalRamMb = readOptionalNonNegativeInt64(root, QStringLiteral("totalRamMb"), snap.schemaErrors);
    snap.availableRamMb = readOptionalNonNegativeInt64(root, QStringLiteral("availableRamMb"), snap.schemaErrors);

    if (root.contains(QStringLiteral("hardware"))) {
        if (!root.value(QStringLiteral("hardware")).isObject()) {
            snap.schemaErrors.push_back(QStringLiteral("Yanlış tipte alan: hardware nesne olmalı."));
        } else {
            const QJsonObject hw = root.value(QStringLiteral("hardware")).toObject();
            if (snap.cpuCores < 0) snap.cpuCores = readOptionalNonNegativeInt(hw, QStringLiteral("cpuCores"), snap.schemaErrors);
            if (snap.totalRamMb < 0) snap.totalRamMb = readOptionalNonNegativeInt64(hw, QStringLiteral("totalRamMb"), snap.schemaErrors);
            if (snap.availableRamMb < 0) snap.availableRamMb = readOptionalNonNegativeInt64(hw, QStringLiteral("availableRamMb"), snap.schemaErrors);
        }
    }

    snap.activeTasks = readOptionalNonNegativeInt(root, QStringLiteral("activeTasks"), snap.schemaErrors);
    snap.maxConcurrentTasks = readOptionalNonNegativeInt(root, QStringLiteral("maxConcurrentTasks"), snap.schemaErrors);
    snap.workerDeclaredCancel = readOptionalBool(root, QStringLiteral("supportsCancel"), snap.schemaErrors, false);
    snap.supportsProgress = readOptionalBool(root, QStringLiteral("supportsProgress"), snap.schemaErrors, false);
    snap.supportsOffload = readOptionalBool(root, QStringLiteral("supportsOffload"), snap.schemaErrors, false);

    QJsonArray gpuArr;
    if (root.contains(QStringLiteral("gpus"))) {
        if (!root.value(QStringLiteral("gpus")).isArray()) {
            snap.schemaErrors.push_back(QStringLiteral("Yanlış tipte alan: gpus dizi olmalı."));
        } else {
            gpuArr = root.value(QStringLiteral("gpus")).toArray();
        }
    } else if (root.value(QStringLiteral("hardware")).isObject()
               && root.value(QStringLiteral("hardware")).toObject().contains(QStringLiteral("gpus"))) {
        const QJsonValue hv = root.value(QStringLiteral("hardware")).toObject().value(QStringLiteral("gpus"));
        if (!hv.isArray()) {
            snap.schemaErrors.push_back(QStringLiteral("Yanlış tipte alan: hardware.gpus dizi olmalı."));
        } else {
            gpuArr = hv.toArray();
        }
    }

    int idx = 0;
    for (const QJsonValue &gv : gpuArr) {
        if (!gv.isObject()) {
            snap.schemaErrors.push_back(QStringLiteral("Yanlış tipte GPU öğesi."));
            continue;
        }
        const QJsonObject g = gv.toObject();
        BackendDeviceDescriptor desc;
        desc.backendId = QStringLiteral("http-worker");
        desc.sessionDeviceIndex = idx++;
        desc.name = g.value(QStringLiteral("name")).toString(QStringLiteral("Remote GPU"));
        desc.vendor = g.value(QStringLiteral("vendor")).toString(QStringLiteral("Remote"));
        desc.architecture = g.value(QStringLiteral("architecture")).toString(QStringLiteral("Unknown"));
        desc.totalVramMb = readOptionalNonNegativeInt64(g, QStringLiteral("totalVramMb"), snap.schemaErrors);
        desc.availableVramMb = readOptionalNonNegativeInt64(g, QStringLiteral("availableVramMb"), snap.schemaErrors);
        const QString stableId = g.value(QStringLiteral("stableDeviceId")).toString().trimmed();
        if (!stableId.isEmpty()) {
            desc.stableDeviceId = stableId;
        } else {
            desc.stableDeviceId = QStringLiteral("remote:%1:gpu:%2")
                                      .arg(snap.workerId.isEmpty() ? QStringLiteral("worker") : snap.workerId)
                                      .arg(desc.sessionDeviceIndex);
        }
        desc.deviceIdentitySource = DeviceIdentitySource::ApiDeviceUuid;
        desc.identityConfidence = IdentityConfidence::High;
        desc.capabilityState = CapabilityState::Available;
        desc.isCpuDevice = false;
        snap.gpus.push_back(desc);
    }

    snap.hardwareKnown = !snap.gpus.isEmpty() || snap.cpuCores > 0 || snap.totalRamMb > 0 || snap.availableRamMb > 0;
    snap.handshakeAvailable = (!snap.workerId.isEmpty() || !snap.health.isEmpty());
    snap.valid = snap.handshakeAvailable;
    snap.strictValid = snap.handshakeAvailable && snap.schemaErrors.isEmpty();

    if (!snap.strictValid && snap.errorDetail.isEmpty()) {
        snap.errorDetail = snap.schemaErrors.isEmpty()
            ? QStringLiteral("Capability yanıtı eksik veya geçersiz.")
            : snap.schemaErrors.join(QStringLiteral("; "));
    }
    return snap;
}

void HttpWorkerBackend::refreshCapabilitiesAsync(
    std::function<void(const HttpWorkerCapabilitiesSnapshot &)> callback,
    QObject *receiver,
    int timeoutMsOverride)
{
    uint64_t startedEpoch = 0;
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        startedEpoch = m_state->capacityEpoch;
        auto it = m_state->inFlightByEpoch.find(startedEpoch);
        const bool alreadyInFlight = (it != m_state->inFlightByEpoch.end());
        auto &waiters = m_state->inFlightByEpoch[startedEpoch];
        if (callback) {
            Waiter w;
            w.receiver = receiver;
            w.hasReceiver = (receiver != nullptr);
            w.callback = std::move(callback);
            waiters.push_back(std::move(w));
        }
        if (alreadyInFlight) {
            return; // Single-flight deduplication within the same capacityEpoch
        }
    }

    const QString capUrl = m_capabilitiesUrl;
    const QString epUrl = m_endpointUrl;
    const QString normKey = m_normalizedEndpointKey;
    const int effTimeout = (timeoutMsOverride > 0)
        ? std::clamp(timeoutMsOverride, 200, 30000)
        : std::min(m_timeoutMs, 3000);
    auto state = m_state;
    auto quarantineState = m_quarantineState;
    const uint64_t startedQuarantineEpoch = (quarantineState && !normKey.isEmpty())
        ? quarantineState->endpointEpoch(normKey)
        : 1;

    QThread *probeThread = QThread::create([state, quarantineState, normKey, capUrl, epUrl,
                                            effTimeout, startedEpoch, startedQuarantineEpoch]() {
        HttpWorkerCapabilitiesSnapshot snap;
        snap.probed = true;
        snap.endpointUrl = epUrl;
        snap.capabilitiesUrl = capUrl;
        snap.fetchedAt = std::chrono::steady_clock::now();

        const QUrl url(capUrl);
        if (!isValidHttpUrl(url)) {
            snap.errorDetail = QStringLiteral("Geçersiz capability URL'si: %1").arg(capUrl);
        } else {
            QNetworkAccessManager nam;
            QNetworkRequest req(url);
            req.setTransferTimeout(effTimeout);

            QEventLoop loop;
            QTimer timer;
            timer.setSingleShot(true);
            bool timedOut = false;

            QNetworkReply *reply = nam.get(req);
            QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
            QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
                timedOut = true;
                if (reply->isRunning()) {
                    reply->abort();
                }
                loop.quit();
            });
            timer.start(effTimeout + 150);
            loop.exec();
            timer.stop();

            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QNetworkReply::NetworkError netErr = reply->error();
            const QString errStr = reply->errorString();
            const QByteArray raw = reply->isOpen() ? reply->readAll() : QByteArray();
            reply->deleteLater();

            if (timedOut || netErr == QNetworkReply::TimeoutError) {
                snap.errorDetail = QStringLiteral("Capability handshake zaman aşımına uğradı (%1 ms).").arg(effTimeout);
            } else if (netErr != QNetworkReply::NoError && status == 0) {
                snap.errorDetail = QStringLiteral("Capability bağlantı hatası: %1").arg(errStr);
            } else {
                snap = parseCapabilitiesJson(raw, status, epUrl, capUrl);
            }
        }

        std::vector<Waiter> waitersToNotify;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            auto it = state->inFlightByEpoch.find(startedEpoch);
            if (it != state->inFlightByEpoch.end()) {
                waitersToNotify.swap(it->second);
                state->inFlightByEpoch.erase(it);
            }

            // Epoch guard: ONLY apply snapshot and capacity transition if no newer Unverified
            // epoch occurred while this refresh was in flight.
            const bool quarantineEpochCurrent = !quarantineState || normKey.isEmpty()
                || (quarantineState->endpointEpoch(normKey) == startedQuarantineEpoch);
            if (startedEpoch == state->capacityEpoch && quarantineEpochCurrent) {
                state->cachedCaps = snap;
                if (snap.handshakeAvailable
                    && (snap.health == QStringLiteral("ok") || snap.health == QStringLiteral("healthy"))) {
                    const bool capacityFree = (snap.activeTasks == 0)
                        || (snap.activeTasks >= 0 && snap.maxConcurrentTasks > 0
                            && snap.activeTasks < snap.maxConcurrentTasks);
                    if (capacityFree) {
                        if (!quarantineState || normKey.isEmpty()
                            || quarantineState->markVerifiedIfEpochMatches(normKey, startedQuarantineEpoch)) {
                            state->remoteCapacity = RemoteCapacityState::Verified;
                        }
                    }
                }
            }
        }

        for (auto &w : waitersToNotify) {
            if (!w.callback) {
                continue;
            }
            if (w.hasReceiver) {
                if (w.receiver) {
                    auto cb = std::move(w.callback);
                    QMetaObject::invokeMethod(w.receiver, [cb = std::move(cb), snap]() {
                        cb(snap);
                    }, Qt::QueuedConnection);
                }
            } else {
                w.callback(snap);
            }
        }
    });

    QObject::connect(probeThread, &QThread::finished, probeThread, &QObject::deleteLater);
    probeThread->start();
}

HttpWorkerCapabilitiesSnapshot HttpWorkerBackend::cachedCapabilities() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->cachedCaps;
}

QString HttpWorkerBackend::backendId() const
{
    return QStringLiteral("http-worker");
}

QString HttpWorkerBackend::displayName() const
{
    return QStringLiteral("HTTP Worker Backend");
}

BackendProbeResult HttpWorkerBackend::probe() const
{
    const QUrl url(m_endpointUrl);
    if (!isValidHttpUrl(url)) {
        return {CapabilityState::Unavailable, QString(),
                QStringLiteral("Geçersiz HTTP worker URL'si: %1").arg(m_endpointUrl)};
    }

    HttpWorkerCapabilitiesSnapshot caps;
    RemoteCapacityState capState = RemoteCapacityState::Verified;
    bool expired = false;
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        caps = m_state->cachedCaps;
        capState = m_state->remoteCapacity;
        if (caps.probed && m_state->ttlMs > 0) {
            const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - caps.fetchedAt).count();
            expired = (elapsedMs >= m_state->ttlMs);
        }
    }

    if (capState == RemoteCapacityState::Unverified
        || (m_quarantineState && !m_normalizedEndpointKey.isEmpty()
            && m_quarantineState->isUnverified(m_normalizedEndpointKey))) {
        return {CapabilityState::Unknown, caps.workerVersion,
                QStringLiteral("Uzak worker kapasitesi timeout/iptal sonrası doğrulanmadı; yeni görev engellendi.")};
    }

    if (!caps.probed) {
        return {CapabilityState::Unknown, QString(),
                QStringLiteral("CapabilitiesPending: capability handshake henüz tamamlanmadı.")};
    }

    if (expired) {
        return {CapabilityState::Unknown, caps.workerVersion,
                QStringLiteral("CapabilitiesExpired: capability snapshot süresi doldu; asenkron yenileme gerekli.")};
    }

    if (caps.handshakeAvailable) {
        if (caps.health == QStringLiteral("unhealthy") || caps.health == QStringLiteral("error")) {
            return {CapabilityState::Unavailable, caps.workerVersion,
                    QStringLiteral("HTTP worker sağlıksız: %1").arg(caps.health)};
        }
        if (m_strictMode) {
            if (!caps.strictValid) {
                return {CapabilityState::Unknown, caps.workerVersion,
                        QStringLiteral("Strict mode: eksik veya geçersiz capability şeması (%1).").arg(caps.errorDetail)};
            }
            if (caps.health != QStringLiteral("ok") && caps.health != QStringLiteral("healthy")) {
                return {CapabilityState::Unknown, caps.workerVersion,
                        QStringLiteral("Strict mode: geçersiz worker sağlık durumu (%1).").arg(caps.health)};
            }
            if (!caps.hardwareKnown) {
                return {CapabilityState::Unknown, caps.workerVersion,
                        QStringLiteral("Strict mode: uzak worker donanım bilgisi bilinmiyor.")};
            }
        }
        return {CapabilityState::Available, caps.workerVersion,
                QStringLiteral("HTTP worker hazır (%1)").arg(
                    caps.workerId.isEmpty() ? m_endpointUrl : caps.workerId)};
    }

    if (m_strictMode) {
        return {CapabilityState::Unknown, QString(),
                QStringLiteral("Strict mode: worker capability handshake doğrulanamadı (%1).").arg(caps.errorDetail)};
    }

    // Non-strict legacy compatibility (explicitly limited to HTTP 404/405/501)
    if (caps.httpStatus == 404 || caps.httpStatus == 405 || caps.httpStatus == 501) {
        return {CapabilityState::Available, QStringLiteral("legacy"),
                QStringLiteral("Eski HTTP worker (capability handshake yok; yetenekler bilinmiyor).")};
    }

    return {CapabilityState::Unknown, QString(),
            QStringLiteral("HTTP worker capability durumu bilinmiyor: %1").arg(caps.errorDetail)};
}

QVector<BackendDeviceDescriptor> HttpWorkerBackend::discoverDevices() const
{
    const HttpWorkerCapabilitiesSnapshot caps = cachedCapabilities();
    if (!caps.probed) {
        return {};
    }

    if (caps.handshakeAvailable) {
        if (!caps.gpus.isEmpty()) {
            return caps.gpus;
        }
        if (caps.hardwareKnown) {
            BackendDeviceDescriptor remoteCpu;
            remoteCpu.backendId = backendId();
            remoteCpu.stableDeviceId = QStringLiteral("remote:%1:cpu")
                                           .arg(caps.workerId.isEmpty() ? QStringLiteral("worker") : caps.workerId);
            remoteCpu.deviceIdentitySource = DeviceIdentitySource::ApiDeviceUuid;
            remoteCpu.identityConfidence = IdentityConfidence::High;
            remoteCpu.sessionDeviceIndex = 0;
            remoteCpu.vendor = QStringLiteral("Remote");
            remoteCpu.name = QStringLiteral("Remote Worker CPU");
            remoteCpu.totalVramMb = 0;
            remoteCpu.availableVramMb = 0;
            remoteCpu.capabilityState = CapabilityState::Available;
            remoteCpu.isCpuDevice = true;
            return {remoteCpu};
        }
        if (m_strictMode) {
            return {}; // Never fabricate hardware in strict mode
        }
    }

    if (!m_strictMode && (caps.httpStatus == 404 || caps.httpStatus == 405 || caps.httpStatus == 501)) {
        BackendDeviceDescriptor legacyRemote;
        legacyRemote.backendId = backendId();
        legacyRemote.stableDeviceId = QStringLiteral("remote:legacy-http-worker");
        legacyRemote.deviceIdentitySource = DeviceIdentitySource::ApiDeviceUuid;
        legacyRemote.identityConfidence = IdentityConfidence::High;
        legacyRemote.sessionDeviceIndex = 0;
        legacyRemote.vendor = QStringLiteral("Remote");
        legacyRemote.name = QStringLiteral("Legacy HTTP Worker (Remote)");
        legacyRemote.totalVramMb = -1;
        legacyRemote.availableVramMb = -1;
        legacyRemote.capabilityState = CapabilityState::Available;
        legacyRemote.isCpuDevice = true;
        return {legacyRemote};
    }

    return {};
}

BackendCapabilities HttpWorkerBackend::capabilities() const
{
    BackendCapabilities caps;
    const HttpWorkerCapabilitiesSnapshot snap = cachedCapabilities();
    if (!snap.probed || !snap.handshakeAvailable) {
        return caps; // Unknown capabilities are NEVER reported as supported
    }

    caps.supportedModelFormats = snap.supportedFormats;
    caps.supportedTaskTypes = snap.supportedTaskTypes;
    caps.supportsGpu = !snap.gpus.isEmpty();
    caps.supportsCpu = (snap.cpuCores > 0);
    caps.supportsOffload = snap.supportsOffload;
    caps.supportsProgress = snap.supportsProgress;
    // CRITICAL: Remote cancellation is NOT genuinely implemented in the synchronous POST protocol.
    // Even if snap.workerDeclaredCancel is true, adapter MUST report supportsCancel = false.
    caps.supportsCancel = false;
    return caps;
}

bool HttpWorkerBackend::validateModelCompatibility(const ModelCatalogEntry &model,
                                                   const GenerationRequest &request,
                                                   const BackendDeviceDescriptor &,
                                                   QString *reasonOut) const
{
    const HttpWorkerCapabilitiesSnapshot snap = cachedCapabilities();
    const bool strict = m_strictMode || request.strictMode;

    if (!snap.probed) {
        if (reasonOut) *reasonOut = QStringLiteral("CapabilitiesPending: capability handshake henüz tamamlanmadı.");
        return false;
    }

    if (!snap.handshakeAvailable) {
        if (strict) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("Strict mode: worker capability handshake doğrulanmadan model uyumluluğu onaylanamaz.");
            }
            return false;
        }
        if (reasonOut) {
            *reasonOut = QStringLiteral("CapabilitiesUnverified: worker capability handshake desteklenmiyor (HTTP %1); model (%2) uyumluluğu doğrulanamadı.")
                             .arg(snap.httpStatus)
                             .arg(model.modelId);
        }
        return false;
    }

    if (strict && !snap.strictValid) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Strict mode: eksik veya geçersiz capability şeması (%1).").arg(snap.errorDetail);
        }
        return false;
    }

    if (strict && !snap.supportedBackends.contains(backendId(), Qt::CaseInsensitive)) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Strict mode: worker supportedBackends içinde 'http-worker' yok.");
        }
        return false;
    }

    if (strict || !snap.modelIds.isEmpty()) {
        if (model.modelId.trimmed().isEmpty()
            || !snap.modelIds.contains(model.modelId.trimmed(), Qt::CaseInsensitive)) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("HTTP worker istenen modeli desteklemiyor: %1").arg(model.modelId);
            }
            return false;
        }
    }

    if (strict || !snap.supportedTaskTypes.isEmpty()) {
        bool anyMatch = false;
        for (const QString &t : model.supportedTaskTypes) {
            if (snap.supportedTaskTypes.contains(t, Qt::CaseInsensitive)) {
                anyMatch = true;
                break;
            }
        }
        if (!anyMatch) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("HTTP worker model görev türünü desteklemiyor.");
            }
            return false;
        }
    }

    const QStringList modelFormats = extractModelFormats(model);
    if (!modelFormats.isEmpty() && (strict || !snap.supportedFormats.isEmpty())) {
        bool anyFormatMatch = false;
        for (const QString &fmt : modelFormats) {
            if (snap.supportedFormats.contains(fmt, Qt::CaseInsensitive)) {
                anyFormatMatch = true;
                break;
            }
        }
        if (!anyFormatMatch) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("HTTP worker model dosya formatını desteklemiyor.");
            }
            return false;
        }
    }

    return true;
}

ResourceEstimateBreakdown HttpWorkerBackend::estimatedResourceUsage(const ModelCatalogEntry &,
                                                                    const GenerationRequest &,
                                                                    const BackendDeviceDescriptor &) const
{
    ResourceEstimateBreakdown est;
    est.modelWeightsMb = 0;
    est.textEncoderAndVaeMb = 0;
    est.activationsAndWorkspaceMb = 0;
    est.safetyHeadroomMb = 0;
    est.concurrentTasksMb = 0;
    return est;
}

BackendExecutionResult HttpWorkerBackend::executePlan(const GenerationExecutionPlan &plan,
                                                      const GenerationRequest &request,
                                                      const std::atomic_bool &cancelRequested,
                                                      const std::function<void(int)> &onProgress)
{
    Q_UNUSED(onProgress);

    BackendExecutionResult res;
    if (remoteCapacityState() == RemoteCapacityState::Unverified) {
        res.success = false;
        res.errorMessage = QStringLiteral("Uzak worker kapasitesi doğrulanmadan yeni görev gönderilemez.");
        return res;
    }

    const QUrl url(m_endpointUrl);
    if (!isValidHttpUrl(url)) {
        res.success = false;
        res.errorMessage = QStringLiteral("Geçersiz HTTP worker URL'si: %1").arg(m_endpointUrl);
        return res;
    }

    if (cancelRequested.load()) {
        res.cancelled = true;
        res.errorMessage = QStringLiteral("Görev başlatılmadan önce iptal edildi.");
        return res;
    }

    const StyleProfile profile = resolveStyleProfile(request.mode, request.profileId);
    const qint64 resolvedSeed = (request.seed >= 0)
        ? request.seed
        : static_cast<qint64>(QRandomGenerator::global()->bounded(1, 2147483647));

    QJsonObject payload = buildAnchaJobPayload(request, profile, resolvedSeed);
    if (!plan.modelId().trimmed().isEmpty()) {
        payload.insert(QStringLiteral("modelId"), plan.modelId().trimmed());
    }

    QNetworkAccessManager nam;
    QNetworkRequest netReq(url);
    netReq.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    netReq.setTransferTimeout(m_timeoutMs);

    QEventLoop loop;
    QTimer timeoutTimer;
    timeoutTimer.setSingleShot(true);
    QTimer cancelPollTimer;
    cancelPollTimer.setInterval(15);

    bool timedOut = false;
    bool clientAborted = false;

    QNetworkReply *reply = nam.post(netReq, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        if (reply->isRunning()) {
            reply->abort();
        }
        loop.quit();
    });
    QObject::connect(&cancelPollTimer, &QTimer::timeout, &loop, [&]() {
        if (cancelRequested.load()) {
            clientAborted = true;
            if (reply->isRunning()) {
                reply->abort();
            }
            loop.quit();
        }
    });

    timeoutTimer.start(m_timeoutMs + 250);
    cancelPollTimer.start();
    loop.exec();
    timeoutTimer.stop();
    cancelPollTimer.stop();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError netErr = reply->error();
    const QString errStr = reply->errorString();
    const QByteArray raw = reply->isOpen() ? reply->readAll() : QByteArray();
    reply->deleteLater();

    if (clientAborted || cancelRequested.load()) {
        // Client HTTP abort does NOT prove remote inference stopped -> mark remote capacity Unverified!
        markRemoteCapacityUnverified();
        res.cancelled = true;
        res.success = false;
        res.errorMessage = QStringLiteral("İstemci HTTP bağlantısı kesildi; uzak worker durumu doğrulanana kadar yeni görev engellendi.");
        return res;
    }

    if (timedOut || netErr == QNetworkReply::TimeoutError) {
        // Timeout does NOT prove remote inference stopped -> mark remote capacity Unverified!
        markRemoteCapacityUnverified();
        res.success = false;
        res.errorMessage = QStringLiteral("HTTP worker zaman aşımına uğradı (%1 ms); uzak kapasite doğrulanmadı.").arg(m_timeoutMs);
        return res;
    }

    if (netErr != QNetworkReply::NoError || status < 200 || status >= 300 || raw.isEmpty()) {
        res.success = false;
        res.errorMessage = QStringLiteral("HTTP worker hatası (HTTP %1: %2)").arg(status).arg(errStr);
        return res;
    }

    QByteArray imageBytes = raw;
    QString workerModelId;
    QString workerModelVersion;
    QString workerReportedSha256;
    QString workerOutputKind;
    bool workerReportedFixture = false;
    bool workerModelComponentsVerified = false;

    if (!raw.startsWith("\x89PNG")) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            QString b64 = obj.value(QStringLiteral("imageBase64")).toString();
            if (b64.isEmpty()) {
                b64 = obj.value(QStringLiteral("image_base64")).toString();
            }
            if (!b64.isEmpty()) {
                imageBytes = QByteArray::fromBase64(b64.toLatin1());
            }
            auto readOptStr = [&obj](const QString &k1, const QString &k2) -> QString {
                QString v = obj.value(k1).toString().trimmed();
                if (v.isEmpty()) {
                    v = obj.value(k2).toString().trimmed();
                }
                return v;
            };
            workerModelId = readOptStr(QStringLiteral("modelId"), QStringLiteral("model_id"));
            workerModelVersion = readOptStr(QStringLiteral("modelVersion"), QStringLiteral("model_version"));
            workerReportedSha256 = readOptStr(QStringLiteral("artifactSha256"), QStringLiteral("sha256")).toLower();
            workerOutputKind = readOptStr(QStringLiteral("outputKind"), QStringLiteral("output_kind")).toLower();
            workerReportedFixture = obj.value(QStringLiteral("isFixture")).toBool(false)
                || obj.value(QStringLiteral("is_fixture")).toBool(false)
                || (workerOutputKind == QStringLiteral("test-fixture"));
            workerModelComponentsVerified = obj.value(QStringLiteral("modelComponentsVerified")).toBool(false)
                || obj.value(QStringLiteral("model_components_verified")).toBool(false);
        }
    }

    QImage decoded;
    if (!imageBytes.startsWith("\x89PNG") || !decoded.loadFromData(imageBytes, "PNG") || decoded.isNull()) {
        res.success = false;
        res.pngArtifactValid = false;
        res.errorMessage = QStringLiteral("HTTP worker yanıtı geçerli bir PNG görseli içermiyor.");
        return res;
    }

    const QString computedSha256 =
        QString::fromLatin1(QCryptographicHash::hash(imageBytes, QCryptographicHash::Sha256).toHex());
    const bool shaMatches = workerReportedSha256.isEmpty() || (workerReportedSha256 == computedSha256);

    res.success = true;
    res.isTestFixture = workerReportedFixture;
    res.modelComponentsVerified = workerModelComponentsVerified;
    res.inferenceProcessSucceeded = true;
    res.pngArtifactValid = shaMatches;
    res.artifactSha256 = shaMatches ? computedSha256 : QString();
    res.evidenceSource = workerReportedFixture
        ? QStringLiteral("test-fixture")
        : QStringLiteral("remote-self-attested");
    res.pngBytes = imageBytes;
    res.modelId = workerModelId;
    res.modelVersion = workerModelVersion;
    // HTTP worker responses are protocol self-attestations, NOT cryptographically verified
    // local inference; never mark them as local-verified real-model inference.
    res.isRealModelInference = false;
    res.image = decoded;
    return res;
}

} // namespace zethropol::zepica
