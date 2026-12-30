#include "ZepicaPipelineRouter.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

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
            QStringLiteral("flux1-schnell"),
            QStringLiteral("juggernaut-xl-ragnarok"),
            QStringLiteral("flux-kontext-dev-gguf"),
            QStringLiteral("flux2-klein-4b"),
            QStringLiteral("qwen-image"),
            QStringLiteral("illustrious-xl-v2.0")
        };
    case PipelineIntent::ReferenceEdit:
    case PipelineIntent::InpaintEdit:
        return {
            QStringLiteral("flux-kontext-dev-gguf"),
            QStringLiteral("flux1-schnell"),
            QStringLiteral("juggernaut-xl-ragnarok"),
            QStringLiteral("flux2-klein-4b"),
            QStringLiteral("illustrious-xl-v2.0")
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
    if (hasInit) {
        return PipelineIntent::ReferenceEdit;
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
    case PipelineIntent::Logo3DBrand: {
        const QString promptLower = req.prompt.trimmed().toLower();
        const bool wantsFlat2DVector = containsAnyKeyword(promptLower, {
            QStringLiteral("flat"), QStringLiteral("2d"), QStringLiteral("vector"),
            QStringLiteral("vektör"), QStringLiteral("vektor"), QStringLiteral("comic"),
            QStringLiteral("mascot"), QStringLiteral("maskot"), QStringLiteral("ink outline"),
            QStringLiteral("cel shading")
        });
        const bool explicitlyWants3D = containsAnyKeyword(promptLower, {
            QStringLiteral("3d"), QStringLiteral("krom"), QStringLiteral("chrome"),
            QStringLiteral("glass"), QStringLiteral("cam")
        });
        if (wantsFlat2DVector && !explicitlyWants3D) {
            plan.recommendedMode = StyleMode::Anime;
            plan.recommendedProfileId = QStringLiteral("anime-vector-logo");
        } else {
            plan.recommendedMode = StyleMode::Photorealistic;
            plan.recommendedProfileId = QStringLiteral("photo-logo-3d");
        }
        break;
    }
    case PipelineIntent::Photorealistic:
        plan.recommendedMode = StyleMode::Photorealistic;
        plan.recommendedProfileId = QStringLiteral("photo-studio");
        break;
    case PipelineIntent::ReferenceEdit:
    case PipelineIntent::InpaintEdit: {
        const bool isCenterMaskOrLogo =
            req.maskImagePath.contains(QStringLiteral("center_circle_mask_"), Qt::CaseInsensitive)
            || req.prompt.contains(QStringLiteral("logo"), Qt::CaseInsensitive)
            || req.prompt.contains(QStringLiteral("sembol"), Qt::CaseInsensitive)
            || req.prompt.contains(QStringLiteral("ikon"), Qt::CaseInsensitive)
            || req.prompt.contains(QStringLiteral("amblem"), Qt::CaseInsensitive);
        if (isCenterMaskOrLogo) {
            plan.recommendedMode = StyleMode::Photorealistic;
            plan.recommendedProfileId = QStringLiteral("photo-logo-3d");
        } else {
            plan.recommendedMode = req.mode;
            plan.recommendedProfileId = req.profileId.trimmed().isEmpty()
                ? (req.mode == StyleMode::Photorealistic ? QStringLiteral("photo-logo-3d") : QStringLiteral("anime-cel"))
                : req.profileId.trimmed();
        }
        break;
    }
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
        || (plan.intent == PipelineIntent::ReferenceEdit
            && plan.recommendedProfileId == QStringLiteral("photo-logo-3d"))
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

bool ZepicaPipelineRouter::looksLikeTurkish(const QString &text)
{
    for (const QChar ch : text) {
        if (ch == QChar(0x00E7) || ch == QChar(0x00C7) // ç Ç
            || ch == QChar(0x011F) || ch == QChar(0x011E) // ğ Ğ
            || ch == QChar(0x0131) || ch == QChar(0x0130) // ı İ
            || ch == QChar(0x00F6) || ch == QChar(0x00D6) // ö Ö
            || ch == QChar(0x015F) || ch == QChar(0x015E) // ş Ş
            || ch == QChar(0x00FC) || ch == QChar(0x00DC)) { // ü Ü
            return true;
        }
    }
    const QString lower = QLatin1Char(' ') + text.toLower() + QLatin1Char(' ');
    static const QStringList kTrWords = {
        QStringLiteral(" ve "), QStringLiteral(" ile "), QStringLiteral(" bir "),
        QStringLiteral(" merkezinde "), QStringLiteral(" ortasinda "), QStringLiteral(" tarzinda "),
        QStringLiteral(" yemek "), QStringLiteral(" kitap "), QStringLiteral(" sapka "),
        QStringLiteral(" kedi "), QStringLiteral(" kopek "), QStringLiteral(" cicek "),
        QStringLiteral(" bitki "), QStringLiteral(" bahce "), QStringLiteral(" telefon "),
        QStringLiteral(" ekran "), QStringLiteral(" hava "), QStringLiteral(" gece ")
    };
    return containsAnyKeyword(lower, kTrWords);
}

QString ZepicaPipelineRouter::translateTurkishOfflineFallback(const QString &text)
{
    QString out = text;
    static const QVector<QPair<QString, QString>> kGlossary = {
        {QStringLiteral("aşçı şapkası"), QStringLiteral("chef hat")},
        {QStringLiteral("asci sapkasi"), QStringLiteral("chef hat")},
        {QStringLiteral("yemek kitabı"), QStringLiteral("open recipe book")},
        {QStringLiteral("yemek kitabi"), QStringLiteral("open recipe book")},
        {QStringLiteral("yemek tarifleri"), QStringLiteral("recipe book")},
        {QStringLiteral("uygulama logosu"), QStringLiteral("app icon logo")},
        {QStringLiteral("ekran merceği"), QStringLiteral("magnifying glass lens")},
        {QStringLiteral("hızlı hesap"), QStringLiteral("modern calculator")},
        {QStringLiteral("merkezinde"), QStringLiteral("in the center")},
        {QStringLiteral("ortasında"), QStringLiteral("in the center")},
        {QStringLiteral("tarzında"), QStringLiteral("style")},
        {QStringLiteral("metalik"), QStringLiteral("metallic chrome")},
        {QStringLiteral("ışıklı"), QStringLiteral("glowing")},
        {QStringLiteral("şeffaf"), QStringLiteral("transparent")},
        {QStringLiteral("arka plan"), QStringLiteral("background")},
        {QStringLiteral("dairesel"), QStringLiteral("circular")},
        {QStringLiteral("yuvarlak"), QStringLiteral("circular")},
        {QStringLiteral("kalkan"), QStringLiteral("shield")},
        {QStringLiteral("kilit"), QStringLiteral("padlock")},
        {QStringLiteral("büyüteç"), QStringLiteral("magnifying glass")},
        {QStringLiteral("telefon"), QStringLiteral("smartphone")},
        {QStringLiteral("köprü"), QStringLiteral("bridge")},
        {QStringLiteral("sohbet"), QStringLiteral("chat bubble")},
        {QStringLiteral("robot"), QStringLiteral("futuristic AI robot")},
        {QStringLiteral("kedi"), QStringLiteral("cat")},
        {QStringLiteral("köpek"), QStringLiteral("dog")},
        {QStringLiteral("pati"), QStringLiteral("paw print")},
        {QStringLiteral("bitki"), QStringLiteral("green plant leaf")},
        {QStringLiteral("yaprak"), QStringLiteral("leaf")},
        {QStringLiteral("çiçek"), QStringLiteral("flower")},
        {QStringLiteral("müzik"), QStringLiteral("music note")},
        {QStringLiteral("hava durumu"), QStringLiteral("weather sun and cloud")},
        {QStringLiteral("uçak"), QStringLiteral("airplane")},
        {QStringLiteral("radar"), QStringLiteral("radar")},
        {QStringLiteral("gece"), QStringLiteral("night")},
        {QStringLiteral("şehir"), QStringLiteral("city")},
        {QStringLiteral(" ve "), QStringLiteral(" and ")},
        {QStringLiteral(" ile "), QStringLiteral(" with ")}
    };
    for (const auto &entry : kGlossary) {
        out.replace(entry.first, entry.second, Qt::CaseInsensitive);
    }
    return out.simplified();
}

QString ZepicaPipelineRouter::translatePromptForClip(const QString &prompt, bool allowNetwork)
{
    auto refineForVisualModels = [](QString text) -> QString {
        // Strip literal "ZCI" style phrases so text-capable models (e.g. FLUX T5-XXL)
        // don't render the letters "ZCI" inside the emblem when the user asked for the visual style.
        static const QRegularExpression kZciStyleRx(
            QStringLiteral("\\b(?:in\\s+the\\s+)?zci[\\s-]*(?:style|tarz[ıi]nda|tarz[ıi])\\b"),
            QRegularExpression::CaseInsensitiveOption);
        text.replace(kZciStyleRx, QStringLiteral("Orbit Chrome futuristic circular metallic emblem style"));

        // Make "cookbook" / "recipe book" visually unambiguous so models draw an open book instead of a pot.
        static const QRegularExpression kCookbookRx(
            QStringLiteral("\\b(?:open\\s+)?(?:cook\\s*book|recipe\\s+book)\\b(?!\\s+with\\s+visible\\s+pages)"),
            QRegularExpression::CaseInsensitiveOption);
        text.replace(kCookbookRx, QStringLiteral("open recipe book with visible pages"));

        return text.simplified();
    };

    const QString trimmed = prompt.trimmed();
    if (trimmed.isEmpty()) {
        return trimmed;
    }
    if (!looksLikeTurkish(trimmed)) {
        return refineForVisualModels(trimmed);
    }

    if (allowNetwork) {
        QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
        q.addQueryItem(QStringLiteral("sl"), QStringLiteral("tr"));
        q.addQueryItem(QStringLiteral("tl"), QStringLiteral("en"));
        q.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
        q.addQueryItem(QStringLiteral("q"), trimmed);
        url.setQuery(q);

        QNetworkAccessManager nam;
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolZepica/0.1"));
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QNetworkReply *reply = nam.get(req);
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QObject::connect(&timer, &QTimer::timeout, reply, &QNetworkReply::abort);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(2500);
        loop.exec();
        timer.stop();

        if (reply->error() == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            reply->deleteLater();
            if (doc.isArray() && !doc.array().isEmpty() && doc.array().at(0).isArray()) {
                QStringList parts;
                for (const QJsonValue &seg : doc.array().at(0).toArray()) {
                    if (seg.isArray() && !seg.toArray().isEmpty()) {
                        const QString piece = seg.toArray().at(0).toString().trimmed();
                        if (!piece.isEmpty()) {
                            parts << piece;
                        }
                    }
                }
                const QString translated = parts.join(QLatin1Char(' ')).simplified();
                if (!translated.isEmpty()) {
                    return refineForVisualModels(translated);
                }
            }
        } else {
            reply->deleteLater();
        }
    }

    return refineForVisualModels(translateTurkishOfflineFallback(trimmed));
}

} // namespace zethropol::zepica
