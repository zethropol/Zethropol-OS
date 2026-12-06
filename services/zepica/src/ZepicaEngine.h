#pragma once

#include "ZepicaAsyncRunner.h"
#include "ZepicaBackendRegistry.h"
#include "ZepicaConfig.h"
#include "ZepicaResourcePlanner.h"
#include "ZepicaStore.h"
#include "ZepicaTypes.h"

#include <QImage>
#include <QSet>
#include <QString>

#include <memory>

namespace zethropol::zepica {

class HttpEndpointQuarantineState;

class ZepicaEngine {
public:
    explicit ZepicaEngine(const QString &baseDataDir = QString());
    ~ZepicaEngine();

    ZepicaStore &store();
    const ZepicaStore &store() const;

    const ZepicaConfig &config() const;
    void setConfig(const ZepicaConfig &config);
    int effectiveWorkerTimeoutMs() const;
    int effectiveInferenceTimeoutMs() const;

    ZepicaBackendRegistry &backendRegistry();
    const ZepicaBackendRegistry &backendRegistry() const;
    ZepicaAsyncRunner &asyncRunner();

    // Registers an HttpWorkerBackend adapter in backendRegistry() without altering existing generate() behavior.
    void registerHttpWorkerBackend(const QString &endpointUrl,
                                   int timeoutMs = 0,
                                   bool strictMode = false);

    // Registers a local SdCppBackend adapter in backendRegistry().
    void registerSdCppBackend(const QString &modelsDir = QString(),
                              const QString &executablePathOverride = QString(),
                              bool strictMode = false,
                              const QVector<ModelCatalogEntry> &catalog = {});

    // Persists a validated async task PNG output into ZepicaStore atomically (PNG + metadata JSON + history).
    bool persistCompletedTaskResult(const GenerationRequest &request,
                                    const GenerationExecutionPlan &plan,
                                    const ZepicaTaskResult &taskResult,
                                    GenerationRecord &outRecord,
                                    QString *errorOut = nullptr);

    // Builds an immutable execution plan and submits it to ZepicaAsyncRunner without blocking.
    QString submitAsyncGeneration(const GenerationRequest &request,
                                  const ModelCatalogEntry &model,
                                  const HardwareProfile &hardware,
                                  const QString &preferredBackendId = QString(),
                                  const PersistentDevicePreference &preferredDevice = {},
                                  bool allowCpuFallback = false,
                                  int timeoutMs = 0,
                                  QString *errorOut = nullptr);

    bool generate(const GenerationRequest &request,
                  GenerationRecord &outRecord,
                  QString *errorOut = nullptr);

    bool executeAnchaEnvelope(const QJsonObject &envelope,
                              GenerationRecord &outRecord,
                              QJsonObject *anchaResultOut = nullptr,
                              QString *errorOut = nullptr);

    static QImage renderLocalDevPreview(const GenerationRequest &request,
                                        const StyleProfile &profile,
                                        qint64 resolvedSeed);

private:
    ZepicaStore m_store;
    ZepicaConfig m_config;
    ZepicaBackendRegistry m_backendRegistry;
    std::shared_ptr<HttpEndpointQuarantineState> m_httpQuarantineState;
    std::unique_ptr<ZepicaAsyncRunner> m_asyncRunner;
};

} // namespace zethropol::zepica
