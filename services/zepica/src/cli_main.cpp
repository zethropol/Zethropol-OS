#include "ZepicaEngine.h"
#include "ZepicaModelManager.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

using namespace zethropol::zepica;

int main(int argc, char *argv[])
{
    // Offscreen platform ensures CLI works seamlessly in headless terminals / SSH / CI
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    }

    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-zepica-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Zethropol OS ZEPICA Görsel Üretim Alt Sistemi CLI"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption listProfilesOpt(QStringLiteral("list-profiles"), QStringLiteral("Tüm anime ve fotogerçekçi stil profillerini listele"));
    QCommandLineOption listModelsOpt(QStringLiteral("list-models"), QStringLiteral("Kayıtlı model kataloğunu ve doğrulama durumlarını listele"));
    QCommandLineOption strictOpt(QStringLiteral("strict"), QStringLiteral("Gerçek arka uç başarısız olduğunda yerel önizlemeye düşmeden hata döndür"));
    QCommandLineOption configOpt(QStringLiteral("config"), QStringLiteral("Özel zepica.conf dosya yolu"), QStringLiteral("path"));
    QCommandLineOption historyOpt(QStringLiteral("history"), QStringLiteral("Üretim geçmişini listele"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("Çıktıyı JSON biçiminde yazdır"));
    QCommandLineOption promptOpt(QStringLiteral("prompt"), QStringLiteral("Görsel istemi"), QStringLiteral("text"));
    QCommandLineOption negOpt(QStringLiteral("negative"), QStringLiteral("Negatif istem"), QStringLiteral("text"));
    QCommandLineOption modeOpt(QStringLiteral("mode"), QStringLiteral("Stil modu: anime | photorealistic"), QStringLiteral("mode"), QStringLiteral("anime"));
    QCommandLineOption profileOpt(QStringLiteral("profile"), QStringLiteral("Alt stil profili kimliği"), QStringLiteral("id"));
    QCommandLineOption widthOpt(QStringLiteral("width"), QStringLiteral("Genişlik (256..2048, 64 katı)"), QStringLiteral("px"), QStringLiteral("768"));
    QCommandLineOption heightOpt(QStringLiteral("height"), QStringLiteral("Yükseklik (256..2048, 64 katı)"), QStringLiteral("px"), QStringLiteral("512"));
    QCommandLineOption stepsOpt(QStringLiteral("steps"), QStringLiteral("Örnekleme adımı (1..150)"), QStringLiteral("n"), QStringLiteral("28"));
    QCommandLineOption cfgOpt(QStringLiteral("cfg"), QStringLiteral("CFG ölçeği (1.0..20.0)"), QStringLiteral("val"), QStringLiteral("7.0"));
    QCommandLineOption seedOpt(QStringLiteral("seed"), QStringLiteral("Seed (-1 otomatik)"), QStringLiteral("n"), QStringLiteral("-1"));
    QCommandLineOption modelIdOpt(QStringLiteral("model-id"), QStringLiteral("Model katalog kimliği"), QStringLiteral("id"), QStringLiteral("illustrious-xl-v2.0"));
    QCommandLineOption outputDirOpt(QStringLiteral("output-dir"), QStringLiteral("Veri/çıktı kök dizini"), QStringLiteral("dir"));
    QCommandLineOption backendOpt(QStringLiteral("backend"), QStringLiteral("Arka uç: local-dev | sdcpp-vulkan | ancha-remote"), QStringLiteral("kind"), QStringLiteral("local-dev"));
    QCommandLineOption anchaOpt(QStringLiteral("ancha-endpoint"), QStringLiteral("ANCHA uzak orkestrasyon URL'si"), QStringLiteral("url"));
    QCommandLineOption anchaJobOpt(QStringLiteral("ancha-job"), QStringLiteral("ANCHA JSON iş paketi dosyasını doğrudan yürüt"), QStringLiteral("path"));
    QCommandLineOption diagnosticOpt(QStringLiteral("diagnostic"), QStringLiteral("Tanılama seviyesi: normal | verbose | debug"), QStringLiteral("level"));

    parser.addOptions({
        listProfilesOpt, listModelsOpt, strictOpt, configOpt, historyOpt, jsonOpt, promptOpt, negOpt, modeOpt,
        profileOpt, widthOpt, heightOpt, stepsOpt, cfgOpt, seedOpt, modelIdOpt, diagnosticOpt,
        outputDirOpt, backendOpt, anchaOpt, anchaJobOpt
    });
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    if (parser.isSet(listProfilesOpt)) {
        const QVector<StyleProfile> profiles = builtinStyleProfiles();
        if (parser.isSet(jsonOpt)) {
            QJsonArray arr;
            for (const StyleProfile &p : profiles) {
                QJsonObject o;
                o.insert(QStringLiteral("id"), p.id);
                o.insert(QStringLiteral("displayName"), p.displayName);
                o.insert(QStringLiteral("mode"), styleModeToString(p.mode));
                o.insert(QStringLiteral("recommendedSteps"), p.recommendedSteps);
                o.insert(QStringLiteral("recommendedCfg"), p.recommendedCfg);
                o.insert(QStringLiteral("defaultWidth"), p.defaultWidth);
                o.insert(QStringLiteral("defaultHeight"), p.defaultHeight);
                arr.append(o);
            }
            out << QJsonDocument(arr).toJson(QJsonDocument::Indented);
        } else {
            for (const StyleProfile &p : profiles) {
                out << p.id << " [" << styleModeToString(p.mode) << "] — " << p.displayName
                    << " (" << p.defaultWidth << "x" << p.defaultHeight << ", steps=" << p.recommendedSteps << ")\n";
            }
        }
        return 0;
    }

    if (parser.isSet(listModelsOpt)) {
        ZepicaModelManager mgr;
        mgr.verifyAllModels();
        if (parser.isSet(jsonOpt)) {
            QJsonArray arr;
            for (const ModelCatalogEntry &m : mgr.catalog()) {
                arr.append(ZepicaModelManager::entryToJson(m));
            }
            out << QJsonDocument(arr).toJson(QJsonDocument::Indented);
        } else {
            for (const ModelCatalogEntry &m : mgr.catalog()) {
                out << m.modelId << " [" << m.modelFamily << "] — " << m.displayName
                    << " | lisans=" << m.licenseId << " (" << licenseVerificationToString(m.licenseVerificationStatus) << ")"
                    << " | durum=" << installationStatusToString(m.installationStatus) << "\n";
            }
        }
        return 0;
    }

    ZepicaEngine engine(parser.value(outputDirOpt));
    const QString configPath = parser.isSet(configOpt)
        ? parser.value(configOpt) : defaultZepicaConfigPath();
    if (QFileInfo::exists(configPath)) {
        const ZepicaConfigLoadResult cfgRes = loadZepicaConfig(configPath);
        if (!cfgRes.ok) {
            err << "Hata: Geçersiz yapılandırma: " << cfgRes.errors.join(QStringLiteral("; ")) << "\n";
            return 2;
        }
        engine.setConfig(cfgRes.config);
    }
    if (parser.value(backendOpt).compare(QStringLiteral("sdcpp-vulkan"), Qt::CaseInsensitive) == 0) {
        engine.registerSdCppBackend(engine.config().modelDir, engine.config().sdCppExecutablePath, parser.isSet(strictOpt),
                                    ZepicaModelManager::builtinCandidateCatalog());
    }

    if (parser.isSet(anchaJobOpt)) {
        QFile f(parser.value(anchaJobOpt));
        if (!f.open(QIODevice::ReadOnly)) {
            err << "Hata: ANCHA iş dosyası açılamadı: " << f.errorString() << "\n";
            return 1;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) {
            err << "Hata: Geçersiz ANCHA JSON iş paketi.\n";
            return 1;
        }
        GenerationRecord rec;
        QJsonObject anchaRes;
        QString anchaErr;
        if (!engine.executeAnchaEnvelope(doc.object(), rec, &anchaRes, &anchaErr)) {
            err << "Hata: " << anchaErr << "\n";
            return 1;
        }
        out << QJsonDocument(anchaRes).toJson(QJsonDocument::Indented);
        return 0;
    }

    if (parser.isSet(historyOpt)) {
        QVector<GenerationRecord> history;
        QString loadErr;
        if (!engine.store().loadHistory(history, &loadErr)) {
            err << "Hata: " << loadErr << "\n";
            return 1;
        }
        if (parser.isSet(jsonOpt)) {
            QJsonArray arr;
            for (const GenerationRecord &r : history) {
                QJsonObject o;
                o.insert(QStringLiteral("id"), r.id);
                o.insert(QStringLiteral("mode"), styleModeToString(r.mode));
                o.insert(QStringLiteral("profileId"), r.profileId);
                o.insert(QStringLiteral("prompt"), r.prompt);
                o.insert(QStringLiteral("imagePath"), r.imagePath);
                o.insert(QStringLiteral("status"), r.status);
                arr.append(o);
            }
            out << QJsonDocument(arr).toJson(QJsonDocument::Indented);
        } else {
            for (const GenerationRecord &r : history) {
                out << r.createdAt << " | " << r.profileId << " | " << r.width << "x" << r.height
                    << " | seed=" << r.seed << " | " << r.status << " | " << r.imagePath << "\n";
            }
        }
        return 0;
    }

    bool modeOk = false;
    const StyleMode mode = styleModeFromString(parser.value(modeOpt), &modeOk);
    if (!modeOk) {
        err << "Hata: Geçersiz stil modu (anime veya photorealistic kullanın).\n";
        return 2;
    }

    bool backendOk = false;
    const BackendKind backend = backendKindFromString(parser.value(backendOpt), &backendOk);
    if (!backendOk) {
        err << "Hata: Geçersiz arka uç (local-dev, sdcpp-vulkan veya ancha-remote kullanın).\n";
        return 2;
    }

    GenerationRequest req;
    req.prompt = parser.value(promptOpt);
    req.negativePrompt = parser.value(negOpt);
    req.mode = mode;
    req.profileId = parser.value(profileOpt);
    req.width = parser.value(widthOpt).toInt();
    req.height = parser.value(heightOpt).toInt();
    req.steps = parser.value(stepsOpt).toInt();
    req.cfgScale = parser.value(cfgOpt).toDouble();
    req.seed = parser.value(seedOpt).toLongLong();
    req.modelId = parser.value(modelIdOpt);
    req.backend = backend;
    req.anchaEndpoint = parser.value(anchaOpt);
    req.strictMode = parser.isSet(strictOpt);
    req.diagnosticLevel = parser.isSet(diagnosticOpt) ? parser.value(diagnosticOpt).toLower() : engine.config().diagnosticLevel;

    GenerationRecord rec;
    QString genErr;
    if (!engine.generate(req, rec, &genErr)) {
        err << "Hata: " << genErr << "\n";
        return 1;
    }

    if (parser.isSet(jsonOpt)) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), rec.id);
        o.insert(QStringLiteral("mode"), styleModeToString(rec.mode));
        o.insert(QStringLiteral("profileId"), rec.profileId);
        o.insert(QStringLiteral("seed"), rec.seed);
        o.insert(QStringLiteral("status"), rec.status);
        o.insert(QStringLiteral("backendMode"), rec.backendMode);
        o.insert(QStringLiteral("outputKind"), rec.outputKind);
        o.insert(QStringLiteral("isLocalPreview"), rec.isLocalPreview);
        o.insert(QStringLiteral("imagePath"), rec.imagePath);
        o.insert(QStringLiteral("metadataPath"), rec.metadataPath);
        o.insert(QStringLiteral("diagnosticsPath"), rec.diagnosticsPath);
        o.insert(QStringLiteral("diagnosticsPersisted"), rec.diagnosticsPersisted);
        o.insert(QStringLiteral("diagnosticsError"), rec.diagnosticsError);
        o.insert(QStringLiteral("sha256"), rec.sha256);
        out << QJsonDocument(o).toJson(QJsonDocument::Indented);
    } else {
        out << "ZEPICA üretim tamamlandı (" << rec.status << ")\n"
            << "Profil: " << rec.profileName << "\n"
            << "Görsel: " << rec.imagePath << "\n"
            << "Meta veri: " << rec.metadataPath << "\n"
            << "Seed: " << rec.seed << "\n";
    }
    return 0;
}
