#include "ZepicaEngine.h"
#include "HttpWorkerBackend.h"
#include "LinuxHardwareProbe.h"
#include "SdCppBackend.h"
#include "ZepicaModelManager.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QJsonDocument>
#include <QLinearGradient>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <cmath>

namespace zethropol::zepica {

namespace {

int resolveWorkerTimeoutMs(int configTimeoutMs)
{
    int timeoutMs = (configTimeoutMs >= 200 && configTimeoutMs <= 600000) ? configTimeoutMs : 10000;
    const QString envRaw = qEnvironmentVariable("ZEPICA_BACKEND_TIMEOUT_MS").trimmed();
    if (!envRaw.isEmpty()) {
        bool ok = false;
        const int envTimeout = envRaw.toInt(&ok);
        if (ok && envTimeout >= 200 && envTimeout <= 600000) {
            timeoutMs = envTimeout;
        }
    }
    return timeoutMs;
}

int resolveInferenceTimeoutMs(int configTimeoutMs)
{
    const QString envRaw = qEnvironmentVariable("ZEPICA_INFERENCE_TIMEOUT_MS").trimmed();
    bool ok = false;
    const int envTimeout = envRaw.toInt(&ok);
    if (ok && envTimeout >= 1000 && envTimeout <= 86400000) return envTimeout;
    return (configTimeoutMs >= 1000 && configTimeoutMs <= 86400000) ? configTimeoutMs : 1800000;
}

bool fetchImageFromWorker(const QString &endpointUrl,
                          const QJsonObject &payload,
                          int timeoutMs,
                          QImage &outImage,
                          QString *reasonOut)
{
    const QUrl url(endpointUrl);
    if (!url.isValid() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))) {
        if (reasonOut) *reasonOut = QStringLiteral("Geçersiz ZEPICA işçi URL'si: %1").arg(endpointUrl);
        return false;
    }

    QNetworkAccessManager nam;
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(timeoutMs);

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QNetworkReply *reply = nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
        if (reply->isRunning()) reply->abort();
        loop.quit();
    });
    timer.start(timeoutMs + 250);
    loop.exec();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError netErr = reply->error();
    const QString errStr = reply->errorString();
    const QByteArray raw = reply->isOpen() ? reply->readAll() : QByteArray();
    reply->deleteLater();

    if (netErr != QNetworkReply::NoError || status < 200 || status >= 300 || raw.isEmpty()) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("ZEPICA işçi bağlantısı başarısız (HTTP %1: %2)").arg(status).arg(errStr);
        }
        return false;
    }

    // Accept direct PNG/image bytes or JSON { "imageBase64" | "image_base64": "..." }
    QByteArray imageBytes = raw;
    if (!raw.startsWith("\x89PNG")) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            QString b64 = obj.value(QStringLiteral("imageBase64")).toString();
            if (b64.isEmpty()) b64 = obj.value(QStringLiteral("image_base64")).toString();
            if (!b64.isEmpty()) {
                imageBytes = QByteArray::fromBase64(b64.toLatin1());
            }
        }
    }

    QImage decoded;
    if (!decoded.loadFromData(imageBytes)) {
        if (reasonOut) *reasonOut = QStringLiteral("ZEPICA işçi yanıtı geçerli bir görsel içermiyor.");
        return false;
    }
    outImage = decoded;
    if (reasonOut) reasonOut->clear();
    return true;
}

} // namespace

ZepicaEngine::ZepicaEngine(const QString &baseDataDir)
    : m_store(baseDataDir)
    , m_config(defaultZepicaConfig())
    , m_httpQuarantineState(std::make_shared<HttpEndpointQuarantineState>())
    , m_asyncRunner(std::make_unique<ZepicaAsyncRunner>(&m_backendRegistry))
{
    m_store.setDiagnosticQuotas(m_config.diagnosticsMaxFileBytes, m_config.diagnosticsMaxTotalBytes);
    registerSdCppBackend(m_config.modelDir, m_config.sdCppExecutablePath, m_config.strictMode,
                         ZepicaModelManager::builtinCandidateCatalog());
}

ZepicaEngine::~ZepicaEngine()
{
    if (m_asyncRunner) {
        m_asyncRunner->shutdown();
    }
}

ZepicaBackendRegistry &ZepicaEngine::backendRegistry()
{
    return m_backendRegistry;
}

const ZepicaBackendRegistry &ZepicaEngine::backendRegistry() const
{
    return m_backendRegistry;
}

ZepicaAsyncRunner &ZepicaEngine::asyncRunner()
{
    return *m_asyncRunner;
}

void ZepicaEngine::registerHttpWorkerBackend(const QString &endpointUrl,
                                             int timeoutMs,
                                             bool strictMode)
{
    const QString trimmed = endpointUrl.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    const int effTimeout = (timeoutMs > 0) ? timeoutMs : effectiveWorkerTimeoutMs();
    auto nextBackend = std::make_shared<HttpWorkerBackend>(
        trimmed, effTimeout, strictMode, QString(),
        HttpWorkerBackend::kDefaultCapabilitiesTtlMs, m_httpQuarantineState);

    m_backendRegistry.registerBackend(std::move(nextBackend));
}

void ZepicaEngine::registerSdCppBackend(const QString &modelsDir,
                                        const QString &executablePathOverride,
                                        bool strictMode,
                                        const QVector<ModelCatalogEntry> &catalog)
{
    const QString effModelsDir = modelsDir.trimmed().isEmpty() ? m_config.modelDir : modelsDir.trimmed();
    const QString executable = executablePathOverride.trimmed().isEmpty()
        ? m_config.sdCppExecutablePath : executablePathOverride;
    auto backend = std::make_shared<SdCppBackend>(effModelsDir, executable, strictMode);
    backend->setQuarantineTimeoutMs(m_config.quarantineTimeoutMs);
    ZepicaModelManager catalogManager(effModelsDir);
    catalogManager.setCatalog(catalog.isEmpty()
        ? ZepicaModelManager::builtinCandidateCatalog()
        : catalog);
    catalogManager.verifyAllModels();
    backend->setModelCatalog(catalogManager.catalog());
    backend->refreshProbeAsync();
    m_backendRegistry.registerBackend(std::move(backend));
}

bool ZepicaEngine::persistCompletedTaskResult(const GenerationRequest &request,
                                              const GenerationExecutionPlan &plan,
                                              const ZepicaTaskResult &taskResult,
                                              GenerationRecord &outRecord,
                                              QString *errorOut)
{
    if (taskResult.finalState != ZepicaTaskState::Succeeded || taskResult.image.isNull()) {
        if (errorOut) {
            *errorOut = taskResult.errorMessage.isEmpty()
                ? QStringLiteral("Tamamlanmamış veya boş görsel sonucu kaydedilemez.")
                : taskResult.errorMessage;
        }
        return false;
    }

    const StyleProfile profile = resolveStyleProfile(request.mode, request.profileId);
    const qint64 resolvedSeed = (request.seed >= 0)
        ? request.seed
        : static_cast<qint64>(QRandomGenerator::global()->bounded(1, 2147483647));

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const QString uid = taskResult.taskId.isEmpty()
        ? QUuid::createUuid().toString(QUuid::WithoutBraces)
        : taskResult.taskId;
    const QString shortId = uid.left(8);
    const QString stamp = nowUtc.toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString baseName = QStringLiteral("%1_%2_%3_%4")
                                 .arg(stamp, styleModeToString(profile.mode))
                                 .arg(resolvedSeed)
                                 .arg(shortId);

    outRecord = GenerationRecord{};
    outRecord.id = uid;
    outRecord.createdAt = nowUtc.toString(Qt::ISODate);
    outRecord.prompt = request.prompt.trimmed();
    outRecord.effectivePrompt = profile.promptPrefix + QStringLiteral(", ") + outRecord.prompt;
    outRecord.negativePrompt = request.negativePrompt.trimmed().isEmpty()
        ? profile.defaultNegativePrompt
        : (profile.defaultNegativePrompt + QStringLiteral(", ") + request.negativePrompt.trimmed());
    outRecord.mode = profile.mode;
    outRecord.profileId = profile.id;
    outRecord.profileName = profile.displayName;
    outRecord.width = request.width;
    outRecord.height = request.height;
    outRecord.steps = request.steps;
    outRecord.cfgScale = request.cfgScale;
    outRecord.seed = resolvedSeed;
    outRecord.backend = request.backend;
    outRecord.backendMode = plan.backendId();
    outRecord.isLocalPreview = false;
    outRecord.modelId = taskResult.modelId.trimmed();
    outRecord.modelVersion = taskResult.modelVersion.trimmed();
    outRecord.evidenceSource = taskResult.evidenceSource.trimmed().isEmpty()
        ? QStringLiteral("unknown")
        : taskResult.evidenceSource.trimmed();
    outRecord.imagePath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".png"));
    outRecord.metadataPath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".json"));
    outRecord.diagnosticsPath = m_store.diagnosticPath(taskResult.taskId);
    outRecord.diagnosticsPersisted = taskResult.diagnosticsPersisted;
    outRecord.diagnosticsError = taskResult.diagnosticsError;

    QString diskSha256;
    const bool savedOk = !taskResult.pngBytes.isEmpty()
        ? m_store.savePngBytesAtomic(taskResult.pngBytes, outRecord.imagePath, &diskSha256, errorOut)
        : m_store.saveImageAtomic(taskResult.image, outRecord.imagePath, &diskSha256, errorOut);
    if (!savedOk) {
        return false;
    }
    outRecord.sha256 = diskSha256;

    // Classify outputKind ONLY AFTER atomic write + disk read-back SHA-256 verification
    // and strict plan.modelId() / plan.modelVersion() matching.
    const bool planModelMatches = !plan.modelId().trimmed().isEmpty()
        && (outRecord.modelId == plan.modelId().trimmed())
        && !plan.modelVersion().trimmed().isEmpty()
        && (outRecord.modelVersion == plan.modelVersion().trimmed());
    const bool diskHashMatches = (diskSha256.size() == 64)
        && (diskSha256 == taskResult.artifactSha256.trimmed().toLower());
    const bool isLocalVerified = (outRecord.evidenceSource == QStringLiteral("local-verified"));

    const bool verifiedReal = taskResult.isRealModelInference
        && !taskResult.isTestFixture
        && isLocalVerified
        && taskResult.modelComponentsVerified
        && taskResult.inferenceProcessSucceeded
        && taskResult.pngArtifactValid
        && planModelMatches
        && diskHashMatches;

    if (verifiedReal) {
        outRecord.outputKind = QStringLiteral("real-model");
    } else if (taskResult.isTestFixture) {
        outRecord.outputKind = QStringLiteral("test-fixture");
    } else if (outRecord.evidenceSource == QStringLiteral("remote-self-attested")) {
        outRecord.outputKind = QStringLiteral("remote-self-attested");
    } else {
        outRecord.outputKind = QStringLiteral("unknown");
    }
    outRecord.status = QStringLiteral("completed");

    if (!m_store.saveMetadataAtomic(outRecord, errorOut)) {
        return false;
    }

    QVector<GenerationRecord> history;
    m_store.loadHistory(history);
    history.prepend(outRecord);
    return m_store.saveHistory(history, errorOut);
}

QString ZepicaEngine::submitAsyncGeneration(const GenerationRequest &request,
                                            const ModelCatalogEntry &model,
                                            const HardwareProfile &hardware,
                                            const QString &preferredBackendId,
                                            const PersistentDevicePreference &preferredDevice,
                                            bool allowCpuFallback,
                                            int timeoutMs,
                                            QString *errorOut)
{
    const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
        request, model, m_backendRegistry, hardware,
        preferredBackendId, preferredDevice, allowCpuFallback);
    if (!plan.isValid()) {
        if (errorOut) *errorOut = plan.errorMessage();
        return {};
    }
    const int effectiveTimeout = (timeoutMs > 0) ? timeoutMs : effectiveInferenceTimeoutMs();
    return m_asyncRunner->submitTask(plan, request, effectiveTimeout, errorOut);
}

const ZepicaConfig &ZepicaEngine::config() const
{
    return m_config;
}

void ZepicaEngine::setConfig(const ZepicaConfig &config)
{
    m_config = config;
    m_store.setDiagnosticQuotas(m_config.diagnosticsMaxFileBytes, m_config.diagnosticsMaxTotalBytes);
    if (!m_config.workerEndpoint.trimmed().isEmpty()) {
        registerHttpWorkerBackend(m_config.workerEndpoint, m_config.workerTimeoutMs, m_config.strictMode);
    }
    if (m_config.allowedBackends.contains(QStringLiteral("sdcpp-vulkan"), Qt::CaseInsensitive)
        || m_config.defaultBackend.compare(QStringLiteral("sdcpp-vulkan"), Qt::CaseInsensitive) == 0) {
        registerSdCppBackend(m_config.modelDir, m_config.sdCppExecutablePath, m_config.strictMode,
                             ZepicaModelManager::builtinCandidateCatalog());
    }
}

int ZepicaEngine::effectiveWorkerTimeoutMs() const
{
    return resolveWorkerTimeoutMs(m_config.workerTimeoutMs);
}

int ZepicaEngine::effectiveInferenceTimeoutMs() const
{
    return resolveInferenceTimeoutMs(m_config.inferenceTimeoutMs);
}

ZepicaStore &ZepicaEngine::store()
{
    return m_store;
}

const ZepicaStore &ZepicaEngine::store() const
{
    return m_store;
}

QImage ZepicaEngine::renderLocalDevPreview(const GenerationRequest &request,
                                           const StyleProfile &profile,
                                           qint64 resolvedSeed)
{
    QImage img(request.width, request.height, QImage::Format_RGBA8888);
    img.fill(QColor(QStringLiteral("#050818")));

    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QRandomGenerator rng(static_cast<quint32>(resolvedSeed & 0xFFFFFFFFu));
    const int w = request.width;
    const int h = request.height;

    if (profile.mode == StyleMode::Anime) {
        // Vibrant cel-shaded layered anime atmosphere
        QLinearGradient sky(0, 0, w, h);
        if (profile.id == QStringLiteral("anime-neon")) {
            sky.setColorAt(0.0, QColor(QStringLiteral("#050818")));
            sky.setColorAt(0.55, QColor(QStringLiteral("#0F1D59")));
            sky.setColorAt(1.0, QColor(QStringLiteral("#3B1B7A")));
        } else if (profile.id == QStringLiteral("anime-cinematic")) {
            sky.setColorAt(0.0, QColor(QStringLiteral("#0A1030")));
            sky.setColorAt(0.5, QColor(QStringLiteral("#1D3E8A")));
            sky.setColorAt(1.0, QColor(QStringLiteral("#7C4DFF")));
        } else {
            sky.setColorAt(0.0, QColor(QStringLiteral("#0B1642")));
            sky.setColorAt(0.6, QColor(QStringLiteral("#2979FF")));
            sky.setColorAt(1.0, QColor(QStringLiteral("#00E5FF")));
        }
        painter.fillRect(0, 0, w, h, sky);

        // Cel-shaded geometric glow rings & horizon silhouette
        const int rings = 4 + static_cast<int>(rng.bounded(4));
        for (int i = 0; i < rings; ++i) {
            const qreal cx = rng.bounded(w);
            const qreal cy = rng.bounded(h * 7 / 10);
            const qreal r = 36 + rng.bounded(std::max(40, w / 5));
            QRadialGradient glow(cx, cy, r);
            glow.setColorAt(0.0, QColor(0, 229, 255, 110));
            glow.setColorAt(0.7, QColor(41, 121, 255, 50));
            glow.setColorAt(1.0, QColor(0, 0, 0, 0));
            painter.setBrush(glow);
            painter.setPen(Qt::NoPen);
            painter.drawEllipse(QPointF(cx, cy), r, r);
        }

        // Sharp cel horizon layers
        QPainterPath hill;
        hill.moveTo(0, h);
        hill.lineTo(0, h * 0.68);
        for (int x = 0; x <= w; x += std::max(32, w / 8)) {
            const qreal y = h * 0.62 + static_cast<qreal>(rng.bounded(std::max(20, h / 6)));
            hill.lineTo(x, y);
        }
        hill.lineTo(w, h);
        hill.closeSubpath();
        painter.setBrush(QColor(10, 16, 48, 235));
        painter.setPen(QPen(QColor(0, 229, 255, 180), 2.0));
        painter.drawPath(hill);
    } else {
        // Photorealistic studio / 35mm tonal lighting gradient & natural bokeh
        QLinearGradient backdrop(0, 0, 0, h);
        if (profile.id == QStringLiteral("photo-architectural")) {
            backdrop.setColorAt(0.0, QColor(QStringLiteral("#0D1B36")));
            backdrop.setColorAt(0.55, QColor(QStringLiteral("#1D3354")));
            backdrop.setColorAt(1.0, QColor(QStringLiteral("#0B1120")));
        } else if (profile.id == QStringLiteral("photo-cinematic")) {
            backdrop.setColorAt(0.0, QColor(QStringLiteral("#090E1A")));
            backdrop.setColorAt(0.5, QColor(QStringLiteral("#18283B")));
            backdrop.setColorAt(1.0, QColor(QStringLiteral("#050812")));
        } else {
            backdrop.setColorAt(0.0, QColor(QStringLiteral("#12192B")));
            backdrop.setColorAt(0.6, QColor(QStringLiteral("#1E2942")));
            backdrop.setColorAt(1.0, QColor(QStringLiteral("#080C18")));
        }
        painter.fillRect(0, 0, w, h, backdrop);

        // Soft optical key light & bokeh circles
        QRadialGradient keyLight(w * 0.35, h * 0.32, std::max(w, h) * 0.65);
        keyLight.setColorAt(0.0, QColor(235, 245, 255, 95));
        keyLight.setColorAt(0.5, QColor(120, 175, 245, 35));
        keyLight.setColorAt(1.0, QColor(0, 0, 0, 0));
        painter.fillRect(0, 0, w, h, keyLight);

        const int bokehCount = 14 + static_cast<int>(rng.bounded(12));
        for (int i = 0; i < bokehCount; ++i) {
            const qreal cx = rng.bounded(w);
            const qreal cy = rng.bounded(h);
            const qreal r = 10 + rng.bounded(std::max(18, w / 16));
            painter.setBrush(QColor(220, 236, 255, 18 + static_cast<int>(rng.bounded(28))));
            painter.setPen(QPen(QColor(255, 255, 255, 22), 1.0));
            painter.drawEllipse(QPointF(cx, cy), r, r);
        }
    }

    // Subtle ZEPICA metadata badge at bottom-left
    const int badgeH = 34;
    painter.setBrush(QColor(5, 8, 24, 195));
    painter.setPen(QPen(QColor(31, 51, 112, 220), 1.0));
    painter.drawRoundedRect(QRectF(14, h - badgeH - 14, std::min(w - 28, 420), badgeH), 8, 8);

    QFont font;
    font.setPixelSize(12);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(QStringLiteral("#FFFFFF")));
    const QString label = QStringLiteral("ZEPICA • %1 • %2x%3 • Seed %4")
                              .arg(profile.displayName)
                              .arg(w)
                              .arg(h)
                              .arg(resolvedSeed);
    painter.drawText(QRectF(24, h - badgeH - 14, std::min(w - 48, 400), badgeH),
                     Qt::AlignVCenter | Qt::AlignLeft,
                     label);

    painter.end();
    return img;
}

bool ZepicaEngine::generate(const GenerationRequest &request,
                            GenerationRecord &outRecord,
                            QString *errorOut)
{
    if (!validateRequest(request, errorOut)) {
        return false;
    }

    if (request.backend == BackendKind::SdCppVulkan) {
        ZepicaModelManager modelManager(m_config.modelDir);
        const QString modelId = request.modelId.trimmed().isEmpty()
            ? (m_config.defaultModelId.trimmed().isEmpty()
                ? QStringLiteral("illustrious-xl-v2.0")
                : m_config.defaultModelId.trimmed())
            : request.modelId.trimmed();
        QStringList verificationIssues;
        modelManager.verifyModel(modelId, &verificationIssues);
        const ModelCatalogEntry *model = modelManager.findModel(modelId);
        const auto backend = m_backendRegistry.findBackend(QStringLiteral("sdcpp"));
        if (!model || !backend) {
            if (errorOut) *errorOut = QStringLiteral("sdcpp gerçek backend veya model kaydı hazır değil: %1")
                .arg(verificationIssues.join(QStringLiteral("; ")));
            return false;
        }

        const auto sdBackend = std::dynamic_pointer_cast<SdCppBackend>(backend);
        if (sdBackend && sdBackend->probe().state == CapabilityState::Unknown
            && sdBackend->probe().detail.startsWith(QStringLiteral("ProbePending:"))) {
            QEventLoop probeLoop;
            QTimer timeout;
            timeout.setSingleShot(true);
            bool completed = false;
            SdCppProbeSnapshot snapshot;
            sdBackend->refreshProbeAsync([&](const SdCppProbeSnapshot &result) {
                snapshot = result;
                completed = true;
                probeLoop.quit();
            }, &probeLoop);
            QObject::connect(&timeout, &QTimer::timeout, &probeLoop, &QEventLoop::quit);
            timeout.start(15000);
            probeLoop.exec();
            if (!completed) {
                if (errorOut) *errorOut = QStringLiteral("Timeout: stable-diffusion.cpp probe süresi doldu.");
                return false;
            }
            if (snapshot.state != CapabilityState::Available) {
                if (errorOut) *errorOut = snapshot.detail;
                return false;
            }
        }

        GenerationRequest localRequest = request;
        if (localRequest.diagnosticLevel.trimmed().isEmpty() || localRequest.diagnosticLevel == QStringLiteral("normal")) {
            localRequest.diagnosticLevel = m_config.diagnosticLevel;
        }
        localRequest.modelId = modelId;
        LinuxHardwareProbe hwProbe;
        const GenerationExecutionPlan plan = ZepicaResourcePlanner::buildExecutionPlan(
            localRequest, *model, m_backendRegistry, hwProbe.detect(),
            QStringLiteral("sdcpp"), {}, true);
        if (!plan.isValid()) {
            if (errorOut) *errorOut = plan.errorMessage();
            return false;
        }

        const std::atomic_bool cancelRequested{false};
        const BackendExecutionResult backendResult = backend->executePlan(
            plan, localRequest, cancelRequested, [](int) {});
        const QString executionTaskId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        DiagnosticRecord syncDiagnostics = backendResult.diagnostics;
        syncDiagnostics.taskId = executionTaskId;
        QString diagnosticsError;
        const bool diagnosticsPersisted = m_store.saveDiagnosticAtomic(syncDiagnostics, &diagnosticsError);
        if (!backendResult.success) {
            if (errorOut) *errorOut = backendResult.errorMessage;
            return false;
        }

        ZepicaTaskResult taskResult;
        taskResult.taskId = executionTaskId;
        taskResult.finalState = ZepicaTaskState::Succeeded;
        taskResult.isRealModelInference = backendResult.isRealModelInference;
        taskResult.modelComponentsVerified = backendResult.modelComponentsVerified;
        taskResult.inferenceProcessSucceeded = backendResult.inferenceProcessSucceeded;
        taskResult.pngArtifactValid = backendResult.pngArtifactValid;
        taskResult.isTestFixture = backendResult.isTestFixture;
        taskResult.modelId = backendResult.modelId;
        taskResult.modelVersion = backendResult.modelVersion;
        taskResult.artifactSha256 = backendResult.artifactSha256;
        taskResult.evidenceSource = backendResult.evidenceSource;
        taskResult.pngBytes = backendResult.pngBytes;
        taskResult.image = backendResult.image;
        taskResult.diagnostics = backendResult.diagnostics;
        taskResult.diagnostics.taskId = taskResult.taskId;
        taskResult.diagnosticsPersisted = diagnosticsPersisted;
        taskResult.diagnosticsError = diagnosticsError;
        return persistCompletedTaskResult(localRequest, plan, taskResult, outRecord, errorOut);
    }

    const StyleProfile profile = resolveStyleProfile(request.mode, request.profileId);
    const qint64 resolvedSeed = (request.seed >= 0)
        ? request.seed
        : static_cast<qint64>(QRandomGenerator::global()->bounded(1, 2147483647));

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const QString uid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString shortId = uid.left(8);
    const QString stamp = nowUtc.toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString baseName = QStringLiteral("%1_%2_%3_%4")
                                 .arg(stamp, styleModeToString(profile.mode))
                                 .arg(resolvedSeed)
                                 .arg(shortId);

    outRecord = GenerationRecord{};
    outRecord.id = uid;
    outRecord.createdAt = nowUtc.toString(Qt::ISODate);
    outRecord.prompt = request.prompt.trimmed();
    outRecord.effectivePrompt = profile.promptPrefix + QStringLiteral(", ") + outRecord.prompt;
    outRecord.negativePrompt = request.negativePrompt.trimmed().isEmpty()
        ? profile.defaultNegativePrompt
        : (profile.defaultNegativePrompt + QStringLiteral(", ") + request.negativePrompt.trimmed());
    outRecord.mode = profile.mode;
    outRecord.profileId = profile.id;
    outRecord.profileName = profile.displayName;
    outRecord.width = request.width;
    outRecord.height = request.height;
    outRecord.steps = request.steps;
    outRecord.cfgScale = request.cfgScale;
    outRecord.seed = resolvedSeed;
    outRecord.backend = request.backend;
    outRecord.imagePath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".png"));
    outRecord.metadataPath = QDir(m_store.outputsDir()).filePath(baseName + QStringLiteral(".json"));

    const QString envBackendUrl = qEnvironmentVariable("ZEPICA_BACKEND_URL").trimmed();
    const bool isAnchaProd = (qEnvironmentVariable("ZETHROPOL_PROFILE").trimmed().toLower() == QStringLiteral("ancha-prod"));
    const QString prodBackendUrl = isAnchaProd ? qEnvironmentVariable("ANCHA_PROD_ZEPICA_URL").trimmed() : QString();
    const QString targetWorkerUrl = !envBackendUrl.isEmpty()
        ? envBackendUrl
        : (!prodBackendUrl.isEmpty() ? prodBackendUrl : m_config.workerEndpoint.trimmed());
    const bool strict = request.strictMode || m_config.strictMode;

    if (!targetWorkerUrl.isEmpty()) {
        const QJsonObject jobPayload = buildAnchaJobPayload(request, profile, resolvedSeed);
        QImage remoteImg;
        QString bridgeReason;
        if (fetchImageFromWorker(targetWorkerUrl, jobPayload, effectiveWorkerTimeoutMs(), remoteImg, &bridgeReason)) {
            QString sha256;
            if (!m_store.saveImageAtomic(remoteImg, outRecord.imagePath, &sha256, errorOut)) {
                return false;
            }
            outRecord.sha256 = sha256;
            outRecord.status = QStringLiteral("completed");
            outRecord.backendMode = isAnchaProd ? QStringLiteral("ancha-prod-worker") : QStringLiteral("http-worker");
            outRecord.outputKind = QStringLiteral("remote-self-attested");
            outRecord.evidenceSource = QStringLiteral("remote-self-attested");
            outRecord.isLocalPreview = false;
            outRecord.fallbackReason.clear();
            if (!m_store.saveMetadataAtomic(outRecord, errorOut)) {
                return false;
            }
        } else if (strict) {
            outRecord.status = QStringLiteral("failed");
            outRecord.backendMode = isAnchaProd ? QStringLiteral("ancha-prod-worker") : QStringLiteral("http-worker");
            outRecord.outputKind = QStringLiteral("unknown");
            outRecord.evidenceSource = QStringLiteral("unknown");
            outRecord.isLocalPreview = false;
            outRecord.fallbackReason = bridgeReason;
            if (errorOut) *errorOut = bridgeReason;
            return false;
        } else {
            const QImage rendered = renderLocalDevPreview(request, profile, resolvedSeed);
            QString sha256;
            if (!m_store.saveImageAtomic(rendered, outRecord.imagePath, &sha256, errorOut)) {
                return false;
            }
            outRecord.sha256 = sha256;
            outRecord.status = QStringLiteral("completed");
            outRecord.backendMode = QStringLiteral("local-dev-fallback");
            outRecord.outputKind = QStringLiteral("local-preview");
            outRecord.isLocalPreview = true;
            outRecord.fallbackReason = bridgeReason;
            if (!m_store.saveMetadataAtomic(outRecord, errorOut)) {
                return false;
            }
        }
    } else if (request.backend == BackendKind::AnchaRemote) {
        // Explicit ANCHA remote queue contract when no live HTTP worker URL is attached
        outRecord.status = QStringLiteral("queued_ancha");
        outRecord.backendMode = QStringLiteral("ancha-queued");
        outRecord.outputKind = QStringLiteral("queued-remote");
        outRecord.isLocalPreview = false;
        if (!m_store.saveMetadataAtomic(outRecord, errorOut)) {
            return false;
        }
    } else if (strict && m_config.defaultBackend != QStringLiteral("local-dev")) {
        outRecord.status = QStringLiteral("failed");
        outRecord.backendMode = m_config.defaultBackend;
        outRecord.outputKind = QStringLiteral("unknown");
        outRecord.evidenceSource = QStringLiteral("unknown");
        outRecord.isLocalPreview = false;
        outRecord.fallbackReason = QStringLiteral("Strict mode etkin: gerçek model arka ucu (%1) için çalışan işçi yapılandırılmamış.")
                                       .arg(m_config.defaultBackend);
        if (errorOut) *errorOut = outRecord.fallbackReason;
        return false;
    } else {
        const QImage rendered = renderLocalDevPreview(request, profile, resolvedSeed);
        QString sha256;
        if (!m_store.saveImageAtomic(rendered, outRecord.imagePath, &sha256, errorOut)) {
            return false;
        }
        outRecord.sha256 = sha256;
        outRecord.status = QStringLiteral("completed");
        outRecord.backendMode = QStringLiteral("local-dev");
        outRecord.outputKind = QStringLiteral("local-preview");
        outRecord.isLocalPreview = true;
        if (!m_store.saveMetadataAtomic(outRecord, errorOut)) {
            return false;
        }
    }

    QVector<GenerationRecord> history;
    m_store.loadHistory(history);
    history.prepend(outRecord);
    if (!m_store.saveHistory(history, errorOut)) {
        return false;
    }

    if (errorOut) errorOut->clear();
    return true;
}

bool ZepicaEngine::executeAnchaEnvelope(const QJsonObject &envelope,
                                        GenerationRecord &outRecord,
                                        QJsonObject *anchaResultOut,
                                        QString *errorOut)
{
    const QString schema = envelope.value(QStringLiteral("schema")).toString().trimmed();
    const QString subsystem = envelope.value(QStringLiteral("subsystem")).toString().trimmed().toUpper();
    if (schema != QStringLiteral("zethropol.zepica.ancha-job.v1") || subsystem != QStringLiteral("ZEPICA")) {
        if (errorOut) {
            *errorOut = QStringLiteral("Geçersiz ZEPICA ANCHA iş paketi şeması veya alt sistemi.");
        }
        return false;
    }

    const QJsonObject params = envelope.value(QStringLiteral("parameters")).toObject();
    if (params.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("ZEPICA ANCHA iş paketinde parameters alanı boş olamaz.");
        return false;
    }

    bool modeOk = false;
    const QString rawMode = params.value(QStringLiteral("styleMode")).toString(QStringLiteral("anime"));
    const StyleMode mode = styleModeFromString(rawMode, &modeOk);
    if (!modeOk) {
        if (errorOut) *errorOut = QStringLiteral("Desteklenmeyen ZEPICA stil modu: %1").arg(rawMode);
        return false;
    }

    GenerationRequest req;
    req.prompt = params.value(QStringLiteral("prompt")).toString();
    req.negativePrompt = params.value(QStringLiteral("negativePrompt")).toString();
    req.mode = mode;
    req.profileId = params.value(QStringLiteral("profileId")).toString();
    req.width = params.value(QStringLiteral("width")).toInt(768);
    req.height = params.value(QStringLiteral("height")).toInt(mode == StyleMode::Photorealistic ? 768 : 512);
    req.steps = params.value(QStringLiteral("steps")).toInt(mode == StyleMode::Photorealistic ? 36 : 28);
    req.cfgScale = params.value(QStringLiteral("cfgScale")).toDouble(mode == StyleMode::Photorealistic ? 5.5 : 7.0);
    req.seed = static_cast<qint64>(params.value(QStringLiteral("seed")).toDouble(-1));
    req.backend = BackendKind::LocalDev;

    if (!generate(req, outRecord, errorOut)) {
        return false;
    }

    if (anchaResultOut) {
        *anchaResultOut = QJsonObject{
            {QStringLiteral("schema"), schema},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("artifactType"), QStringLiteral("image/png")},
            {QStringLiteral("id"), outRecord.id},
            {QStringLiteral("mode"), styleModeToString(outRecord.mode)},
            {QStringLiteral("modeLabel"), styleModeLabelTr(outRecord.mode)},
            {QStringLiteral("profileId"), outRecord.profileId},
            {QStringLiteral("profileName"), outRecord.profileName},
            {QStringLiteral("width"), outRecord.width},
            {QStringLiteral("height"), outRecord.height},
            {QStringLiteral("seed"), outRecord.seed},
            {QStringLiteral("imagePath"), outRecord.imagePath},
            {QStringLiteral("metadataPath"), outRecord.metadataPath},
            {QStringLiteral("sha256"), outRecord.sha256},
            {QStringLiteral("backendMode"), outRecord.backendMode},
            {QStringLiteral("outputKind"), outRecord.outputKind},
            {QStringLiteral("isLocalPreview"), outRecord.isLocalPreview},
            {QStringLiteral("fallbackReason"), outRecord.fallbackReason},
            {QStringLiteral("status"), outRecord.status}
        };
    }
    return true;
}

} // namespace zethropol::zepica
