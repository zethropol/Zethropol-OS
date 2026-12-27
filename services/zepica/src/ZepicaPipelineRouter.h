#pragma once

#include "ZepicaModelManager.h"
#include "ZepicaTypes.h"

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

namespace zethropol::zepica {

enum class PipelineIntent {
    Logo3DBrand = 0,
    AnimeIllustration = 1,
    Photorealistic = 2,
    ReferenceEdit = 3,
    InpaintEdit = 4
};

struct PipelineRoutePlan {
    PipelineIntent intent = PipelineIntent::AnimeIllustration;
    QString intentId;
    QString intentLabelTr;
    QString selectedModelId;
    QString selectedModelDisplayName;
    QString recommendedProfileId;
    StyleMode recommendedMode = StyleMode::Anime;
    QStringList pipelineStages;
    bool autoRouted = true;
    bool modelInstalledAndReady = false;
    bool usedFallbackModel = false;
    bool upscalerReady = false;
    QString selectionReason;

    QJsonObject toJson() const;
    QVariantMap toVariantMap() const;
};

class ZepicaPipelineRouter {
public:
    static QString intentToString(PipelineIntent intent);
    static QString intentLabelTr(PipelineIntent intent);
    static PipelineIntent detectIntent(const GenerationRequest &req);
    static PipelineRoutePlan route(const GenerationRequest &req,
                                   const QVector<ModelCatalogEntry> &catalog);
    static bool looksLikeTurkish(const QString &text);
    static QString translateTurkishOfflineFallback(const QString &text);
    static QString translatePromptForClip(const QString &prompt, bool allowNetwork = true);
};

} // namespace zethropol::zepica
