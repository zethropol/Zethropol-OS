#include "ZepicaTypes.h"

#include <QDateTime>
#include <QJsonArray>
#include <QUrl>

namespace zethropol::zepica {

QString styleModeToString(StyleMode mode)
{
    return mode == StyleMode::Photorealistic
        ? QStringLiteral("photorealistic")
        : QStringLiteral("anime");
}

StyleMode styleModeFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("anime")) {
        if (ok) *ok = true;
        return StyleMode::Anime;
    }
    if (v == QStringLiteral("photorealistic") || v == QStringLiteral("photo")
        || v == QStringLiteral("fotogerçekçi") || v == QStringLiteral("fotogercekci")) {
        if (ok) *ok = true;
        return StyleMode::Photorealistic;
    }
    if (ok) *ok = false;
    return StyleMode::Anime;
}

QString styleModeLabelTr(StyleMode mode)
{
    return mode == StyleMode::Photorealistic
        ? QStringLiteral("Fotogerçekçi")
        : QStringLiteral("Anime");
}

QString backendKindToString(BackendKind kind)
{
    if (kind == BackendKind::AnchaRemote) return QStringLiteral("ancha-remote");
    if (kind == BackendKind::SdCppVulkan) return QStringLiteral("sdcpp-vulkan");
    return QStringLiteral("local-dev");
}

BackendKind backendKindFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("local-dev") || v == QStringLiteral("local") || v == QStringLiteral("dev")) {
        if (ok) *ok = true;
        return BackendKind::LocalDev;
    }
    if (v == QStringLiteral("ancha-remote") || v == QStringLiteral("ancha") || v == QStringLiteral("remote")) {
        if (ok) *ok = true;
        return BackendKind::AnchaRemote;
    }
    if (v == QStringLiteral("sdcpp-vulkan") || v == QStringLiteral("sdcpp") || v == QStringLiteral("vulkan")) {
        if (ok) *ok = true;
        return BackendKind::SdCppVulkan;
    }
    if (ok) *ok = false;
    return BackendKind::LocalDev;
}

QVector<StyleProfile> builtinStyleProfiles()
{
    return {
        {
            QStringLiteral("anime-cel"),
            QStringLiteral("Anime — Cel Shading"),
            StyleMode::Anime,
            QStringLiteral("Keskin hatlı, yüksek kontrastlı klasik anime illüstrasyon profili"),
            QStringLiteral("masterpiece, best quality, anime key visual, clean cel shading, crisp lineart"),
            QStringLiteral("lowres, bad anatomy, bad hands, blurry, watermark, text, photorealistic, 3d render"),
            28,
            7.0,
            768,
            512
        },
        {
            QStringLiteral("anime-cinematic"),
            QStringLiteral("Anime — Sinematik"),
            StyleMode::Anime,
            QStringLiteral("Atmosferik ışıklandırmalı, zengin arka planlı anime film karesi profili"),
            QStringLiteral("masterpiece, anime movie still, volumetric lighting, rich background detail, expressive composition"),
            QStringLiteral("lowres, flat lighting, bad anatomy, jpeg artifacts, watermark, signature"),
            32,
            7.5,
            832,
            512
        },
        {
            QStringLiteral("anime-neon"),
            QStringLiteral("Anime — Neon Lacivert"),
            StyleMode::Anime,
            QStringLiteral("Zethropol Neon Lacivert estetiğine uyumlu fütüristik anime sahne profili"),
            QStringLiteral("masterpiece, anime cyber aesthetic, deep neon navy night, cyan and electric blue rim lights"),
            QStringLiteral("lowres, muddy colors, bad anatomy, blurry, watermark, monochrome"),
            30,
            7.2,
            768,
            512
        },
        {
            QStringLiteral("anime-vector-logo"),
            QStringLiteral("Anime — 2D Vektör Logo"),
            StyleMode::Anime,
            QStringLiteral("Düz 2D vektör, çizgi roman maskot ve net mürekkep hatlı amblem profili (3D/fotoğraf çatışması olmadan)"),
            QStringLiteral("flat 2d vector emblem logo, bold comic-vector mascot style, crisp dark ink outlines, clean cel shading, centered graphic symbol, isolated on pure solid white background #FFFFFF"),
            QStringLiteral("text, letters, words, watermark, signature, 3d render, photorealistic, photograph, blurry, lowres, jpeg artifacts, busy background, mockup"),
            28,
            6.5,
            1024,
            1024
        },
        {
            QStringLiteral("anime-raw"),
            QStringLiteral("Anime — Saf Prompt"),
            StyleMode::Anime,
            QStringLiteral("İsteme hiçbir gizli stil eki veya varsayılan negatif istem eklemeden birebir gönderir"),
            QString(),
            QString(),
            28,
            6.5,
            1024,
            1024
        },
        {
            QStringLiteral("photo-studio"),
            QStringLiteral("Fotogerçekçi — Stüdyo"),
            StyleMode::Photorealistic,
            QStringLiteral("Doğal cilt ve malzeme dokusuyla tam fotogerçekçi stüdyo çekim profili"),
            QStringLiteral("photorealistic RAW photograph, 85mm prime lens, studio softbox lighting, natural skin texture, sharp focus"),
            QStringLiteral("anime, cartoon, illustration, painting, 3d cgi, plastic skin, oversaturated, watermark, blurry"),
            36,
            5.5,
            768,
            768
        },
        {
            QStringLiteral("photo-cinematic"),
            QStringLiteral("Fotogerçekçi — 35mm Sinematik"),
            StyleMode::Photorealistic,
            QStringLiteral("Doğal film greni ve gerçekçi alan derinliğine sahip sinematik fotoğraf profili"),
            QStringLiteral("photorealistic 35mm film photograph, natural dynamic range, authentic lens bokeh, realistic shadows"),
            QStringLiteral("anime, manga, cartoon, cgi, artificial glow, overprocessed, text, watermark"),
            40,
            5.0,
            896,
            512
        },
        {
            QStringLiteral("photo-architectural"),
            QStringLiteral("Fotogerçekçi — Mimari & Doğa"),
            StyleMode::Photorealistic,
            QStringLiteral("Geniş açılı mimari, iç mekan ve doğa çekimleri için yüksek keskinlik profili"),
            QStringLiteral("photorealistic architectural photography, 24mm wide angle, natural daylight, physically accurate reflections, ultra sharp"),
            QStringLiteral("anime, drawing, sketch, distorted perspective, cgi, lowres, watermark"),
            38,
            5.5,
            896,
            512
        },
        {
            QStringLiteral("photo-logo-3d"),
            QStringLiteral("3D Logo — Stüdyo & Metalik Amblem"),
            StyleMode::Photorealistic,
            QStringLiteral("Her türlü taban veya sıfırdan 3D amblem için saf beyaz stüdyo arka planlı, otomatik şeffaf PNG uyumlu profil"),
            QStringLiteral("ultra detailed 3d emblem app icon logo, brushed metallic chrome and glass specular reflections, centered symmetric floating badge, crisp studio lighting, isolated on a pure solid white background #FFFFFF, zero drop shadow on background, purely graphical icon symbol with no text, no letters, no words, no typography"),
            QStringLiteral("text, letters, watermark, blurry, asymmetrical, flat 2d clipart, cluttered background, grey vignette, floor shadow, lowres, jpeg artifacts"),
            28,
            5.5,
            1024,
            1024
        },
        {
            QStringLiteral("photo-raw"),
            QStringLiteral("Fotogerçekçi — Saf Prompt"),
            StyleMode::Photorealistic,
            QStringLiteral("İsteme hiçbir gizli stil eki veya varsayılan negatif istem eklemeden birebir gönderir"),
            QString(),
            QString(),
            28,
            5.5,
            1024,
            1024
        }
    };
}

StyleProfile resolveStyleProfile(StyleMode mode, const QString &profileId)
{
    const QVector<StyleProfile> profiles = builtinStyleProfiles();
    const QString wanted = profileId.trimmed().toLower();
    if (!wanted.isEmpty()) {
        for (const StyleProfile &p : profiles) {
            if (p.id == wanted) {
                return p;
            }
        }
    }
    for (const StyleProfile &p : profiles) {
        if (p.mode == mode) {
            return p;
        }
    }
    return profiles.first();
}

bool validateRequest(const GenerationRequest &req, QString *errorOut)
{
    auto fail = [&](const QString &msg) {
        if (errorOut) *errorOut = msg;
        return false;
    };

    if (req.prompt.trimmed().isEmpty()) {
        return fail(QStringLiteral("Görsel istemi (prompt) boş bırakılamaz."));
    }
    if (req.prompt.trimmed().size() > 2000) {
        return fail(QStringLiteral("Görsel istemi en fazla 2000 karakter olabilir."));
    }
    if (req.width < 256 || req.width > 2048 || (req.width % 64) != 0) {
        return fail(QStringLiteral("Genişlik 256 ile 2048 arasında ve 64'ün katı olmalıdır."));
    }
    if (req.height < 256 || req.height > 2048 || (req.height % 64) != 0) {
        return fail(QStringLiteral("Yükseklik 256 ile 2048 arasında ve 64'ün katı olmalıdır."));
    }
    if (req.steps < 1 || req.steps > 150) {
        return fail(QStringLiteral("Adım sayısı 1 ile 150 arasında olmalıdır."));
    }
    if (req.cfgScale < 1.0 || req.cfgScale > 20.0) {
        return fail(QStringLiteral("CFG ölçeği 1.0 ile 20.0 arasında olmalıdır."));
    }
    if (req.seed < -1) {
        return fail(QStringLiteral("Seed değeri -1 (otomatik) veya 0'dan büyük/eşit olmalıdır."));
    }
    if (!req.profileId.trimmed().isEmpty()) {
        const StyleProfile resolved = resolveStyleProfile(req.mode, req.profileId);
        if (resolved.id != req.profileId.trimmed().toLower()) {
            return fail(QStringLiteral("Bilinmeyen stil profili: %1").arg(req.profileId));
        }
        if (resolved.mode != req.mode) {
            return fail(QStringLiteral("Seçilen profil (%1) aktif stil modu (%2) ile uyumlu değil.")
                            .arg(resolved.id, styleModeToString(req.mode)));
        }
    }
    if (req.backend == BackendKind::AnchaRemote) {
        const QUrl url(req.anchaEndpoint.trimmed());
        const QString scheme = url.scheme().toLower();
        if (!url.isValid() || url.host().isEmpty()
            || (scheme != QStringLiteral("http") && scheme != QStringLiteral("https"))) {
            return fail(QStringLiteral("ANCHA uzak arka ucu için geçerli bir http/https uç noktası gereklidir."));
        }
    }

    if (errorOut) errorOut->clear();
    return true;
}

QJsonObject buildAnchaJobPayload(const GenerationRequest &req,
                                 const StyleProfile &profile,
                                 qint64 resolvedSeed)
{
    const QString trimmedPrompt = req.prompt.trimmed();
    const QString trimmedPrefix = profile.promptPrefix.trimmed();
    const QString effectivePrompt = trimmedPrefix.isEmpty()
        ? trimmedPrompt
        : (trimmedPrefix + QStringLiteral(", ") + trimmedPrompt);
    const QString trimmedNeg = req.negativePrompt.trimmed();
    const QString trimmedDefNeg = profile.defaultNegativePrompt.trimmed();
    const QString effectiveNeg = trimmedNeg.isEmpty()
        ? trimmedDefNeg
        : (trimmedDefNeg.isEmpty() ? trimmedNeg : (trimmedDefNeg + QStringLiteral(", ") + trimmedNeg));

    QJsonObject params;
    params.insert(QStringLiteral("prompt"), trimmedPrompt);
    params.insert(QStringLiteral("effectivePrompt"), effectivePrompt);
    params.insert(QStringLiteral("negativePrompt"), effectiveNeg);
    params.insert(QStringLiteral("styleMode"), styleModeToString(profile.mode));
    params.insert(QStringLiteral("profileId"), profile.id);
    params.insert(QStringLiteral("width"), req.width);
    params.insert(QStringLiteral("height"), req.height);
    params.insert(QStringLiteral("steps"), req.steps);
    params.insert(QStringLiteral("cfgScale"), req.cfgScale);
    params.insert(QStringLiteral("seed"), resolvedSeed);
    if (!req.modelId.trimmed().isEmpty()) {
        params.insert(QStringLiteral("modelId"), req.modelId.trimmed());
    }
    if (req.autoRouted || !req.pipelineIntent.trimmed().isEmpty() || !req.pipelineStages.isEmpty()) {
        QJsonObject pipelineObj;
        pipelineObj.insert(QStringLiteral("autoRouted"), req.autoRouted);
        pipelineObj.insert(QStringLiteral("intent"), req.pipelineIntent);
        pipelineObj.insert(QStringLiteral("stages"), QJsonArray::fromStringList(req.pipelineStages));
        params.insert(QStringLiteral("pipeline"), pipelineObj);
    }

    QJsonObject job;
    job.insert(QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1"));
    job.insert(QStringLiteral("subsystem"), QStringLiteral("ZEPICA"));
    job.insert(QStringLiteral("submittedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    job.insert(QStringLiteral("parameters"), params);
    return job;
}

} // namespace zethropol::zepica
