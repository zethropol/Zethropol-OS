#include "ZepicaConfig.h"
#include "ZepicaEngine.h"
#include "ZepicaModelManager.h"
#include "ZepicaModel.h"
#include "ZepicaPipelineRouter.h"
#include "ZepicaTypes.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::zepica;

class ZepicaCoreTest : public QObject {
    Q_OBJECT

private slots:
    void validatesModesProfilesAndParameters()
    {
        const QVector<StyleProfile> profiles = builtinStyleProfiles();
        QVERIFY(profiles.size() >= 6);

        // Anime & Photorealistic modes both present
        bool hasAnime = false;
        bool hasPhoto = false;
        for (const StyleProfile &p : profiles) {
            if (p.mode == StyleMode::Anime) hasAnime = true;
            if (p.mode == StyleMode::Photorealistic) hasPhoto = true;
        }
        QVERIFY(hasAnime);
        QVERIFY(hasPhoto);

        // Empty prompt rejected
        GenerationRequest req;
        QString err;
        QVERIFY(!validateRequest(req, &err));
        QVERIFY(!err.isEmpty());

        // Non-multiple-of-64 width rejected
        req.prompt = QStringLiteral("Test sahnesi");
        req.width = 500;
        QVERIFY(!validateRequest(req, &err));

        // Mismatched profile for mode rejected
        req.width = 768;
        req.mode = StyleMode::Anime;
        req.profileId = QStringLiteral("photo-studio");
        QVERIFY(!validateRequest(req, &err));

        // ANCHA remote requires valid http/https URL
        req.profileId = QStringLiteral("anime-cel");
        req.backend = BackendKind::AnchaRemote;
        req.anchaEndpoint = QStringLiteral("ftp://invalid");
        QVERIFY(!validateRequest(req, &err));

        req.anchaEndpoint = QStringLiteral("http://127.0.0.1:8420/v1/zepica/jobs");
        QVERIFY(validateRequest(req, &err));
    }

    void generatesAnimeAndPhotorealisticOutputsAtomically()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dataDir = tempDir.filePath(QStringLiteral("zepica-data"));

        ZepicaEngine engine(dataDir);

        // 1. Anime generation with fixed seed -> real PNG + JSON metadata
        GenerationRequest animeReq;
        animeReq.prompt = QStringLiteral("Neon lacivert gece gökyüzünde anime şehir manzarası");
        animeReq.negativePrompt = QStringLiteral("bulanık");
        animeReq.mode = StyleMode::Anime;
        animeReq.profileId = QStringLiteral("anime-neon");
        animeReq.width = 512;
        animeReq.height = 512;
        animeReq.steps = 28;
        animeReq.cfgScale = 7.0;
        animeReq.seed = 12345;

        GenerationRecord animeRec;
        QString err;
        QVERIFY2(engine.generate(animeReq, animeRec, &err), qPrintable(err));
        QCOMPARE(animeRec.status, QStringLiteral("completed"));
        QCOMPARE(animeRec.mode, StyleMode::Anime);
        QCOMPARE(animeRec.seed, 12345);
        QVERIFY(QFile::exists(animeRec.imagePath));
        QVERIFY(QFile::exists(animeRec.metadataPath));
        QCOMPARE(animeRec.sha256.size(), 64);

        QImage loadedImg(animeRec.imagePath);
        QVERIFY(!loadedImg.isNull());
        QCOMPARE(loadedImg.width(), 512);
        QCOMPARE(loadedImg.height(), 512);

        // 2. Photorealistic generation
        GenerationRequest photoReq;
        photoReq.prompt = QStringLiteral("Doğal gün ışığında 85mm portre fotoğrafı");
        photoReq.mode = StyleMode::Photorealistic;
        photoReq.profileId = QStringLiteral("photo-studio");
        photoReq.width = 640;
        photoReq.height = 512;
        photoReq.steps = 36;
        photoReq.cfgScale = 5.5;
        photoReq.seed = 98765;

        GenerationRecord photoRec;
        QVERIFY2(engine.generate(photoReq, photoRec, &err), qPrintable(err));
        QCOMPARE(photoRec.status, QStringLiteral("completed"));
        QCOMPARE(photoRec.mode, StyleMode::Photorealistic);
        QVERIFY(QFile::exists(photoRec.imagePath));

        // 3. ANCHA remote job contract & queued record
        GenerationRequest anchaReq = photoReq;
        anchaReq.backend = BackendKind::AnchaRemote;
        anchaReq.anchaEndpoint = QStringLiteral("https://ancha.local:8420/v1/jobs");
        const StyleProfile prof = resolveStyleProfile(anchaReq.mode, anchaReq.profileId);
        const QJsonObject payload = buildAnchaJobPayload(anchaReq, prof, 777);
        QCOMPARE(payload.value(QStringLiteral("schema")).toString(),
                 QStringLiteral("zethropol.zepica.ancha-job.v1"));
        QCOMPARE(payload.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("seed")).toInt(), 777);

        GenerationRecord anchaRec;
        QVERIFY2(engine.generate(anchaReq, anchaRec, &err), qPrintable(err));
        QCOMPARE(anchaRec.status, QStringLiteral("queued_ancha"));

        // 4. Reload history in ZepicaModel and verify filtering & deletion
        ZepicaModel model(dataDir);
        QCOMPARE(model.totalCount(), 3);

        model.setFilterMode(QStringLiteral("anime"));
        QCOMPARE(model.filteredCount(), 1);
        model.setFilterMode(QStringLiteral("photorealistic"));
        QCOMPARE(model.filteredCount(), 2);
        model.setFilterMode(QStringLiteral("all"));
        QCOMPARE(model.filteredCount(), 3);

        QVERIFY(model.deleteRecord(animeRec.id));
        QCOMPARE(model.totalCount(), 2);
        QVERIFY(!QFile::exists(animeRec.imagePath));
    }

    void executesAnchaEnvelopeForAnimeAndPhotorealistic()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.filePath(QStringLiteral("zepica-ancha")));

        // Anime ANCHA job envelope
        const QJsonObject animeEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("Neon lacivert anime ufuk")},
                {QStringLiteral("styleMode"), QStringLiteral("anime")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512},
                {QStringLiteral("steps"), 24},
                {QStringLiteral("seed"), 101}
            }}
        };
        GenerationRecord animeRec;
        QJsonObject animeRes;
        QString err;
        QVERIFY2(engine.executeAnchaEnvelope(animeEnv, animeRec, &animeRes, &err), qPrintable(err));
        QCOMPARE(animeRes.value(QStringLiteral("mode")).toString(), QStringLiteral("anime"));
        QVERIFY(QFile::exists(animeRec.imagePath));

        // Photorealistic ANCHA job envelope
        const QJsonObject photoEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("35mm fotogerçekçi İstanbul gecesi")},
                {QStringLiteral("styleMode"), QStringLiteral("photorealistic")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512},
                {QStringLiteral("steps"), 32},
                {QStringLiteral("seed"), 202}
            }}
        };
        GenerationRecord photoRec;
        QJsonObject photoRes;
        QVERIFY2(engine.executeAnchaEnvelope(photoEnv, photoRec, &photoRes, &err), qPrintable(err));
        QCOMPARE(photoRes.value(QStringLiteral("mode")).toString(), QStringLiteral("photorealistic"));
        QVERIFY(QFile::exists(photoRec.imagePath));

        // Invalid styleMode rejected
        QJsonObject badEnv = photoEnv;
        QJsonObject badParams = badEnv.value(QStringLiteral("parameters")).toObject();
        badParams.insert(QStringLiteral("styleMode"), QStringLiteral("unknown-mode"));
        badEnv.insert(QStringLiteral("parameters"), badParams);
        QVERIFY(!engine.executeAnchaEnvelope(badEnv, photoRec, &photoRes, &err));
        QVERIFY(!err.isEmpty());
    }

    void httpWorkerBridgeAndFallbackRecordBackendMode()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZepicaEngine engine(tempDir.filePath(QStringLiteral("zepica-bridge")));

        QImage tiny(64, 64, QImage::Format_RGBA8888);
        tiny.fill(QColor(QStringLiteral("#00E5FF")));
        QByteArray pngBytes;
        QBuffer buf(&pngBytes);
        buf.open(QIODevice::WriteOnly);
        QVERIFY(tiny.save(&buf, "PNG"));
        const QByteArray jsonBody = QJsonDocument(QJsonObject{
            {QStringLiteral("imageBase64"), QString::fromLatin1(pngBytes.toBase64())}
        }).toJson(QJsonDocument::Compact);

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, jsonBody]() {
                sock->readAll();
                const QByteArray resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                    + QByteArray::number(jsonBody.size()) + "\r\nConnection: close\r\n\r\n" + jsonBody;
                sock->write(resp);
                sock->flush();
                sock->disconnectFromHost();
            });
        });

        const QString workerUrl = QStringLiteral("http://127.0.0.1:%1/generate").arg(server.serverPort());
        qputenv("ZEPICA_BACKEND_URL", workerUrl.toUtf8());

        GenerationRequest req;
        req.prompt = QStringLiteral("Neon lacivert şehir");
        req.mode = StyleMode::Photorealistic;
        req.width = 512;
        req.height = 512;
        req.steps = 28;
        req.seed = 42;

        GenerationRecord liveRec;
        QString err;
        QVERIFY2(engine.generate(req, liveRec, &err), qPrintable(err));
        QCOMPARE(liveRec.backendMode, QStringLiteral("http-worker"));
        QVERIFY(QFile::exists(liveRec.imagePath));

        // Verify metadata JSON contains backendMode
        QFile metaFile(liveRec.metadataPath);
        QVERIFY(metaFile.open(QIODevice::ReadOnly));
        const QJsonObject metaObj = QJsonDocument::fromJson(metaFile.readAll()).object();
        QCOMPARE(metaObj.value(QStringLiteral("backendMode")).toString(), QStringLiteral("http-worker"));

        // Close server -> clean fallback to local-dev-fallback
        server.close();
        GenerationRecord fbRec;
        QVERIFY2(engine.generate(req, fbRec, &err), qPrintable(err));
        QCOMPARE(fbRec.backendMode, QStringLiteral("local-dev-fallback"));
        QVERIFY(!fbRec.fallbackReason.isEmpty());
        QVERIFY(QFile::exists(fbRec.imagePath));

        qunsetenv("ZEPICA_BACKEND_URL");
    }

    void testConfigMissingValidCorruptAndDefaults()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        // 1 & 4. Missing config file -> safe defaults, no file auto-created
        const QString missingPath = tmpDir.filePath(QStringLiteral("missing.conf"));
        const ZepicaConfigLoadResult missingRes = loadZepicaConfig(missingPath);
        QVERIFY(missingRes.ok);
        QVERIFY(!missingRes.fileFound);
        QVERIFY(!QFile::exists(missingPath));
        QCOMPARE(missingRes.config.defaultBackend, QStringLiteral("local-dev"));
        QCOMPARE(missingRes.config.strictMode, false);

        // 2. Valid config file
        const QString validPath = tmpDir.filePath(QStringLiteral("valid.conf"));
        QFile vf(validPath);
        QVERIFY(vf.open(QIODevice::WriteOnly));
        vf.write("[General]\noutput_dir=/tmp/z-out\nmodel_dir=/tmp/z-models\n"
                 "[Backend]\ndefault_backend=http-worker\nstrict_mode=true\n"
                 "worker_endpoint=http://127.0.0.1:8188/generate\nworker_timeout_ms=25000\n"
                 "default_model_id=illustrious-xl-v2.0\nallowed_backends=local-dev,http-worker,sdcpp-vulkan\n");
        vf.close();
        const ZepicaConfigLoadResult validRes = loadZepicaConfig(validPath);
        QVERIFY2(validRes.ok, qPrintable(validRes.errors.join(QStringLiteral("; "))));
        QVERIFY(validRes.fileFound);
        QCOMPARE(validRes.config.defaultBackend, QStringLiteral("http-worker"));
        QCOMPARE(validRes.config.strictMode, true);
        QCOMPARE(validRes.config.workerTimeoutMs, 25000);
        QCOMPARE(validRes.config.defaultModelId, QStringLiteral("illustrious-xl-v2.0"));

        // 3. Corrupt config file -> errors reported, not silently accepted
        const QString badPath = tmpDir.filePath(QStringLiteral("corrupt.conf"));
        QFile bf(badPath);
        QVERIFY(bf.open(QIODevice::WriteOnly));
        bf.write("bad-line-without-equals\nstrict_mode=maybe\ntimeout_ms=9999999\ndefault_backend=unknown-engine\n");
        bf.close();
        const ZepicaConfigLoadResult badRes = loadZepicaConfig(badPath);
        QVERIFY(!badRes.ok);
        QVERIFY(badRes.errors.size() >= 4);
    }

    void testModelCatalogSha256LicenseAndComponents()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        // 5 & 6. Builtin catalog loads; missing files -> NotInstalled (never Ready)
        ZepicaModelManager mgr(tmpDir.path());
        QVERIFY(mgr.catalog().size() >= 3);
        mgr.verifyAllModels();
        const ModelCatalogEntry *ill = mgr.findModel(QStringLiteral("illustrious-xl-v2.0"));
        QVERIFY(ill != nullptr);
        QCOMPARE(ill->installationStatus, ModelInstallationStatus::NotInstalled);
        QCOMPARE(ill->licenseVerificationStatus, LicenseVerificationStatus::PendingReview);
        // 9. Unverified license cannot be commercially Allowed
        QCOMPARE(ZepicaModelManager::effectiveCommercialUseStatus(*ill), CommercialUseStatus::Unknown);
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(*ill, tmpDir.path()));

        // Create deterministic fixture files
        const QString ckptPath = tmpDir.filePath(QStringLiteral("test-model.safetensors"));
        const QString vaePath = tmpDir.filePath(QStringLiteral("test-vae.safetensors"));
        const QString licPath = tmpDir.filePath(QStringLiteral("APACHE.txt"));
        {
            QFile f1(ckptPath);
            QVERIFY(f1.open(QIODevice::WriteOnly));
            f1.write("zepica-ckpt-fixture-v1");
            f1.close();
            QFile lf(licPath);
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write("Apache License 2.0");
            lf.close();
        }
        const QString ckptSha = ZepicaModelManager::computeFileSha256(ckptPath);
        QCOMPARE(ckptSha.size(), 64);

        // 7 & 8. SHA-256 match vs mismatch (with required licenseFile evidence)
        ModelCatalogEntry custom;
        custom.modelId = QStringLiteral("fixture-model");
        custom.displayName = QStringLiteral("Fixture");
        custom.licenseId = QStringLiteral("Apache-2.0");
        custom.licenseFile = QStringLiteral("APACHE.txt");
        custom.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        custom.commercialUseStatus = CommercialUseStatus::Allowed;
        custom.expectedFiles = {QStringLiteral("test-model.safetensors")};
        custom.sha256 = ckptSha;
        mgr.registerModel(custom);
        QCOMPARE(mgr.verifyModel(QStringLiteral("fixture-model")), ModelInstallationStatus::Ready);
        QVERIFY(ZepicaModelManager::isEligibleForCommercialUse(*mgr.findModel(QStringLiteral("fixture-model")), tmpDir.path()));
        // Empty or missing modelsDir must be rejected
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(*mgr.findModel(QStringLiteral("fixture-model")), QString()));
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(*mgr.findModel(QStringLiteral("fixture-model")),
                                                                tmpDir.filePath(QStringLiteral("nonexistent-dir"))));

        custom.sha256 = QStringLiteral("0000000000000000000000000000000000000000000000000000000000000000");
        mgr.registerModel(custom);
        QCOMPARE(mgr.verifyModel(QStringLiteral("fixture-model")), ModelInstallationStatus::HashMismatch);

        // 10. NonCommercial model rejected for commercial use
        ModelCatalogEntry nc;
        nc.modelId = QStringLiteral("faceid-nc");
        nc.licenseId = QStringLiteral("InsightFace-NC");
        nc.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        nc.commercialUseStatus = CommercialUseStatus::NonCommercial;
        QString ncReason;
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(nc, tmpDir.path(), &ncReason));
        QVERIFY(!ncReason.isEmpty());

        // 11. Component-based model: missing one component -> Incomplete (not Ready)
        ModelCatalogEntry multi;
        multi.modelId = QStringLiteral("multi-comp");
        multi.licenseId = QStringLiteral("Apache-2.0");
        multi.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        multi.commercialUseStatus = CommercialUseStatus::Allowed;
        ModelComponentRecord c1;
        c1.componentId = QStringLiteral("ckpt");
        c1.role = QStringLiteral("checkpoint");
        c1.relativePath = QStringLiteral("test-model.safetensors");
        c1.expectedSha256 = ckptSha;
        c1.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        c1.commercialUseStatus = CommercialUseStatus::Allowed;
        ModelComponentRecord c2;
        c2.componentId = QStringLiteral("vae");
        c2.role = QStringLiteral("vae");
        c2.relativePath = QStringLiteral("test-vae.safetensors");
        c2.expectedSha256 = ckptSha;
        c2.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        c2.commercialUseStatus = CommercialUseStatus::Allowed;
        multi.components = {c1, c2};
        mgr.registerModel(multi);
        QCOMPARE(mgr.verifyModel(QStringLiteral("multi-comp")), ModelInstallationStatus::Incomplete);
        QVERIFY(!QFile::exists(vaePath));
    }

    void testStrictModeLocalPreviewSeparationAndAnchaEnvelopeCompat()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        ZepicaEngine engine(tmpDir.path());
        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.defaultBackend = QStringLiteral("http-worker");
        cfg.workerEndpoint = QStringLiteral("http://127.0.0.1:1/generate");
        cfg.workerTimeoutMs = 500;
        cfg.strictMode = true;
        engine.setConfig(cfg);

        GenerationRequest req;
        req.prompt = QStringLiteral("Strict mode testi");
        req.mode = StyleMode::Anime;
        req.width = 512;
        req.height = 512;
        req.steps = 20;

        // 12. Strict mode enabled + unreachable worker -> explicit failure, no silent QPainter fallback, never real-model
        GenerationRecord strictRec;
        QString err;
        QVERIFY(!engine.generate(req, strictRec, &err));
        QCOMPARE(strictRec.status, QStringLiteral("failed"));
        QCOMPARE(strictRec.isLocalPreview, false);
        QVERIFY(strictRec.outputKind != QStringLiteral("real-model"));
        QCOMPARE(strictRec.outputKind, QStringLiteral("unknown"));
        QCOMPARE(strictRec.evidenceSource, QStringLiteral("unknown"));
        QVERIFY(!err.isEmpty());
        QVERIFY(!QFile::exists(strictRec.imagePath));
        QVERIFY(!QFile::exists(strictRec.metadataPath));

        // 13 & 14. Strict mode disabled -> LocalDev preview explicitly tagged as local-preview
        cfg.strictMode = false;
        cfg.workerEndpoint.clear();
        cfg.defaultBackend = QStringLiteral("local-dev");
        engine.setConfig(cfg);
        GenerationRecord prevRec;
        QVERIFY2(engine.generate(req, prevRec, &err), qPrintable(err));
        QCOMPARE(prevRec.backendMode, QStringLiteral("local-dev"));
        QCOMPARE(prevRec.outputKind, QStringLiteral("local-preview"));
        QCOMPARE(prevRec.isLocalPreview, true);

        // 15. ANCHA envelope v1 backward compatibility with explicit preview/outputKind fields
        const QJsonObject envelope{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("ANCHA v1 test")},
                {QStringLiteral("styleMode"), QStringLiteral("anime")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512}
            }}
        };
        GenerationRecord anchaRec;
        QJsonObject anchaOut;
        QVERIFY2(engine.executeAnchaEnvelope(envelope, anchaRec, &anchaOut, &err), qPrintable(err));
        QCOMPARE(anchaOut.value(QStringLiteral("artifactType")).toString(), QStringLiteral("image/png"));
        QCOMPARE(anchaOut.value(QStringLiteral("outputKind")).toString(), QStringLiteral("local-preview"));
        QCOMPARE(anchaOut.value(QStringLiteral("isLocalPreview")).toBool(), true);
    }

    void testAudit22BBConfigUnknownDuplicateLegacyAndTimeoutPriority()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        // 1 & 2. Unknown and typo keys rejected (not silently ignored)
        const QString unkPath = tmpDir.filePath(QStringLiteral("unknown.conf"));
        QFile uf(unkPath);
        QVERIFY(uf.open(QIODevice::WriteOnly));
        uf.write("[Backend]\nstrct_mode=true\nunknown_option=42\n");
        uf.close();
        const ZepicaConfigLoadResult unkRes = loadZepicaConfig(unkPath);
        QVERIFY(!unkRes.ok);
        QCOMPARE(unkRes.errors.size(), 2);

        // 3. Supported legacy keys accepted with warning
        const QString legPath = tmpDir.filePath(QStringLiteral("legacy.conf"));
        QFile lf(legPath);
        QVERIFY(lf.open(QIODevice::WriteOnly));
        lf.write("[General]\ndefault_mode=anime\ndefault_profile=anime-cel\n");
        lf.close();
        const ZepicaConfigLoadResult legRes = loadZepicaConfig(legPath);
        QVERIFY(legRes.ok);
        QCOMPARE(legRes.warnings.size(), 2);

        // 4. Duplicate key rejected
        const QString dupPath = tmpDir.filePath(QStringLiteral("dup.conf"));
        QFile df(dupPath);
        QVERIFY(df.open(QIODevice::WriteOnly));
        df.write("[Backend]\nstrict_mode=true\nstrict_mode=false\n");
        df.close();
        const ZepicaConfigLoadResult dupRes = loadZepicaConfig(dupPath);
        QVERIFY(!dupRes.ok);
        QCOMPARE(dupRes.errors.size(), 1);

        // 5, 6, 7. Config timeout, env override priority, and invalid env handling
        ZepicaEngine engine(tmpDir.path());
        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.workerTimeoutMs = 250;
        engine.setConfig(cfg);
        qunsetenv("ZEPICA_BACKEND_TIMEOUT_MS");
        QCOMPARE(engine.effectiveWorkerTimeoutMs(), 250);

        qputenv("ZEPICA_BACKEND_TIMEOUT_MS", "450");
        QCOMPARE(engine.effectiveWorkerTimeoutMs(), 450);

        qputenv("ZEPICA_BACKEND_TIMEOUT_MS", "not-a-number");
        QCOMPARE(engine.effectiveWorkerTimeoutMs(), 250);
        qunsetenv("ZEPICA_BACKEND_TIMEOUT_MS");

        // 15. Explicit LocalDev with strict_mode=true still produces tagged LocalPreview
        cfg.defaultBackend = QStringLiteral("local-dev");
        cfg.strictMode = true;
        cfg.workerEndpoint.clear();
        engine.setConfig(cfg);
        GenerationRequest req;
        req.prompt = QStringLiteral("Explicit local preview");
        req.width = 512;
        req.height = 512;
        req.strictMode = true;
        GenerationRecord rec;
        QString err;
        QVERIFY2(engine.generate(req, rec, &err), qPrintable(err));
        QCOMPARE(rec.outputKind, QStringLiteral("local-preview"));
        QCOMPARE(rec.isLocalPreview, true);
    }

    void testAudit22BBOptionalRequiredComponentsSizeAndLicenseFile()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        const QString ckptPath = tmpDir.filePath(QStringLiteral("ckpt.safetensors"));
        const QString licPath = tmpDir.filePath(QStringLiteral("LICENSE.txt"));
        {
            QFile f(ckptPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("exact-20-byte-data!!");
            f.close();
            QFile lf(licPath);
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write("CreativeML Open RAIL-M");
            lf.close();
        }
        const QString ckptSha = ZepicaModelManager::computeFileSha256(ckptPath);

        ZepicaModelManager mgr(tmpDir.path());
        ModelCatalogEntry m;
        m.modelId = QStringLiteral("comp-test");
        m.licenseId = QStringLiteral("creativeml-openrail-m");
        m.licenseFile = QStringLiteral("LICENSE.txt");
        m.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        m.commercialUseStatus = CommercialUseStatus::Allowed;

        ModelComponentRecord reqComp;
        reqComp.componentId = QStringLiteral("ckpt");
        reqComp.role = QStringLiteral("checkpoint");
        reqComp.relativePath = QStringLiteral("ckpt.safetensors");
        reqComp.expectedSizeBytes = 20;
        reqComp.expectedSha256 = ckptSha;
        reqComp.licenseFile = QStringLiteral("LICENSE.txt");
        reqComp.licenseVerificationStatus = LicenseVerificationStatus::Verified;
        reqComp.commercialUseStatus = CommercialUseStatus::Allowed;
        reqComp.required = true;

        ModelComponentRecord optComp;
        optComp.componentId = QStringLiteral("opt-lora");
        optComp.role = QStringLiteral("lora");
        optComp.relativePath = QStringLiteral("missing-lora.safetensors");
        optComp.required = false;

        // 5 & 9. Missing unused optional component does NOT block Ready
        m.components = {reqComp, optComp};
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::Ready);

        // 1 & 2. Main model Verified + empty licenseFile -> LicenseUnverified + commercial rejected
        m.licenseFile.clear();
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);
        QVERIFY(!ZepicaModelManager::isEligibleForCommercialUse(*mgr.findModel(QStringLiteral("comp-test")), tmpDir.path()));
        m.licenseFile = QStringLiteral("LICENSE.txt");

        // 3 & 4. Required component Verified + empty or missing licenseFile -> LicenseUnverified
        m.components[0].licenseFile.clear();
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);
        m.components[0].licenseFile = QStringLiteral("MISSING_COMP_LIC.txt");
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);
        m.components[0].licenseFile = QStringLiteral("LICENSE.txt");

        // 6. Installed optional component MUST pass its own license verification
        const QString optPath = tmpDir.filePath(QStringLiteral("missing-lora.safetensors"));
        {
            QFile of(optPath);
            QVERIFY(of.open(QIODevice::WriteOnly));
            of.write("opt-lora-bytes");
            of.close();
        }
        m.components[1].expectedSha256 = ZepicaModelManager::computeFileSha256(optPath);
        m.components[1].licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);
        QFile::remove(optPath);

        // 7, 8, 9. SizeMismatch vs HashMismatch distinct enum & JSON output
        m.components[0].expectedSizeBytes = 999;
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::SizeMismatch);
        QCOMPARE(ZepicaModelManager::entryToJson(*mgr.findModel(QStringLiteral("comp-test")))
                     .value(QStringLiteral("installationStatus")).toString(),
                 QStringLiteral("size_mismatch"));
        m.components[0].expectedSizeBytes = 20;
        m.components[0].expectedSha256 = QStringLiteral("0000000000000000000000000000000000000000000000000000000000000000");
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::HashMismatch);
        QCOMPARE(ZepicaModelManager::entryToJson(*mgr.findModel(QStringLiteral("comp-test")))
                     .value(QStringLiteral("installationStatus")).toString(),
                 QStringLiteral("hash_mismatch"));
        m.components[0].expectedSha256 = ckptSha;

        // 12. Missing license file blocks Ready even when status==Verified
        m.licenseFile = QStringLiteral("MISSING_LICENSE.txt");
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);

        // 13. Empty/unreadable license file blocks Ready
        const QString emptyLic = tmpDir.filePath(QStringLiteral("EMPTY_LICENSE.txt"));
        {
            QFile ef(emptyLic);
            QVERIFY(ef.open(QIODevice::WriteOnly));
            ef.close();
        }
        m.licenseFile = QStringLiteral("EMPTY_LICENSE.txt");
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);

        // 14. Required component unverified license blocks Ready
        m.licenseFile = QStringLiteral("LICENSE.txt");
        m.components[0].licenseVerificationStatus = LicenseVerificationStatus::PendingReview;
        mgr.registerModel(m);
        QCOMPARE(mgr.verifyModel(QStringLiteral("comp-test")), ModelInstallationStatus::LicenseUnverified);
    }

    void testAudit22BDRealHttpTimeoutStrictUnconfiguredAndAnchaStrict()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        // 10 & 11. Local QTcpServer holds connection open -> verify 250 ms config timeout fires on real HTTP request
        QTcpServer hangServer;
        QVERIFY(hangServer.listen(QHostAddress::LocalHost, 0));
        QObject::connect(&hangServer, &QTcpServer::newConnection, &hangServer, [&hangServer]() {
            hangServer.nextPendingConnection();
        });

        ZepicaEngine engine(tmpDir.path());
        ZepicaConfig cfg = defaultZepicaConfig();
        cfg.defaultBackend = QStringLiteral("http-worker");
        cfg.workerEndpoint = QStringLiteral("http://127.0.0.1:%1/generate").arg(hangServer.serverPort());
        cfg.workerTimeoutMs = 250;
        cfg.strictMode = true;
        engine.setConfig(cfg);
        qunsetenv("ZEPICA_BACKEND_URL");
        qunsetenv("ZEPICA_BACKEND_TIMEOUT_MS");

        GenerationRequest req;
        req.prompt = QStringLiteral("Timeout test");
        req.width = 512;
        req.height = 512;

        QElapsedTimer elapsed;
        elapsed.start();
        GenerationRecord toRec;
        QString err;
        QVERIFY(!engine.generate(req, toRec, &err));
        QVERIFY2(elapsed.elapsed() < 1500, "HTTP worker timeout did not apply config workerTimeoutMs=250");
        QCOMPARE(toRec.status, QStringLiteral("failed"));
        QVERIFY(!QFile::exists(toRec.imagePath));

        // 13. Strict mode + unconfigured real backend -> explicit failure
        cfg.workerEndpoint.clear();
        cfg.defaultBackend = QStringLiteral("sdcpp-vulkan");
        engine.setConfig(cfg);
        GenerationRecord uncfgRec;
        QVERIFY(!engine.generate(req, uncfgRec, &err));
        QCOMPARE(uncfgRec.status, QStringLiteral("failed"));
        QCOMPARE(uncfgRec.isLocalPreview, false);

        // 15 & 16. ANCHA envelope + strict_mode=true + failing worker -> returns false, no LocalPreview
        cfg.defaultBackend = QStringLiteral("http-worker");
        cfg.workerEndpoint = QStringLiteral("http://127.0.0.1:1/generate");
        engine.setConfig(cfg);
        const QJsonObject env{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("ANCHA strict fail")},
                {QStringLiteral("styleMode"), QStringLiteral("anime")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512}
            }}
        };
        GenerationRecord anchaStrictRec;
        QJsonObject anchaOut;
        QVERIFY(!engine.executeAnchaEnvelope(env, anchaStrictRec, &anchaOut, &err));
        QCOMPARE(anchaStrictRec.status, QStringLiteral("failed"));
        QCOMPARE(anchaStrictRec.isLocalPreview, false);
        QVERIFY(!QFile::exists(anchaStrictRec.imagePath));
    }

    void testCliStrictSubprocessFailsWithoutFallback()
    {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        const QString cliBin = QDir(QCoreApplication::applicationDirPath())
                                   .filePath(QStringLiteral("zethropol-zepica-cli"));
        QVERIFY2(QFileInfo::exists(cliBin), qPrintable(QStringLiteral("CLI binary not found: %1").arg(cliBin)));

        QProcess proc;
        proc.setProgram(cliBin);
        proc.setArguments({
            QStringLiteral("--strict"),
            QStringLiteral("--json"),
            QStringLiteral("--output-dir"), tmpDir.path(),
            QStringLiteral("--prompt"), QStringLiteral("CLI strict subprocess test"),
            QStringLiteral("--width"), QStringLiteral("512"),
            QStringLiteral("--height"), QStringLiteral("512")
        });
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("ZEPICA_BACKEND_URL"), QStringLiteral("http://127.0.0.1:1/generate"));
        env.insert(QStringLiteral("ZEPICA_BACKEND_TIMEOUT_MS"), QStringLiteral("500"));
        proc.setProcessEnvironment(env);

        proc.start();
        QVERIFY(proc.waitForFinished(5000));
        QCOMPARE(proc.exitStatus(), QProcess::NormalExit);
        QVERIFY2(proc.exitCode() != 0, "zethropol-zepica-cli --strict unexpectedly succeeded with unreachable backend");

        // Confirm no QPainter fallback PNG was created
        const QDir outDir(tmpDir.filePath(QStringLiteral("outputs")));
        const QStringList pngs = outDir.exists() ? outDir.entryList({QStringLiteral("*.png")}, QDir::Files) : QStringList{};
        QVERIFY2(pngs.isEmpty(), "Unexpected fallback PNG created in --strict mode");
    }

    void pipelineRouterAutoSelectsModelsAndStages()
    {
        QVector<ModelCatalogEntry> catalog = ZepicaModelManager::builtinCandidateCatalog();
        for (ModelCatalogEntry &entry : catalog) {
            if (entry.modelId == QStringLiteral("illustrious-xl-v2.0")
                || entry.modelId == QStringLiteral("juggernaut-xl-ragnarok")
                || entry.modelId == QStringLiteral("flux-kontext-dev-gguf")
                || entry.modelId == QStringLiteral("realesrgan-x4plus")) {
                entry.installationStatus = ModelInstallationStatus::Ready;
            }
        }

        // 1. 3D metallic ZCI logo intent -> juggernaut-xl-ragnarok + upscale + bg_remove
        GenerationRequest logoReq;
        logoReq.prompt = QStringLiteral("ZCI tarzında metalik krom ve neon ışıklı 3D uygulama logosu");
        const PipelineRoutePlan logoPlan = ZepicaPipelineRouter::route(logoReq, catalog);
        QCOMPARE(logoPlan.intent, PipelineIntent::Logo3DBrand);
        QCOMPARE(logoPlan.selectedModelId, QStringLiteral("juggernaut-xl-ragnarok"));
        QCOMPARE(logoPlan.recommendedProfileId, QStringLiteral("photo-logo-3d"));
        QVERIFY(logoPlan.pipelineStages.contains(QStringLiteral("txt2img")));
        QVERIFY(logoPlan.pipelineStages.contains(QStringLiteral("upscale")));
        QVERIFY(logoPlan.pipelineStages.contains(QStringLiteral("bg_remove")));
        QVERIFY(logoPlan.upscalerReady);

        // 1b. Flat 2D comic-vector mascot logo intent -> anime-vector-logo (NOT photo-logo-3d!)
        GenerationRequest vectorLogoReq;
        vectorLogoReq.prompt = QStringLiteral("Flat front-facing emblem logo of two muscular forearms, bold comic-vector mascot style");
        const PipelineRoutePlan vectorLogoPlan = ZepicaPipelineRouter::route(vectorLogoReq, catalog);
        QCOMPARE(vectorLogoPlan.intent, PipelineIntent::Logo3DBrand);
        QCOMPARE(vectorLogoPlan.recommendedMode, StyleMode::Anime);
        QCOMPARE(vectorLogoPlan.recommendedProfileId, QStringLiteral("anime-vector-logo"));

        // 1c. Raw prompt profiles have empty hidden prefix and empty default negative prompt
        const StyleProfile animeRaw = resolveStyleProfile(StyleMode::Anime, QStringLiteral("anime-raw"));
        QCOMPARE(animeRaw.id, QStringLiteral("anime-raw"));
        QVERIFY(animeRaw.promptPrefix.isEmpty());
        QVERIFY(animeRaw.defaultNegativePrompt.isEmpty());

        const StyleProfile photoRaw = resolveStyleProfile(StyleMode::Photorealistic, QStringLiteral("photo-raw"));
        QCOMPARE(photoRaw.id, QStringLiteral("photo-raw"));
        QVERIFY(photoRaw.promptPrefix.isEmpty());
        QVERIFY(photoRaw.defaultNegativePrompt.isEmpty());

        // 2. Anime intent -> illustrious-xl-v2.0
        GenerationRequest animeReq;
        animeReq.prompt = QStringLiteral("Gece şehrinde yürüyen anime karakter");
        const PipelineRoutePlan animePlan = ZepicaPipelineRouter::route(animeReq, catalog);
        QCOMPARE(animePlan.intent, PipelineIntent::AnimeIllustration);
        QCOMPARE(animePlan.selectedModelId, QStringLiteral("illustrious-xl-v2.0"));

        // 3. Reference image edit -> flux-kontext-dev-gguf + img2img
        GenerationRequest refReq;
        refReq.prompt = QStringLiteral("Renk paletini daha sıcak yap");
        refReq.initImagePath = QStringLiteral("/tmp/ref.png");
        const PipelineRoutePlan refPlan = ZepicaPipelineRouter::route(refReq, catalog);
        QCOMPARE(refPlan.intent, PipelineIntent::ReferenceEdit);
        QCOMPARE(refPlan.selectedModelId, QStringLiteral("flux-kontext-dev-gguf"));
        QVERIFY(refPlan.pipelineStages.contains(QStringLiteral("img2img")));

        // 3b. Reference base logo edit (any custom base + logo prompt) -> ReferenceEdit + flux-kontext + photo-logo-3d + bg_remove
        GenerationRequest refLogoReq;
        refLogoReq.prompt = QStringLiteral("Taban kalkan logosunun ortasına 3D kehribar amblem ekle");
        refLogoReq.initImagePath = QStringLiteral("/tmp/custom_base_logo.png");
        const PipelineRoutePlan refLogoPlan = ZepicaPipelineRouter::route(refLogoReq, catalog);
        QCOMPARE(refLogoPlan.intent, PipelineIntent::ReferenceEdit);
        QCOMPARE(refLogoPlan.selectedModelId, QStringLiteral("flux-kontext-dev-gguf"));
        QCOMPARE(refLogoPlan.recommendedProfileId, QStringLiteral("photo-logo-3d"));
        QVERIFY(refLogoPlan.pipelineStages.contains(QStringLiteral("bg_remove")));

        // 3c. Verify FLUX.1 Kontext shares all 4 FLUX components (diffusion-model + t5xxl + clip_l + vae)
        const ModelCatalogEntry *kontextEntry = nullptr;
        for (const ModelCatalogEntry &entry : catalog) {
            if (entry.modelId == QStringLiteral("flux-kontext-dev-gguf")) {
                kontextEntry = &entry;
                break;
            }
        }
        QVERIFY(kontextEntry != nullptr);
        QCOMPARE(kontextEntry->components.size(), 4);

        // 4. ANCHA job payload carries pipeline routing metadata
        logoReq.modelId = logoPlan.selectedModelId;
        logoReq.autoRouted = true;
        logoReq.pipelineIntent = logoPlan.intentId;
        logoReq.pipelineStages = logoPlan.pipelineStages;
        const QJsonObject anchaJob = buildAnchaJobPayload(
            logoReq, resolveStyleProfile(StyleMode::Photorealistic, QStringLiteral("photo-logo-3d")), 42);
        const QJsonObject pipelineJson = anchaJob.value(QStringLiteral("parameters")).toObject()
                                                 .value(QStringLiteral("pipeline")).toObject();
        QCOMPARE(pipelineJson.value(QStringLiteral("autoRouted")).toBool(), true);
        QCOMPARE(pipelineJson.value(QStringLiteral("intent")).toString(), QStringLiteral("logo_3d"));

        // 5. Offline Turkish -> English CLIP prompt translation
        QVERIFY(ZepicaPipelineRouter::looksLikeTurkish(QStringLiteral("merkezinde aşçı şapkası ve yemek kitabı")));
        const QString translated = ZepicaPipelineRouter::translatePromptForClip(
            QStringLiteral("ZCI tarzında 3D metalik logo, merkezinde aşçı şapkası ve yemek kitabı"), false);
        QVERIFY(translated.contains(QStringLiteral("chef hat"), Qt::CaseInsensitive));
        QVERIFY(translated.contains(QStringLiteral("open recipe book"), Qt::CaseInsensitive));
    }

    void testModelDownloadRequiresExplicitLicenseConsent()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ZepicaModel model(dir.path());

        // Without explicit consent, download MUST be rejected
        QVERIFY(!model.startModelDownload(QStringLiteral("flux-kontext-dev-gguf"), false));
        QVERIFY(!model.modelDownloadActive());
        QVERIFY(model.lastError().contains(QStringLiteral("lisans"), Qt::CaseInsensitive));

        // Even with consent, catalog placeholder models without verified download sources MUST be rejected
        QVERIFY(!model.startModelDownload(QStringLiteral("flux2-klein-4b"), true));
        QVERIFY(!model.modelDownloadActive());
        QVERIFY(model.lastError().contains(QStringLiteral("kaynağı"), Qt::CaseInsensitive));
    }
};

QTEST_MAIN(ZepicaCoreTest)
#include "ZepicaCoreTest.moc"
