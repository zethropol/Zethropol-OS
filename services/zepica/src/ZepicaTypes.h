#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace zethropol::zepica {

enum class StyleMode {
    Anime = 0,
    Photorealistic = 1
};

enum class BackendKind {
    LocalDev = 0,
    AnchaRemote = 1,
    SdCppVulkan = 2
};

struct StyleProfile {
    QString id;
    QString displayName;
    StyleMode mode = StyleMode::Anime;
    QString description;
    QString promptPrefix;
    QString defaultNegativePrompt;
    int recommendedSteps = 28;
    double recommendedCfg = 7.0;
    int defaultWidth = 768;
    int defaultHeight = 512;
};

struct GenerationRequest {
    QString prompt;
    QString negativePrompt;
    StyleMode mode = StyleMode::Anime;
    QString profileId;
    int width = 768;
    int height = 512;
    int steps = 28;
    double cfgScale = 7.0;
    qint64 seed = -1; // -1 => auto-generated
    BackendKind backend = BackendKind::LocalDev;
    QString anchaEndpoint;
    QString modelId;
    bool strictMode = false;
    QString diagnosticLevel = QStringLiteral("normal");
    QString initImagePath;
    QString maskImagePath;
    double strength = 0.75;
    bool autoRouted = false;
    QString pipelineIntent;
    QStringList pipelineStages;
};

struct GenerationRecord {
    QString id;
    QString createdAt;
    QString prompt;
    QString effectivePrompt;
    QString negativePrompt;
    StyleMode mode = StyleMode::Anime;
    QString profileId;
    QString profileName;
    int width = 768;
    int height = 512;
    int steps = 28;
    double cfgScale = 7.0;
    qint64 seed = 0;
    BackendKind backend = BackendKind::LocalDev;
    QString backendMode = QStringLiteral("local-dev");
    QString outputKind = QStringLiteral("local-preview"); // "real-model", "remote-self-attested", "test-fixture", "local-preview", "queued-remote", "unknown"
    bool isLocalPreview = true;
    QString modelId;
    QString modelVersion;
    QString evidenceSource; // "local-verified", "remote-self-attested", "test-fixture", "unknown"
    QString fallbackReason;
    QString imagePath;
    QString metadataPath;
    QString diagnosticsPath;
    bool diagnosticsPersisted = false;
    QString diagnosticsError;
    QString sha256;
    QString status; // "completed", "queued_ancha", "failed"
};

QString styleModeToString(StyleMode mode);
StyleMode styleModeFromString(const QString &value, bool *ok = nullptr);
QString styleModeLabelTr(StyleMode mode);

QString backendKindToString(BackendKind kind);
BackendKind backendKindFromString(const QString &value, bool *ok = nullptr);

QVector<StyleProfile> builtinStyleProfiles();
StyleProfile resolveStyleProfile(StyleMode mode, const QString &profileId);

bool validateRequest(const GenerationRequest &req, QString *errorOut);
QJsonObject buildAnchaJobPayload(const GenerationRequest &req,
                                 const StyleProfile &profile,
                                 qint64 resolvedSeed);

} // namespace zethropol::zepica
