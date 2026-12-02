#include "TurkishPhonetics.h"
#include "ZetoneEngine.h"
#include "ZetoneModel.h"
#include "ZetoneTypes.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::zetone;

class ZetoneCoreTest : public QObject {
    Q_OBJECT

private slots:
    void turkishPhoneticsSyllabificationAndVowelHarmony()
    {
        // Vowel harmony checks
        QCOMPARE(checkVowelHarmony(QStringLiteral("karanlık")), true);
        QCOMPARE(checkVowelHarmony(QStringLiteral("gökyüzü")), true);
        QCOMPARE(checkVowelHarmony(QStringLiteral("istanbul")), false);

        // Syllabification
        QCOMPARE(syllabifyTurkishWord(QStringLiteral("gökyüzü")),
                 QStringList({QStringLiteral("gök"), QStringLiteral("yü"), QStringLiteral("zü")}));
        QCOMPARE(syllabifyTurkishWord(QStringLiteral("şarkı")),
                 QStringList({QStringLiteral("şar"), QStringLiteral("kı")}));

        // Phonetic IPA transcription (ğ lengthening, ç->tʃ, ş->ʃ, ı->ɯ, ö->ø, ü->y, final stress)
        const QString ipaDag = phoneticTranscribeWord(QStringLiteral("dağlar"));
        QVERIFY(ipaDag.contains(QStringLiteral("ː")));
        QVERIFY(ipaDag.contains(QStringLiteral("ˈ")));

        const QString ipaCicek = phoneticTranscribeWord(QStringLiteral("çiçek"));
        QVERIFY(ipaCicek.contains(QStringLiteral("tʃ")));

        const LineProsody lp = analyzeTurkishLine(QStringLiteral("Gökyüzünde parlar yeni ışık"));
        QVERIFY(lp.syllableCount >= 9);
        QVERIFY(lp.phoneticLine.contains(QStringLiteral("ʃ")));
        QVERIFY(lp.phoneticLine.contains(QStringLiteral("ɯ")));
    }

    void validatesRequestsAndErrors()
    {
        CompositionRequest req;
        QString err;
        // Both topic and sampleVerse empty -> rejected
        QVERIFY(!validateCompositionRequest(req, &err));
        QVERIFY(!err.isEmpty());

        req.topic = QStringLiteral("Neon gece");
        req.tempoBpm = 300; // out of range
        QVERIFY(!validateCompositionRequest(req, &err));

        req.tempoBpm = 112;
        req.genreId = QStringLiteral("unknown-genre");
        QVERIFY(!validateCompositionRequest(req, &err));

        req.genreId = QStringLiteral("anatolian-synth");
        req.backend = BackendKind::AnchaRemote;
        req.anchaEndpoint = QStringLiteral("not-a-url");
        QVERIFY(!validateCompositionRequest(req, &err));

        req.anchaEndpoint = QStringLiteral("http://127.0.0.1:8420/v1/zetone/jobs");
        QVERIFY(validateCompositionRequest(req, &err));
    }

    void composesLyricsWavMetadataAndAnchaPayloadAtomically()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dataDir = tempDir.filePath(QStringLiteral("zetone-data"));

        ZetoneEngine engine(dataDir);

        // 1. Compose from topic + sample verse (local-dev WAV)
        CompositionRequest req;
        req.topic = QStringLiteral("İstanbul'da neon gece");
        req.sampleVerse = QStringLiteral("Mavi ışıklar vurur sahile sessizce\nKalbim atar bu şehrin ritmiyle");
        req.genreId = QStringLiteral("anatolian-synth");
        req.vocalProfileId = QStringLiteral("tr-female-clear");
        req.mood = QStringLiteral("neon-night");
        req.tempoBpm = 112;
        req.durationSeconds = 6;
        req.seed = 4242;

        CompositionRecord rec;
        QString err;
        QVERIFY2(engine.compose(req, rec, &err), qPrintable(err));
        QCOMPARE(rec.status, QStringLiteral("completed"));
        QCOMPARE(rec.seed, 4242);
        QVERIFY(rec.totalSyllables > 30);
        QVERIFY(rec.lyrics.contains(QStringLiteral("Mavi ışıklar vurur sahile sessizce")));
        QVERIFY(QFile::exists(rec.audioPath));
        QVERIFY(QFile::exists(rec.lyricsPath));
        QVERIFY(QFile::exists(rec.metadataPath));
        QCOMPARE(rec.sha256.size(), 64);

        // Verify valid RIFF/WAVE header on disk
        QFile wavFile(rec.audioPath);
        QVERIFY(wavFile.open(QIODevice::ReadOnly));
        const QByteArray header = wavFile.read(12);
        QVERIFY(header.startsWith("RIFF"));
        QCOMPARE(header.mid(8, 4), QByteArrayLiteral("WAVE"));
        QVERIFY(wavFile.size() > 44);
        wavFile.close();

        // Verify metadata JSON includes Turkish prosody
        QFile metaFile(rec.metadataPath);
        QVERIFY(metaFile.open(QIODevice::ReadOnly));
        const QJsonDocument metaDoc = QJsonDocument::fromJson(metaFile.readAll());
        QVERIFY(metaDoc.isObject());
        QCOMPARE(metaDoc.object().value(QStringLiteral("schema")).toString(),
                 QStringLiteral("zethropol.zetone.output.v1"));
        QVERIFY(metaDoc.object().value(QStringLiteral("turkishProsody")).isArray());

        // 2. ANCHA remote job contract
        CompositionRequest anchaReq = req;
        anchaReq.backend = BackendKind::AnchaRemote;
        anchaReq.anchaEndpoint = QStringLiteral("https://ancha.local:8420/v1/zetone/jobs");
        const MusicProfile mp = resolveMusicProfile(anchaReq.genreId);
        const VocalProfile vp = resolveVocalProfile(anchaReq.vocalProfileId);
        const LyricsProsodyReport prosody = analyzeLyricsProsody(rec.lyrics);
        const QJsonObject payload = buildAnchaMusicJobPayload(anchaReq, mp, vp, rec.lyrics, prosody, 777);
        QCOMPARE(payload.value(QStringLiteral("schema")).toString(),
                 QStringLiteral("zethropol.zetone.ancha-job.v1"));
        QCOMPARE(payload.value(QStringLiteral("parameters")).toObject().value(QStringLiteral("language")).toString(),
                 QStringLiteral("tr-TR"));

        CompositionRecord anchaRec;
        QVERIFY2(engine.compose(anchaReq, anchaRec, &err), qPrintable(err));
        QCOMPARE(anchaRec.status, QStringLiteral("queued_ancha"));

        // 3. Reload history in ZetoneModel and delete
        ZetoneModel model(dataDir);
        QCOMPARE(model.totalCount(), 2);
        QVERIFY(model.deleteRecord(rec.id));
        QCOMPARE(model.totalCount(), 1);
        QVERIFY(!QFile::exists(rec.audioPath));
    }

    void executesAnchaEnvelopeWithTurkishPhonetics()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZetoneEngine engine(tempDir.filePath(QStringLiteral("zetone-ancha")));

        const QJsonObject env{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zetone.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZETONE")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("topic"), QStringLiteral("Boğazda neon gece")},
                {QStringLiteral("sampleVerse"), QStringLiteral("Işıklar yansır mavi sulara")},
                {QStringLiteral("genreId"), QStringLiteral("turkish-rock")},
                {QStringLiteral("vocalProfileId"), QStringLiteral("tr-female-clear")},
                {QStringLiteral("tempoBpm"), 124},
                {QStringLiteral("durationSeconds"), 6},
                {QStringLiteral("seed"), 303}
            }}
        };
        CompositionRecord rec;
        QJsonObject res;
        QString err;
        QVERIFY2(engine.executeAnchaEnvelope(env, rec, &res, &err), qPrintable(err));
        QCOMPARE(res.value(QStringLiteral("subsystem")).toString(), QStringLiteral("ZETONE"));
        QCOMPARE(res.value(QStringLiteral("genreId")).toString(), QStringLiteral("turkish-rock"));
        QCOMPARE(res.value(QStringLiteral("turkishPhoneticsApplied")).toBool(), true);
        QVERIFY(res.value(QStringLiteral("totalSyllables")).toInt() > 20);
        QVERIFY(res.value(QStringLiteral("vowelHarmonyRatio")).toDouble() > 0.5);
        QVERIFY(rec.lyrics.contains(QStringLiteral("Işıklar yansır mavi sulara")));
        QVERIFY(!rec.lyrics.contains(QStringLiteral("ZETONE"), Qt::CaseInsensitive));
        QVERIFY(!rec.lyrics.contains(QStringLiteral("Zethropol"), Qt::CaseInsensitive));
        QVERIFY(QFile::exists(rec.audioPath));
        QVERIFY(QFile::exists(rec.lyricsPath));
    }

    void generatedLyricsNeverContainBrandOrSystemNames()
    {
        const QStringList moods = {
            QStringLiteral("neon-night"),
            QStringLiteral("melancholic"),
            QStringLiteral("energetic"),
            QStringLiteral("epic"),
            QStringLiteral("calm")
        };
        for (const MusicProfile &mp : builtinMusicProfiles()) {
            for (const QString &mood : moods) {
                CompositionRequest req;
                req.topic = QStringLiteral("Yıldızlı gece yürüyüşü");
                req.genreId = mp.id;
                req.mood = mood;
                req.tempoBpm = mp.defaultBpm;

                const QString lyricsEven = ZetoneEngine::generateTurkishLyrics(req, mp, 100);
                const QString lyricsOdd = ZetoneEngine::generateTurkishLyrics(req, mp, 101);
                for (const QString &lyrics : {lyricsEven, lyricsOdd}) {
                    QVERIFY(!lyrics.contains(QStringLiteral("ZETONE"), Qt::CaseInsensitive));
                    QVERIFY(!lyrics.contains(QStringLiteral("Zethropol"), Qt::CaseInsensitive));
                    const LyricsProsodyReport prosody = analyzeLyricsProsody(lyrics);
                    QVERIFY(prosody.totalSyllables > 30);
                    QVERIFY(!prosody.lines.isEmpty());
                }
            }
        }
    }

    void httpWorkerBridgeCarriesTurkishPhoneticsAndFallbackMetadata()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        ZetoneEngine engine(tempDir.filePath(QStringLiteral("zetone-bridge")));

        CompositionRequest synthReq;
        synthReq.topic = QStringLiteral("Deniz kenarında akşam");
        synthReq.genreId = QStringLiteral("anatolian-synth");
        synthReq.tempoBpm = 112;
        synthReq.durationSeconds = 4;
        const QByteArray validWav = ZetoneEngine::synthesizeLocalDevWav(
            synthReq, resolveMusicProfile(synthReq.genreId), 77);
        const QByteArray jsonBody = QJsonDocument(QJsonObject{
            {QStringLiteral("audioBase64"), QString::fromLatin1(validWav.toBase64())}
        }).toJson(QJsonDocument::Compact);

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QByteArray capturedPayload;
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, jsonBody, &capturedPayload]() {
                capturedPayload.append(sock->readAll());
                const int idx = capturedPayload.indexOf("\r\n\r\n");
                if (idx >= 0) {
                    const QByteArray resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                        + QByteArray::number(jsonBody.size()) + "\r\nConnection: close\r\n\r\n" + jsonBody;
                    sock->write(resp);
                    sock->flush();
                    sock->disconnectFromHost();
                }
            });
        });

        const QString workerUrl = QStringLiteral("http://127.0.0.1:%1/compose").arg(server.serverPort());
        qputenv("ZETONE_BACKEND_URL", workerUrl.toUtf8());

        CompositionRecord liveRec;
        QString err;
        QVERIFY2(engine.compose(synthReq, liveRec, &err), qPrintable(err));
        QCOMPARE(liveRec.backendMode, QStringLiteral("http-worker"));
        QVERIFY(QFile::exists(liveRec.audioPath));

        // Verify TurkishPhonetics data was carried in the worker payload
        QVERIFY(capturedPayload.contains("phonetic") || capturedPayload.contains("syllable"));

        // Verify metadata JSON records backendMode
        QFile metaFile(liveRec.metadataPath);
        QVERIFY(metaFile.open(QIODevice::ReadOnly));
        const QJsonObject metaObj = QJsonDocument::fromJson(metaFile.readAll()).object();
        QCOMPARE(metaObj.value(QStringLiteral("backendMode")).toString(), QStringLiteral("http-worker"));

        // Close server -> clean fallback to local-dev-fallback
        server.close();
        CompositionRecord fbRec;
        QVERIFY2(engine.compose(synthReq, fbRec, &err), qPrintable(err));
        QCOMPARE(fbRec.backendMode, QStringLiteral("local-dev-fallback"));
        QVERIFY(!fbRec.fallbackReason.isEmpty());
        QVERIFY(QFile::exists(fbRec.audioPath));

        qunsetenv("ZETONE_BACKEND_URL");
    }
};

QTEST_GUILESS_MAIN(ZetoneCoreTest)
#include "ZetoneCoreTest.moc"
