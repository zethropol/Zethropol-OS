#include "ZepicaPipelineRouter.h"

#include <QJsonArray>

namespace zethropol::zepica {

namespace {

bool containsAnyKeyword(const QString &haystackLower, const QStringList &keywords)
{
    for (const QString &kw : keywords) {
        if (haystackLower.contains(kw)) {
            return true;
        }
    }
    return false;
}

bool isEntryReady(const ModelCatalogEntry &entry)
{
    return entry.installationStatus == ModelInstallationStatus::Ready;
}

bool isEntryInstalledOnDisk(const ModelCatalogEntry &entry)
{
    return entry.installationStatus == ModelInstallationStatus::Ready
        || entry.installationStatus == ModelInstallationStatus::LicenseUnverified;
}

bool isGeneratorModel(const ModelCatalogEntry &entry)
{
    return entry.modelFamily.compare(QStringLiteral("upscaler"), Qt::CaseInsensitive) != 0
        && !entry.supportedTaskTypes.contains(QStringLiteral("upscale"));
}

const ModelCatalogEntry *findById(const QVector<ModelCatalogEntry> &catalog, const QString &modelId)
{
    for (const ModelCatalogEntry &entry : catalog) {
        if (entry.modelId == modelId) {
            return &entry;
        }
    }
    return nullptr;
}

QStringList preferredModelsForIntent(PipelineIntent intent)
{
    switch (intent) {
    case PipelineIntent::Logo3DBrand:
        return {
            QStringLiteral("juggernaut-xl-ragnarok"),
            QStringLiteral("flux-kontext-dev-gguf"),
            QStringLiteral("flux1-schnell"),
            QStringLiteral("flux2-klein-4b"),
            QStringLiteral("qwen-image"),
            QStringLiteral("illustrious-xl-v2.0")
        };
    case PipelineIntent::ReferenceEdit:
    case PipelineIntent::InpaintEdit:
        return {
            QStringLiteral("flux-kontext-dev-gguf"),
            QStringLiteral("juggernaut-xl-ragnarok"),
            QStringLiteral("flux2-klein-4b"),
            QStringLiteral("illustrious-xl-v2.0"),
            QStringLiteral("flux1-schnell")
        };
    case PipelineIntent::Photorealistic:
        return {
            QStringLiteral("juggernaut-xl-ragnarok"),
            QStringLiteral("flux1-schnell"),
            QStringLiteral("flux2-klein-4b"),
            QStringLiteral("qwen-image"),
            QStringLiteral("illustrious-xl-v2.0")
        };
    case PipelineIntent::AnimeIllustration:
        return {
            QStringLiteral("illustrious-xl-v2.0"),
            QStringLiteral("animagine-xl-4.0"),
            QStringLiteral("juggernaut-xl-ragnarok"),
            QStringLiteral("flux2-klein-4b")
        };
    }
    return {QStringLiteral("illustrious-xl-v2.0")};
}

} // namespace

QJsonObject PipelineRoutePlan::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("intent"), intentId);
    obj.insert(QStringLiteral("intentLabelTr"), intentLabelTr);
    obj.insert(QStringLiteral("selectedModelId"), selectedModelId);
    obj.insert(QStringLiteral("selectedModelDisplayName"), selectedModelDisplayName);
    obj.insert(QStringLiteral("recommendedProfileId"), recommendedProfileId);
    obj.insert(QStringLiteral("recommendedMode"), styleModeToString(recommendedMode));
    obj.insert(QStringLiteral("pipelineStages"), QJsonArray::fromStringList(pipelineStages));
    obj.insert(QStringLiteral("autoRouted"), autoRouted);
    obj.insert(QStringLiteral("modelInstalledAndReady"), modelInstalledAndReady);
    obj.insert(QStringLiteral("usedFallbackModel"), usedFallbackModel);
    obj.insert(QStringLiteral("upscalerReady"), upscalerReady);
    obj.insert(QStringLiteral("selectionReason"), selectionReason);
    return obj;
}

QVariantMap PipelineRoutePlan::toVariantMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("intent"), intentId);
    m.insert(QStringLiteral("intentLabelTr"), intentLabelTr);
    m.insert(QStringLiteral("selectedModelId"), selectedModelId);
    m.insert(QStringLiteral("selectedModelDisplayName"), selectedModelDisplayName);
    m.insert(QStringLiteral("recommendedProfileId"), recommendedProfileId);
    m.insert(QStringLiteral("recommendedMode"), styleModeToString(recommendedMode));
    m.insert(QStringLiteral("pipelineStages"), pipelineStages);
    m.insert(QStringLiteral("autoRouted"), autoRouted);
    m.insert(QStringLiteral("modelInstalledAndReady"), modelInstalledAndReady);
    m.insert(QStringLiteral("usedFallbackModel"), usedFallbackModel);
    m.insert(QStringLiteral("upscalerReady"), upscalerReady);
    m.insert(QStringLiteral("selectionReason"), selectionReason);
    return m;
}

QString ZepicaPipelineRouter::intentToString(PipelineIntent intent)
{
    switch (intent) {
    case PipelineIntent::Logo3DBrand: return QStringLiteral("logo_3d");
    case PipelineIntent::AnimeIllustration: return QStringLiteral("anime");
    case PipelineIntent::Photorealistic: return QStringLiteral("photorealistic");
    case PipelineIntent::ReferenceEdit: return QStringLiteral("reference_edit");
    case PipelineIntent::InpaintEdit: return QStringLiteral("inpaint");
    }
    return QStringLiteral("anime");
}

QString ZepicaPipelineRouter::intentLabelTr(PipelineIntent intent)
{
    switch (intent) {
    case PipelineIntent::Logo3DBrand: return QStringLiteral("3D Logo & Marka");
    case PipelineIntent::AnimeIllustration: return QStringLiteral("Anime & İllüstrasyon");
    case PipelineIntent::Photorealistic: return QStringLiteral("Fotogerçekçi");
    case PipelineIntent::ReferenceEdit: return QStringLiteral("Referanslı Düzenleme");
    case PipelineIntent::InpaintEdit: return QStringLiteral("Maskeli Düzenleme (Inpaint)");
    }
    return QStringLiteral("Anime & İllüstrasyon");
}

PipelineIntent ZepicaPipelineRouter::detectIntent(const GenerationRequest &req)
{
    const QString lower = req.prompt.trimmed().toLower();
    const bool hasInit = !req.initImagePath.trimmed().isEmpty();
    const bool hasMask = !req.maskImagePath.trimmed().isEmpty();

    if (hasMask) {
        return PipelineIntent::InpaintEdit;
    }

    static const QStringList kLogoKeywords = {
        QStringLiteral("logo"), QStringLiteral("ikon"), QStringLiteral("icon"),
        QStringLiteral("amblem"), QStringLiteral("emblem"), QStringLiteral("rozet"),
        QStringLiteral("badge"), QStringLiteral("zci"), QStringLiteral("krom"),
        QStringLiteral("chrome"), QStringLiteral("metalik"), QStringLiteral("metallic"),
        QStringLiteral("3d logo"), QStringLiteral("app icon"), QStringLiteral("uygulama logosu")
    };
    static const QStringList kAnimeKeywords = {
        QStringLiteral("anime"), QStringLiteral("manga"), QStringLiteral("cel shading"),
        QStringLiteral("waifu"), QStringLiteral("chibi"), QStringLiteral("ghibli"),
        QStringLiteral("illüstrasyon"), QStringLiteral("illustrasyon"), QStringLiteral("illustration"),
        QStringLiteral("çizim"), QStringLiteral("cizim")
    };
    static const QStringList kPhotoKeywords = {
        QStringLiteral("fotoğraf"), QStringLiteral("fotograf"), QStringLiteral("photo"),
        QStringLiteral("photorealistic"), QStringLiteral("gerçekçi"), QStringLiteral("gercekci"),
        QStringLiteral("kamera"), QStringLiteral("85mm"), QStringLiteral("35mm"),
        QStringLiteral("portre"), QStringLiteral("portrait"), QStringLiteral("mimari"),
        QStringLiteral("sinematik fotoğraf"), QStringLiteral("raw")
    };

    if (containsAnyKeyword(lower, kLogoKeywords)) {
        return PipelineIntent::Logo3DBrand;
    }
    if (hasInit) {
        return PipelineIntent::ReferenceEdit;
    }
    if (containsAnyKeyword(lower, kAnimeKeywords)) {
        return PipelineIntent::AnimeIllustration;
    }
    if (containsAnyKeyword(lower, kPhotoKeywords)) {
        return PipelineIntent::Photorealistic;
    }
    return req.mode == StyleMode::Photorealistic
        ? PipelineIntent::Photorealistic
        : PipelineIntent::AnimeIllustration;
}

PipelineRoutePlan ZepicaPipelineRouter::route(const GenerationRequest &req,
                                              const QVector<ModelCatalogEntry> &catalog)
{
    PipelineRoutePlan plan;
    plan.intent = detectIntent(req);
    plan.intentId = intentToString(plan.intent);
    plan.intentLabelTr = intentLabelTr(plan.intent);
    plan.autoRouted = true;

    switch (plan.intent) {
    case PipelineIntent::Logo3DBrand:
        plan.recommendedMode = StyleMode::Photorealistic;
        plan.recommendedProfileId = QStringLiteral("photo-logo-3d");
        break;
    case PipelineIntent::Photorealistic:
        plan.recommendedMode = StyleMode::Photorealistic;
        plan.recommendedProfileId = QStringLiteral("photo-studio");
        break;
    case PipelineIntent::ReferenceEdit:
    case PipelineIntent::InpaintEdit:
        plan.recommendedMode = req.mode;
        plan.recommendedProfileId = req.profileId.trimmed().isEmpty()
            ? (req.mode == StyleMode::Photorealistic ? QStringLiteral("photo-logo-3d") : QStringLiteral("anime-cel"))
            : req.profileId.trimmed();
        break;
    case PipelineIntent::AnimeIllustration:
        plan.recommendedMode = StyleMode::Anime;
        plan.recommendedProfileId = QStringLiteral("anime-cel");
        break;
    }

    const QStringList priority = preferredModelsForIntent(plan.intent);
    const QString primaryCandidateId = priority.isEmpty() ? QString() : priority.first();

    const ModelCatalogEntry *chosen = nullptr;
    // Pass 1: Prefer installed & verified (Ready) model in priority order
    for (const QString &id : priority) {
        const ModelCatalogEntry *e = findById(catalog, id);
        if (e && isGeneratorModel(*e) && isEntryReady(*e)) {
            chosen = e;
            break;
        }
    }
    // Pass 2: Any other Ready generator model in catalog
    if (!chosen) {
        for (const ModelCatalogEntry &e : catalog) {
            if (isGeneratorModel(e) && isEntryReady(e)) {
                chosen = &e;
                break;
            }
        }
    }
    // Pass 3: Installed on disk (even if license pending review) in priority order
    if (!chosen) {
        for (const QString &id : priority) {
            const ModelCatalogEntry *e = findById(catalog, id);
            if (e && isGeneratorModel(*e) && isEntryInstalledOnDisk(*e)) {
                chosen = e;
                break;
            }
        }
    }
    // Pass 4: Best catalog candidate (for remote ANCHA dispatch or pre-install preview)
    if (!chosen) {
        for (const QString &id : priority) {
            const ModelCatalogEntry *e = findById(catalog, id);
            if (e && isGeneratorModel(*e)) {
                chosen = e;
                break;
            }
        }
    }
    if (!chosen && !catalog.isEmpty()) {
        for (const ModelCatalogEntry &e : catalog) {
            if (isGeneratorModel(e)) {
                chosen = &e;
                break;
            }
        }
    }

    if (chosen) {
        plan.selectedModelId = chosen->modelId;
        plan.selectedModelDisplayName = chosen->displayName;
        plan.modelInstalledAndReady = isEntryReady(*chosen);
        plan.usedFallbackModel = (!primaryCandidateId.isEmpty() && chosen->modelId != primaryCandidateId);
    }

    // Check upscaler availability
    if (const ModelCatalogEntry *upscaler = findById(catalog, QStringLiteral("realesrgan-x4plus"))) {
        plan.upscalerReady = isEntryReady(*upscaler);
    }

    // Compose multi-stage pipeline plan
    if (!req.maskImagePath.trimmed().isEmpty()) {
        plan.pipelineStages << QStringLiteral("inpaint");
    } else if (!req.initImagePath.trimmed().isEmpty()) {
        plan.pipelineStages << QStringLiteral("img2img");
    } else {
        plan.pipelineStages << QStringLiteral("txt2img");
    }

    const QString lower = req.prompt.trimmed().toLower();
    const bool wantsUpscale = (plan.intent == PipelineIntent::Logo3DBrand)
        || containsAnyKeyword(lower, {QStringLiteral("4k"), QStringLiteral("upscale"),
                                      QStringLiteral("yüksek çözünürlük"), QStringLiteral("yuksek cozunurluk"),
                                      QStringLiteral("ultra hd")});
    if (wantsUpscale) {
        plan.pipelineStages << QStringLiteral("upscale");
    }

    const bool wantsTransparent = (plan.intent == PipelineIntent::Logo3DBrand)
        || containsAnyKeyword(lower, {QStringLiteral("şeffaf"), QStringLiteral("seffaf"),
                                      QStringLiteral("transparent"), QStringLiteral("arka plansız"),
                                      QStringLiteral("png")});
    if (wantsTransparent) {
        plan.pipelineStages << QStringLiteral("bg_remove");
    }

    if (plan.selectedModelId.isEmpty()) {
        plan.selectionReason = QStringLiteral("Katalogda uygun üretim modeli bulunamadı.");
    } else if (plan.usedFallbackModel && plan.modelInstalledAndReady) {
        plan.selectionReason = QStringLiteral("%1 niyeti algılandı; birincil model kurulu olmadığı için kurulu %2 otomatik seçildi.")
                                   .arg(plan.intentLabelTr, plan.selectedModelDisplayName);
    } else if (plan.modelInstalledAndReady) {
        plan.selectionReason = QStringLiteral("%1 niyeti için kurulu %2 otomatik seçildi (%3).")
                                   .arg(plan.intentLabelTr, plan.selectedModelDisplayName, plan.pipelineStages.join(QStringLiteral(" → ")));
    } else {
        plan.selectionReason = QStringLiteral("%1 niyeti için önerilen model: %2 (yerel kurulum bekleniyor veya ANCHA üzerinden çalıştırılabilir).")
                                   .arg(plan.intentLabelTr, plan.selectedModelDisplayName);
    }

    return plan;
}

} // namespace zethropol::zepica
