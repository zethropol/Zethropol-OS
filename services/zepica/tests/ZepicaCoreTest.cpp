#include "ZepicaEngine.h"
#include "ZepicaModel.h"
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
};

QTEST_MAIN(ZepicaCoreTest)
#include "ZepicaCoreTest.moc"
