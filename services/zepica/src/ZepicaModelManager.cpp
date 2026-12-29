#include "ZepicaModelManager.h"
#include "ZepicaConfig.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>

namespace zethropol::zepica {

QString licenseVerificationToString(LicenseVerificationStatus s)
{
    switch (s) {
    case LicenseVerificationStatus::Verified: return QStringLiteral("verified");
    case LicenseVerificationStatus::PendingReview: return QStringLiteral("pending_review");
    case LicenseVerificationStatus::Restricted: return QStringLiteral("restricted");
    case LicenseVerificationStatus::Rejected: return QStringLiteral("rejected");
    case LicenseVerificationStatus::Unknown: return QStringLiteral("unknown");
    }
    return QStringLiteral("unknown");
}

QString commercialUseToString(CommercialUseStatus s)
{
    switch (s) {
    case CommercialUseStatus::Allowed: return QStringLiteral("allowed");
    case CommercialUseStatus::AllowedWithRestrictions: return QStringLiteral("allowed_with_restrictions");
    case CommercialUseStatus::Restricted: return QStringLiteral("restricted");
    case CommercialUseStatus::NonCommercial: return QStringLiteral("non_commercial");
    case CommercialUseStatus::Unknown: return QStringLiteral("unknown");
    }
    return QStringLiteral("unknown");
}

QString installationStatusToString(ModelInstallationStatus s)
{
    switch (s) {
    case ModelInstallationStatus::NotInstalled: return QStringLiteral("not_installed");
    case ModelInstallationStatus::Incomplete: return QStringLiteral("incomplete");
    case ModelInstallationStatus::HashMismatch: return QStringLiteral("hash_mismatch");
    case ModelInstallationStatus::LicenseUnverified: return QStringLiteral("license_unverified");
    case ModelInstallationStatus::Ready: return QStringLiteral("ready");
    case ModelInstallationStatus::SizeMismatch: return QStringLiteral("size_mismatch");
    }
    return QStringLiteral("not_installed");
}

ZepicaModelManager::ZepicaModelManager(const QString &modelsDir)
    : m_modelsDir(modelsDir.trimmed().isEmpty() ? defaultZepicaModelsDir() : modelsDir.trimmed())
    , m_catalog(builtinCandidateCatalog())
{
}

QString ZepicaModelManager::modelsDir() const
{
    return m_modelsDir;
}

void ZepicaModelManager::setModelsDir(const QString &dir)
{
    m_modelsDir = dir.trimmed().isEmpty() ? defaultZepicaModelsDir() : dir.trimmed();
}

const QVector<ModelCatalogEntry> &ZepicaModelManager::catalog() const
{
    return m_catalog;
}

void ZepicaModelManager::setCatalog(const QVector<ModelCatalogEntry> &entries)
{
    m_catalog = entries;
}

void ZepicaModelManager::registerModel(const ModelCatalogEntry &entry)
{
    for (int i = 0; i < m_catalog.size(); ++i) {
        if (m_catalog.at(i).modelId == entry.modelId) {
            m_catalog[i] = entry;
            return;
        }
    }
    m_catalog.push_back(entry);
}

const ModelCatalogEntry *ZepicaModelManager::findModel(const QString &modelId) const
{
    for (const ModelCatalogEntry &e : m_catalog) {
        if (e.modelId == modelId) {
            return &e;
        }
    }
    return nullptr;
}

QVector<ModelCatalogEntry> ZepicaModelManager::builtinCandidateCatalog()
{
    ModelCatalogEntry illustrious;
    illustrious.modelId = QStringLiteral("illustrious-xl-v2.0");
    illustrious.displayName = QStringLiteral("Illustrious XL v2.0 (Anime Adayı)");
    illustrious.modelFamily = QStringLiteral("sdxl");
    illustrious.modelVersion = QStringLiteral("2.0");
    illustrious.source = QStringLiteral("https://huggingface.co/OnomaAIResearch/Illustrious-XL-v2.0/tree/8ce9ab63eed64345faf3817ab6bb02def9f8dbfd");
    illustrious.licenseId = QStringLiteral("creativeml-openrail-m");
    illustrious.licenseUrl = QStringLiteral("https://huggingface.co/spaces/CompVis/stable-diffusion-license");
    illustrious.licenseFile = QStringLiteral("creativeml-openrail-m-license.txt");
    illustrious.licenseSha256 = QStringLiteral("be351ebe7ac01bcdbb018639aadcfd38f136b7dc3f2a3d4d3a24db51d1b210ef");
    illustrious.licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
    illustrious.commercialUseStatus = CommercialUseStatus::AllowedWithRestrictions;
    illustrious.expectedFiles = {QStringLiteral("Illustrious-XL-v2.0.safetensors")};
    illustrious.expectedSizeBytes = 6938040674LL;
    illustrious.sha256 = QStringLiteral("c2a1a3eaa13d4c107dc7e00c3fe830cab427aa026362740ea094745b3422a331");
    illustrious.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    illustrious.minimumRamMb = 12288;
    illustrious.minimumVramMb = 6144;
    illustrious.supportedTaskTypes = {QStringLiteral("txt2img")};
    illustrious.installationStatus = ModelInstallationStatus::NotInstalled;

    ModelCatalogEntry animagine;
    animagine.modelId = QStringLiteral("animagine-xl-4.0");
    animagine.displayName = QStringLiteral("Animagine XL 4.0 (Anime Yedek Adayı)");
    animagine.modelFamily = QStringLiteral("sdxl");
    animagine.modelVersion = QStringLiteral("4.0");
    animagine.source = QStringLiteral("https://huggingface.co/cagliostrolab/animagine-xl-4.0");
    animagine.licenseId = QStringLiteral("creativeml-openrail++-m");
    animagine.licenseUrl = QStringLiteral("https://huggingface.co/cagliostrolab/animagine-xl-4.0");
    animagine.licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
    animagine.commercialUseStatus = CommercialUseStatus::Unknown;
    animagine.expectedFiles = {QStringLiteral("animagine-xl-4.0.safetensors")};
    animagine.expectedSizeBytes = 6938000000LL;
    animagine.backendRequirements = {QStringLiteral("sdcpp-vulkan"), QStringLiteral("http-worker")};
    animagine.minimumRamMb = 12288;
    animagine.minimumVramMb = 6144;
    animagine.supportedTaskTypes = {QStringLiteral("txt2img")};
    animagine.installationStatus = ModelInstallationStatus::NotInstalled;

    ModelCatalogEntry fluxSchnell;
    fluxSchnell.modelId = QStringLiteral("flux1-schnell");
    fluxSchnell.displayName = QStringLiteral("FLUX.1 [schnell] GGUF (3D Logo & Fotogerçekçi — Apache 2.0)");
    fluxSchnell.modelFamily = QStringLiteral("flux");
    fluxSchnell.modelVersion = QStringLiteral("1.0-schnell-q4ks");
    fluxSchnell.source = QStringLiteral("https://huggingface.co/city96/FLUX.1-schnell-gguf");
    fluxSchnell.licenseId = QStringLiteral("Apache-2.0");
    fluxSchnell.licenseUrl = QStringLiteral("https://huggingface.co/black-forest-labs/FLUX.1-schnell/blob/main/LICENSE.md");
    fluxSchnell.licenseFile = QStringLiteral("apache-2.0-license.txt");
    fluxSchnell.licenseSha256 = QStringLiteral("074e6e32c86a4c0ef8b3ed25b721ca23aca83df277cd88106ef7177c354615ff");
    fluxSchnell.licenseVerificationStatus = LicenseVerificationStatus::Verified;
    fluxSchnell.commercialUseStatus = CommercialUseStatus::Allowed;
    fluxSchnell.expectedFiles = {
        QStringLiteral("flux1-schnell-Q4_K_S.gguf"),
        QStringLiteral("t5-v1_1-xxl-encoder-Q4_K_M.gguf"),
        QStringLiteral("clip_l.safetensors"),
        QStringLiteral("ae.safetensors")
    };
    fluxSchnell.expectedSizeBytes = 10256800000LL;
    fluxSchnell.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    fluxSchnell.minimumRamMb = 16384;
    fluxSchnell.minimumVramMb = 4096;
    fluxSchnell.supportedTaskTypes = {QStringLiteral("txt2img"), QStringLiteral("img2img"), QStringLiteral("logo_3d")};
    fluxSchnell.installationStatus = ModelInstallationStatus::NotInstalled;
    fluxSchnell.components = {
        ModelComponentRecord{
            QStringLiteral("flux1-schnell-unet"), QStringLiteral("diffusion-model"),
            QStringLiteral("flux1-schnell-Q4_K_S.gguf"), 0, 0,
            QStringLiteral("4fd16477b3a5296d0cf722c4b92a9fd7f30d09ac7495826e4465d8de9c9fd973"), {},
            QStringLiteral("Apache-2.0"), QStringLiteral("apache-2.0-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        },
        ModelComponentRecord{
            QStringLiteral("flux1-t5xxl"), QStringLiteral("t5xxl"),
            QStringLiteral("t5-v1_1-xxl-encoder-Q4_K_M.gguf"), 0, 0,
            QStringLiteral("6be2b0b7e2de7cf2919340c88cb802a103a997ce46c53131cec91958c1db1af4"), {},
            QStringLiteral("Apache-2.0"), QStringLiteral("apache-2.0-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        },
        ModelComponentRecord{
            QStringLiteral("flux1-clip-l"), QStringLiteral("clip_l"),
            QStringLiteral("clip_l.safetensors"), 0, 0,
            QStringLiteral("660c6f5b1abae9dc498ac2d21e1347d2abdb0cf6c0c0c8576cd796491d9a6cdd"), {},
            QStringLiteral("MIT"), QStringLiteral("mit-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        },
        ModelComponentRecord{
            QStringLiteral("flux1-vae"), QStringLiteral("vae"),
            QStringLiteral("ae.safetensors"), 0, 0,
            QStringLiteral("afc8e28272cd15db3919bacdb6918ce9c1ed22e96cb12c4d5ed0fba823529e38"), {},
            QStringLiteral("Apache-2.0"), QStringLiteral("apache-2.0-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        }
    };

    ModelCatalogEntry flux2Klein;
    flux2Klein.modelId = QStringLiteral("flux2-klein-4b");
    flux2Klein.displayName = QStringLiteral("FLUX.2 Klein 4B");
    flux2Klein.modelFamily = QStringLiteral("flux");
    flux2Klein.modelVersion = QStringLiteral("unknown");
    flux2Klein.source = QString();
    flux2Klein.licenseId = QStringLiteral("unknown");
    flux2Klein.licenseUrl = QString();
    flux2Klein.licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
    flux2Klein.commercialUseStatus = CommercialUseStatus::Unknown;
    flux2Klein.expectedFiles = {};
    flux2Klein.expectedSizeBytes = 0;
    flux2Klein.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    flux2Klein.minimumRamMb = 12288;
    flux2Klein.minimumVramMb = 6144;
    flux2Klein.supportedTaskTypes = {QStringLiteral("txt2img")};
    flux2Klein.installationStatus = ModelInstallationStatus::NotInstalled;

    ModelCatalogEntry qwenImage;
    qwenImage.modelId = QStringLiteral("qwen-image");
    qwenImage.displayName = QStringLiteral("Qwen-Image");
    qwenImage.modelFamily = QStringLiteral("qwen-image");
    qwenImage.modelVersion = QStringLiteral("unknown");
    qwenImage.source = QString();
    qwenImage.licenseId = QStringLiteral("unknown");
    qwenImage.licenseUrl = QString();
    qwenImage.licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
    qwenImage.commercialUseStatus = CommercialUseStatus::Unknown;
    qwenImage.expectedFiles = {};
    qwenImage.expectedSizeBytes = 0;
    qwenImage.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    qwenImage.minimumRamMb = 16384;
    qwenImage.minimumVramMb = 8192;
    qwenImage.supportedTaskTypes = {QStringLiteral("txt2img")};
    qwenImage.installationStatus = ModelInstallationStatus::NotInstalled;

    ModelCatalogEntry juggernaut;
    juggernaut.modelId = QStringLiteral("juggernaut-xl-ragnarok");
    juggernaut.displayName = QStringLiteral("Juggernaut XL v9 / Ragnarok (3D Logo & Fotogerçekçi)");
    juggernaut.modelFamily = QStringLiteral("sdxl");
    juggernaut.modelVersion = QStringLiteral("v9-ragnarok");
    juggernaut.source = QStringLiteral("https://huggingface.co/RunDiffusion/Juggernaut-XL-v9");
    juggernaut.licenseId = QStringLiteral("creativeml-openrail-m");
    juggernaut.licenseUrl = QStringLiteral("https://huggingface.co/RunDiffusion/Juggernaut-XL-v9");
    juggernaut.licenseFile = QStringLiteral("creativeml-openrail-m-license.txt");
    juggernaut.licenseSha256 = QStringLiteral("be351ebe7ac01bcdbb018639aadcfd38f136b7dc3f2a3d4d3a24db51d1b210ef");
    juggernaut.licenseVerificationStatus = LicenseVerificationStatus::Verified;
    juggernaut.commercialUseStatus = CommercialUseStatus::AllowedWithRestrictions;
    juggernaut.expectedFiles = {QStringLiteral("juggernaut-xl-ragnarok.safetensors")};
    juggernaut.expectedSizeBytes = 7105348188LL;
    juggernaut.sha256 = QStringLiteral("c9e3e68f89b8e38689e1097d4be4573cf308de4e3fd044c64ca697bdb4aa8bca");
    juggernaut.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    juggernaut.minimumRamMb = 12288;
    juggernaut.minimumVramMb = 4096;
    juggernaut.supportedTaskTypes = {QStringLiteral("txt2img"), QStringLiteral("img2img"), QStringLiteral("inpaint"), QStringLiteral("logo_3d")};
    juggernaut.installationStatus = ModelInstallationStatus::NotInstalled;

    ModelCatalogEntry fluxKontext;
    fluxKontext.modelId = QStringLiteral("flux-kontext-dev-gguf");
    fluxKontext.displayName = QStringLiteral("FLUX.1 Kontext Dev GGUF (Birleşik Referanslı 3D Logo & Düzenleme)");
    fluxKontext.modelFamily = QStringLiteral("flux");
    fluxKontext.modelVersion = QStringLiteral("1.0-kontext-q4km");
    fluxKontext.source = QStringLiteral("https://huggingface.co/unsloth/FLUX.1-Kontext-dev-GGUF");
    fluxKontext.licenseId = QStringLiteral("flux-1-dev-non-commercial");
    fluxKontext.licenseUrl = QStringLiteral("https://huggingface.co/black-forest-labs/FLUX.1-Kontext-dev/blob/main/LICENSE.md");
    fluxKontext.licenseFile = QStringLiteral("flux-1-dev-non-commercial-license.txt");
    fluxKontext.licenseSha256 = QStringLiteral("6f7b3d94ddd94380a4dc2d1211ed57883d320dea96f4393b34d4a454041029e1");
    fluxKontext.licenseVerificationStatus = LicenseVerificationStatus::Verified;
    fluxKontext.commercialUseStatus = CommercialUseStatus::NonCommercial;
    fluxKontext.expectedFiles = {
        QStringLiteral("flux1-kontext-dev-Q4_K_M.gguf"),
        QStringLiteral("t5-v1_1-xxl-encoder-Q4_K_M.gguf"),
        QStringLiteral("clip_l.safetensors"),
        QStringLiteral("ae.safetensors")
    };
    fluxKontext.expectedSizeBytes = 10710000000LL;
    fluxKontext.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    fluxKontext.minimumRamMb = 16384;
    fluxKontext.minimumVramMb = 4096;
    fluxKontext.supportedTaskTypes = {QStringLiteral("img2img"), QStringLiteral("reference_edit"), QStringLiteral("logo_3d")};
    fluxKontext.installationStatus = ModelInstallationStatus::NotInstalled;
    fluxKontext.components = {
        ModelComponentRecord{
            QStringLiteral("flux1-kontext-unet"), QStringLiteral("diffusion-model"),
            QStringLiteral("flux1-kontext-dev-Q4_K_M.gguf"), 7448503584LL, 0,
            QStringLiteral("55df4f6163b3f34db86397705f5246bed8d65c3d353a4915a7ef9c4c72cfc539"), {},
            QStringLiteral("flux-1-dev-non-commercial"), QStringLiteral("flux-1-dev-non-commercial-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::NonCommercial, true, false, false
        },
        ModelComponentRecord{
            QStringLiteral("flux1-kontext-t5xxl"), QStringLiteral("t5xxl"),
            QStringLiteral("t5-v1_1-xxl-encoder-Q4_K_M.gguf"), 0, 0,
            QStringLiteral("6be2b0b7e2de7cf2919340c88cb802a103a997ce46c53131cec91958c1db1af4"), {},
            QStringLiteral("Apache-2.0"), QStringLiteral("apache-2.0-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        },
        ModelComponentRecord{
            QStringLiteral("flux1-kontext-clip-l"), QStringLiteral("clip_l"),
            QStringLiteral("clip_l.safetensors"), 0, 0,
            QStringLiteral("660c6f5b1abae9dc498ac2d21e1347d2abdb0cf6c0c0c8576cd796491d9a6cdd"), {},
            QStringLiteral("MIT"), QStringLiteral("mit-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        },
        ModelComponentRecord{
            QStringLiteral("flux1-kontext-vae"), QStringLiteral("vae"),
            QStringLiteral("ae.safetensors"), 0, 0,
            QStringLiteral("afc8e28272cd15db3919bacdb6918ce9c1ed22e96cb12c4d5ed0fba823529e38"), {},
            QStringLiteral("Apache-2.0"), QStringLiteral("apache-2.0-license.txt"),
            LicenseVerificationStatus::Verified, CommercialUseStatus::Allowed, true, false, false
        }
    };

    ModelCatalogEntry realEsrgan;
    realEsrgan.modelId = QStringLiteral("realesrgan-x4plus");
    realEsrgan.displayName = QStringLiteral("Real-ESRGAN x4+ (Kenar & Çözünürlük İyileştirici)");
    realEsrgan.modelFamily = QStringLiteral("upscaler");
    realEsrgan.modelVersion = QStringLiteral("4x-plus");
    realEsrgan.source = QStringLiteral("https://github.com/xinntao/Real-ESRGAN");
    realEsrgan.licenseId = QStringLiteral("BSD-3-Clause");
    realEsrgan.licenseUrl = QStringLiteral("https://github.com/xinntao/Real-ESRGAN/blob/master/LICENSE");
    realEsrgan.licenseFile = QStringLiteral("bsd-3-clause-license.txt");
    realEsrgan.licenseSha256 = QStringLiteral("4a699ec4863d96a91fc265948a0c90033f7e8735d515524dcf3444736406e0c2");
    realEsrgan.licenseVerificationStatus = LicenseVerificationStatus::Verified;
    realEsrgan.commercialUseStatus = CommercialUseStatus::Allowed;
    realEsrgan.expectedFiles = {QStringLiteral("RealESRGAN_x4plus.pth")};
    realEsrgan.expectedSizeBytes = 67040989LL;
    realEsrgan.sha256 = QStringLiteral("4fa0d38905f75ac06eb49a7951b426670021be3018265fd191d2125df9d682f1");
    realEsrgan.backendRequirements = {QStringLiteral("sdcpp"), QStringLiteral("http-worker")};
    realEsrgan.minimumRamMb = 4096;
    realEsrgan.minimumVramMb = 2048;
    realEsrgan.supportedTaskTypes = {QStringLiteral("upscale")};
    realEsrgan.installationStatus = ModelInstallationStatus::NotInstalled;

    return {illustrious, juggernaut, fluxKontext, flux2Klein, qwenImage, animagine, fluxSchnell, realEsrgan};
}

QString ZepicaModelManager::computeFileSha256(const QString &filePath, qint64 *sizeOut, QString *errorOut)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("Dosya okunamadı: %1").arg(f.errorString());
        return {};
    }
    if (sizeOut) {
        *sizeOut = f.size();
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) {
        if (errorOut) *errorOut = QStringLiteral("SHA-256 hesaplanamadı: %1").arg(filePath);
        return {};
    }
    if (errorOut) errorOut->clear();
    return QString::fromLatin1(hash.result().toHex());
}

CommercialUseStatus ZepicaModelManager::effectiveCommercialUseStatus(const ModelCatalogEntry &entry)
{
    if (entry.commercialUseStatus == CommercialUseStatus::NonCommercial
        || entry.licenseVerificationStatus == LicenseVerificationStatus::Rejected) {
        return CommercialUseStatus::NonCommercial;
    }
    if (entry.licenseVerificationStatus != LicenseVerificationStatus::Verified) {
        return CommercialUseStatus::Unknown;
    }
    return entry.commercialUseStatus;
}

bool ZepicaModelManager::isEligibleForCommercialUse(const ModelCatalogEntry &entry,
                                                    const QString &modelsDir,
                                                    QString *reasonOut)
{
    if (modelsDir.trimmed().isEmpty() || !QDir(modelsDir).exists()) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Ticari kullanım doğrulaması için geçerli bir model dizini (modelsDir) gereklidir.");
        }
        return false;
    }
    if (entry.licenseVerificationStatus != LicenseVerificationStatus::Verified) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Model lisansı doğrulanmamış (%1).").arg(licenseVerificationToString(entry.licenseVerificationStatus));
        }
        return false;
    }
    if (entry.licenseFile.trimmed().isEmpty()) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Model için lisans dosyası kanıtı (licenseFile) tanımlı değil.");
        }
        return false;
    }
    {
        const QString resolved = QFileInfo(entry.licenseFile).isAbsolute()
            ? entry.licenseFile
            : QDir(modelsDir).filePath(entry.licenseFile);
        QFile lf(resolved);
        if (!lf.exists() || !lf.open(QIODevice::ReadOnly) || lf.size() <= 0) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("Model lisans dosyası eksik, boş veya okunamıyor: %1").arg(entry.licenseFile);
            }
            return false;
        }
        if (!entry.licenseSha256.trimmed().isEmpty()
            && computeFileSha256(resolved).compare(entry.licenseSha256.trimmed(), Qt::CaseInsensitive) != 0) {
            if (reasonOut) *reasonOut = QStringLiteral("Model lisans SHA-256 uyuşmuyor: %1").arg(entry.licenseFile);
            return false;
        }
    }
    const CommercialUseStatus eff = effectiveCommercialUseStatus(entry);
    if (eff != CommercialUseStatus::Allowed && eff != CommercialUseStatus::AllowedWithRestrictions) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Model ticari kullanıma uygun değil (%1).").arg(commercialUseToString(eff));
        }
        return false;
    }
    for (const ModelComponentRecord &c : entry.components) {
        const bool isReq = c.required || (c.role == QStringLiteral("checkpoint"));
        if (!isReq && !c.installed) {
            continue;
        }
        if (c.licenseVerificationStatus != LicenseVerificationStatus::Verified
            || (c.commercialUseStatus != CommercialUseStatus::Allowed
                && c.commercialUseStatus != CommercialUseStatus::AllowedWithRestrictions)
            || c.licenseFile.trimmed().isEmpty()) {
            if (reasonOut) {
                *reasonOut = QStringLiteral("Bileşen (%1) ticari kullanım için doğrulanmamış veya lisans dosyası eksik.").arg(c.componentId);
            }
            return false;
        }
        {
            const QString resolved = QFileInfo(c.licenseFile).isAbsolute()
                ? c.licenseFile
                : QDir(modelsDir).filePath(c.licenseFile);
            QFile clf(resolved);
            if (!clf.exists() || !clf.open(QIODevice::ReadOnly) || clf.size() <= 0) {
                if (reasonOut) {
                    *reasonOut = QStringLiteral("Bileşen (%1) lisans dosyası eksik, boş veya okunamıyor.").arg(c.componentId);
                }
                return false;
            }
        }
    }
    if (reasonOut) reasonOut->clear();
    return true;
}

ModelInstallationStatus ZepicaModelManager::verifyModel(const QString &modelId, QStringList *issuesOut)
{
    if (issuesOut) issuesOut->clear();
    ModelCatalogEntry *entry = nullptr;
    for (ModelCatalogEntry &e : m_catalog) {
        if (e.modelId == modelId) {
            entry = &e;
            break;
        }
    }
    if (!entry) {
        if (issuesOut) issuesOut->append(QStringLiteral("Model katalogda bulunamadı: %1").arg(modelId));
        return ModelInstallationStatus::NotInstalled;
    }

    const QDir baseDir(m_modelsDir);
    qint64 totalInstalledBytes = 0;
    int existingRequiredCount = 0;
    int missingRequiredCount = 0;
    bool anySizeMismatch = false;
    bool anyHashFailure = false;

    if (!entry->components.isEmpty()) {
        for (ModelComponentRecord &c : entry->components) {
            const bool isReq = c.required || (c.role == QStringLiteral("checkpoint"));
            const QString fullPath = baseDir.filePath(c.relativePath);
            if (!QFileInfo::exists(fullPath)) {
                c.installed = false;
                c.hashVerified = false;
                c.installedSizeBytes = 0;
                c.actualSha256.clear();
                if (isReq) {
                    ++missingRequiredCount;
                    if (issuesOut) issuesOut->append(QStringLiteral("Eksik zorunlu bileşen dosyası: %1").arg(c.relativePath));
                }
                continue;
            }
            c.installed = true;
            if (isReq) ++existingRequiredCount;
            qint64 sz = 0;
            QString hashErr;
            c.actualSha256 = computeFileSha256(fullPath, &sz, &hashErr);
            c.installedSizeBytes = sz;
            totalInstalledBytes += sz;

            if (c.expectedSizeBytes > 0 && sz != c.expectedSizeBytes) {
                c.hashVerified = false;
                anySizeMismatch = true;
                if (issuesOut) {
                    issuesOut->append(QStringLiteral("Bileşen dosya boyutu uyuşmazlığı (%1): beklenen %2, gerçek %3")
                                          .arg(c.componentId)
                                          .arg(c.expectedSizeBytes)
                                          .arg(sz));
                }
                continue;
            }

            if (c.expectedSha256.trimmed().isEmpty()) {
                c.hashVerified = false;
                anyHashFailure = true;
                if (issuesOut) issuesOut->append(QStringLiteral("Bileşen için beklenen SHA-256 tanımlı değil: %1").arg(c.componentId));
            } else if (c.actualSha256.compare(c.expectedSha256.trimmed(), Qt::CaseInsensitive) != 0) {
                c.hashVerified = false;
                anyHashFailure = true;
                if (issuesOut) issuesOut->append(QStringLiteral("Bileşen SHA-256 uyuşmazlığı: %1").arg(c.componentId));
            } else {
                c.hashVerified = true;
            }
        }
    } else {
        for (const QString &relPath : entry->expectedFiles) {
            const QString fullPath = baseDir.filePath(relPath);
            if (!QFileInfo::exists(fullPath)) {
                ++missingRequiredCount;
                if (issuesOut) issuesOut->append(QStringLiteral("Eksik model dosyası: %1").arg(relPath));
                continue;
            }
            ++existingRequiredCount;
            qint64 sz = 0;
            QString hashErr;
            const QString actual = computeFileSha256(fullPath, &sz, &hashErr);
            totalInstalledBytes += sz;

            if (entry->expectedSizeBytes > 0 && sz != entry->expectedSizeBytes) {
                anySizeMismatch = true;
                if (issuesOut) {
                    issuesOut->append(QStringLiteral("Model dosya boyutu uyuşmazlığı (%1): beklenen %2, gerçek %3")
                                          .arg(relPath)
                                          .arg(entry->expectedSizeBytes)
                                          .arg(sz));
                }
                continue;
            }

            if (entry->sha256.trimmed().isEmpty()) {
                anyHashFailure = true;
                if (issuesOut) issuesOut->append(QStringLiteral("Model için beklenen SHA-256 tanımlı değil: %1").arg(relPath));
            } else if (actual.compare(entry->sha256.trimmed(), Qt::CaseInsensitive) != 0) {
                anyHashFailure = true;
                if (issuesOut) issuesOut->append(QStringLiteral("Model SHA-256 uyuşmazlığı: %1").arg(relPath));
            }
        }
    }

    entry->installedSizeBytes = totalInstalledBytes;

    auto verifyLicenseFileReadable = [&](const QString &licPath, const QString &expectedSha256, const QString &ownerLabel) -> bool {
        if (licPath.trimmed().isEmpty()) {
            if (issuesOut) issuesOut->append(QStringLiteral("%1 için lisans dosyası yolu tanımlı değil.").arg(ownerLabel));
            return false;
        }
        const QString resolved = QFileInfo(licPath).isAbsolute() ? licPath : baseDir.filePath(licPath);
        QFile lf(resolved);
        if (!lf.exists() || !lf.open(QIODevice::ReadOnly)) {
            if (issuesOut) issuesOut->append(QStringLiteral("%1 lisans dosyası eksik veya okunamıyor: %2").arg(ownerLabel, licPath));
            return false;
        }
        if (lf.size() <= 0) {
            if (issuesOut) issuesOut->append(QStringLiteral("%1 lisans dosyası boş: %2").arg(ownerLabel, licPath));
            return false;
        }
        if (!expectedSha256.trimmed().isEmpty()) {
            qint64 ignoredSize = 0;
            const QString actualSha = computeFileSha256(resolved, &ignoredSize);
            if (actualSha.compare(expectedSha256.trimmed(), Qt::CaseInsensitive) != 0) {
                if (issuesOut) issuesOut->append(QStringLiteral("%1 lisans SHA-256 uyuşmazlığı: beklenen %2, gerçek %3")
                                                     .arg(ownerLabel, expectedSha256, actualSha));
                return false;
            }
        }
        return true;
    };

    const bool modelLicenseReadable = verifyLicenseFileReadable(entry->licenseFile, entry->licenseSha256, QStringLiteral("Model"));
    if (modelLicenseReadable && entry->licenseVerificationStatus == LicenseVerificationStatus::PendingReview) {
        entry->licenseVerificationStatus = LicenseVerificationStatus::Verified;
    }

    if (existingRequiredCount == 0 && missingRequiredCount > 0) {
        entry->installationStatus = ModelInstallationStatus::NotInstalled;
    } else if (missingRequiredCount > 0) {
        entry->installationStatus = ModelInstallationStatus::Incomplete;
    } else if (anySizeMismatch) {
        entry->installationStatus = ModelInstallationStatus::SizeMismatch;
    } else if (anyHashFailure) {
        entry->installationStatus = ModelInstallationStatus::HashMismatch;
    } else if (entry->licenseVerificationStatus != LicenseVerificationStatus::Verified || !modelLicenseReadable) {
        entry->installationStatus = ModelInstallationStatus::LicenseUnverified;
        if (entry->licenseVerificationStatus != LicenseVerificationStatus::Verified && issuesOut) {
            issuesOut->append(QStringLiteral("Model lisansı henüz doğrulanmamış."));
        }
    } else {
        bool allActiveComponentsLicensed = true;
        for (const ModelComponentRecord &c : entry->components) {
            const bool isReq = c.required || (c.role == QStringLiteral("checkpoint"));
            if (!isReq && !c.installed) continue;
            if (c.licenseVerificationStatus != LicenseVerificationStatus::Verified
                || !verifyLicenseFileReadable(c.licenseFile, QString(), QStringLiteral("Bileşen (%1)").arg(c.componentId))) {
                allActiveComponentsLicensed = false;
                if (c.licenseVerificationStatus != LicenseVerificationStatus::Verified && issuesOut) {
                    issuesOut->append(QStringLiteral("Bileşen lisansı doğrulanmamış: %1").arg(c.componentId));
                }
            }
        }
        entry->installationStatus = allActiveComponentsLicensed
            ? ModelInstallationStatus::Ready
            : ModelInstallationStatus::LicenseUnverified;
    }

    return entry->installationStatus;
}

void ZepicaModelManager::verifyAllModels()
{
    for (int i = 0; i < m_catalog.size(); ++i) {
        verifyModel(m_catalog.at(i).modelId);
    }
}

QJsonObject ZepicaModelManager::entryToJson(const ModelCatalogEntry &entry)
{
    QJsonArray filesArr;
    for (const QString &f : entry.expectedFiles) filesArr.append(f);
    QJsonArray backendsArr;
    for (const QString &b : entry.backendRequirements) backendsArr.append(b);
    QJsonArray tasksArr;
    for (const QString &t : entry.supportedTaskTypes) tasksArr.append(t);

    return QJsonObject{
        {QStringLiteral("modelId"), entry.modelId},
        {QStringLiteral("displayName"), entry.displayName},
        {QStringLiteral("modelFamily"), entry.modelFamily},
        {QStringLiteral("modelVersion"), entry.modelVersion},
        {QStringLiteral("source"), entry.source},
        {QStringLiteral("licenseId"), entry.licenseId},
        {QStringLiteral("licenseUrl"), entry.licenseUrl},
        {QStringLiteral("licenseFile"), entry.licenseFile},
        {QStringLiteral("licenseSha256"), entry.licenseSha256},
        {QStringLiteral("licenseVerificationStatus"), licenseVerificationToString(entry.licenseVerificationStatus)},
        {QStringLiteral("commercialUseStatus"), commercialUseToString(effectiveCommercialUseStatus(entry))},
        {QStringLiteral("expectedFiles"), filesArr},
        {QStringLiteral("expectedSizeBytes"), entry.expectedSizeBytes},
        {QStringLiteral("installedSizeBytes"), entry.installedSizeBytes},
        {QStringLiteral("sha256"), entry.sha256},
        {QStringLiteral("backendRequirements"), backendsArr},
        {QStringLiteral("minimumRamMb"), entry.minimumRamMb},
        {QStringLiteral("minimumVramMb"), entry.minimumVramMb},
        {QStringLiteral("supportedTaskTypes"), tasksArr},
        {QStringLiteral("installationStatus"), installationStatusToString(entry.installationStatus)}
    };
}

} // namespace zethropol::zepica
