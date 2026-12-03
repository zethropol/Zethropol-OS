#include "AnchaModel.h"
#include "AnchaOrchestrator.h"
#include "AnchaTypes.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::ancha;

class AnchaCoreTest : public QObject {
    Q_OBJECT

private slots:
    void acceptsZepicaAndZetoneSchemasAndRejectsInvalid()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AnchaOrchestrator orch(tempDir.path());

        // Valid ZEPICA v1 job envelope
        const QJsonObject zepicaJob{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("Neon lacivert anime şehir")},
                {QStringLiteral("styleMode"), QStringLiteral("anime")},
                {QStringLiteral("width"), 768},
                {QStringLiteral("height"), 512}
            }}
        };

        // Valid ZETONE v1 job envelope
        const QJsonObject zetoneJob{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zetone.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZETONE")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("topic"), QStringLiteral("İstanbul'da gece")},
                {QStringLiteral("genreId"), QStringLiteral("anatolian-synth")},
                {QStringLiteral("vocalProfileId"), QStringLiteral("tr-female-clear")},
                {QStringLiteral("tempoBpm"), 112}
            }}
        };

        // Invalid schema rejected
        const QJsonObject invalidJob{
            {QStringLiteral("schema"), QStringLiteral("unknown.v99")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{{QStringLiteral("prompt"), QStringLiteral("x")}}}
        };

        QString err;
        QVERIFY(orch.submitJob(invalidJob, JobPriority::Normal, QString(), 0, QString(), &err).isEmpty());
        QVERIFY(!err.isEmpty());

        // Submit Low-priority ZEPICA first, then Critical-priority ZETONE -> ZETONE must dispatch first!
        const QString lowId = orch.submitJob(zepicaJob, JobPriority::Low, QString(), 0, QString(), &err);
        QVERIFY2(!lowId.isEmpty(), qPrintable(err));

        const QString critId = orch.submitJob(zetoneJob, JobPriority::Critical, QString(), 0, QString(), &err);
        QVERIFY2(!critId.isEmpty(), qPrintable(err));

        const QString firstDispatched = orch.dispatchNext(&err);
        QCOMPARE(firstDispatched, critId);
        QCOMPARE(orch.findJob(critId)->status, JobStatus::Completed);

        const QString secondDispatched = orch.dispatchNext(&err);
        QCOMPARE(secondDispatched, lowId);
        QCOMPARE(orch.findJob(lowId)->status, JobStatus::Completed);
    }

    void multiStepCreativePipelineAndPersistence()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dataDir = tempDir.filePath(QStringLiteral("ancha-state"));

        QStringList ids;
        {
            AnchaOrchestrator orch(dataDir);
            orch.setAllowMockExecution(true);
            QString pipeId;
            QString err;
            ids = orch.submitCreativePipeline(
                QStringLiteral("Gece yarısı Anadolu synthwave yolculuğu"),
                QStringLiteral("anatolian-synth"),
                QStringLiteral("anime"),
                &pipeId,
                &err);
            QVERIFY2(ids.size() == 3, qPrintable(err));
            QVERIFY(!pipeId.isEmpty());

            // Step 0 (ZCI) must run before Step 1 (ZETONE) and Step 2 (ZEPICA)
            const QString first = orch.dispatchNext(&err);
            QCOMPARE(first, ids.at(0));
            QVERIFY(isJobStatusSatisfied(orch.findJob(ids.at(0))->status, true));
            QCOMPARE(orch.findJob(ids.at(1))->status, JobStatus::Queued);
            QCOMPARE(orch.findJob(ids.at(2))->status, JobStatus::Queued);

            // Run remaining 2 jobs (ZETONE + ZEPICA)
            const int rem = orch.runAllPending(&err);
            QCOMPARE(rem, 2);
            QVERIFY(isJobStatusSatisfied(orch.findJob(ids.at(1))->status, true));
            QVERIFY(isJobStatusSatisfied(orch.findJob(ids.at(2))->status, true));
        }

        // Verify atomic state.json on disk and reload cleanly
        const QString stateFile = dataDir + QStringLiteral("/state.json");
        QVERIFY(QFile::exists(stateFile));

        AnchaOrchestrator reloaded(dataDir);
        QCOMPARE(reloaded.jobs().size(), 3);
        for (const QString &id : ids) {
            QVERIFY(reloaded.findJob(id) != nullptr);
            QVERIFY(isJobStatusSatisfied(reloaded.findJob(id)->status, true));
        }
    }

    void resourceBudgetGuardAndHealthRecovery()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AnchaOrchestrator orch(tempDir.path());

        // Set tiny VRAM budget (2048 MB) -> ZEPICA requires 6144 MB, so dispatch must hold cleanly
        orch.setResourceBudget(2048, 32768);
        const QJsonObject zepicaJob{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zepica.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEPICA")},
            {QStringLiteral("parameters"), QJsonObject{
                {QStringLiteral("prompt"), QStringLiteral("Test")},
                {QStringLiteral("width"), 512},
                {QStringLiteral("height"), 512}
            }}
        };
        QString err;
        const QString jobId = orch.submitJob(zepicaJob, JobPriority::High, QString(), 0, QString(), &err);
        QVERIFY(!jobId.isEmpty());
        QVERIFY(orch.dispatchNext(&err).isEmpty()); // held due to VRAM budget

        // Restore budget, mark worker unhealthy -> retries, then recover health -> completes!
        orch.setResourceBudget(16384, 32768);
        QVERIFY(orch.setModelHealth(QStringLiteral("zepica"), false, &err));

        QCOMPARE(orch.dispatchNext(&err), jobId);
        QCOMPARE(orch.findJob(jobId)->status, JobStatus::Queued);
        QCOMPARE(orch.findJob(jobId)->retryCount, 1);

        QVERIFY(orch.setModelHealth(QStringLiteral("zepica"), true, &err));
        QCOMPARE(orch.dispatchNext(&err), jobId);
        QCOMPARE(orch.findJob(jobId)->status, JobStatus::Completed);
    }

    void separatesDevPcAndAnchaProdProfilesAndRoutesZepicaZetone()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dataDir = tempDir.filePath(QStringLiteral("ancha-profiles"));

        {
            AnchaOrchestrator orch(dataDir);
            QCOMPARE(orch.executionProfile(), ExecutionProfile::DevPc);
            QCOMPARE(orch.budget().totalRamMb, 32768);

            // Submit both anime & photorealistic ZEPICA jobs + ZETONE lyrics/phonetics job
            QString err;
            const QString animeId = orch.submitZepicaJob(
                QStringLiteral("Neon lacivert anime karakter"),
                QStringLiteral("anime"), QStringLiteral("anime-neon"),
                512, 512, 28, JobPriority::High, &err);
            QVERIFY2(!animeId.isEmpty(), qPrintable(err));

            const QString photoId = orch.submitZepicaJob(
                QStringLiteral("Stüdyo fotogerçekçi portre"),
                QStringLiteral("photorealistic"), QStringLiteral("photo-studio"),
                512, 512, 36, JobPriority::Normal, &err);
            QVERIFY2(!photoId.isEmpty(), qPrintable(err));

            const QString badId = orch.submitZepicaJob(
                QStringLiteral("Geçersiz stil"),
                QStringLiteral("pixel-invalid"), QString(),
                512, 512, 28, JobPriority::Normal, &err);
            QVERIFY(badId.isEmpty());

            const QString songId = orch.submitZetoneJob(
                QStringLiteral("Anadolu gecesi"),
                QStringLiteral("Yıldızlar altında yeni bir şarkı"),
                QStringLiteral("anatolian-synth"),
                QStringLiteral("tr-female-clear"),
                112, 6, JobPriority::High, &err);
            QVERIFY2(!songId.isEmpty(), qPrintable(err));

            QCOMPARE(orch.runAllPending(&err), 3);
            QCOMPARE(orch.findJob(animeId)->status, JobStatus::Completed);
            QCOMPARE(orch.findJob(photoId)->status, JobStatus::Completed);
            QCOMPARE(orch.findJob(songId)->status, JobStatus::Completed);

            // Switch to separate physical ANCHA production profile and verify persistence
            QVERIFY2(orch.setExecutionProfile(ExecutionProfile::AnchaProduction, &err), qPrintable(err));
            QCOMPARE(orch.executionProfile(), ExecutionProfile::AnchaProduction);
            QCOMPARE(orch.budget().totalVramMb, 49152);
            QCOMPARE(orch.budget().totalRamMb, 131072);
        }

        AnchaOrchestrator reloaded(dataDir);
        QCOMPARE(reloaded.executionProfile(), ExecutionProfile::AnchaProduction);
        QCOMPARE(reloaded.budget().totalVramMb, 49152);
    }

    void ollamaWorkerSendsKeepAliveZeroAndFallsBackCleanlyWhenOffline()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QList<QJsonObject> capturedBodies;
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, &capturedBodies]() {
                const QByteArray data = sock->readAll();
                const int idx = data.indexOf("\r\n\r\n");
                if (idx >= 0) {
                    const QJsonDocument doc = QJsonDocument::fromJson(data.mid(idx + 4));
                    if (doc.isObject()) capturedBodies.append(doc.object());
                }
                const QByteArray body = R"({"model":"gemma3:4b","response":"Ollama yanıtı hazır","done":true})";
                const QByteArray resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                sock->write(resp);
                sock->flush();
                sock->disconnectFromHost();
            });
        });

        const QString liveUrl = QStringLiteral("http://127.0.0.1:%1/api/generate").arg(server.serverPort());
        AnchaOrchestrator orch(tempDir.path());
        OllamaRuntimeConfig cfg = orch.ollamaConfig();
        cfg.devPcEndpoint = liveUrl;
        cfg.prodEndpoint = liveUrl;
        cfg.timeoutMs = 2000;
        orch.setOllamaConfig(cfg);

        // 1. dev-pc ZCI job hits Ollama with gemma3:4b and keep_alive=0
        QString err;
        const QJsonObject zciEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zci.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
            {QStringLiteral("parameters"), QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Merhaba ZCI")}}}
        };
        const QString zciId = orch.submitJob(zciEnv, JobPriority::High, QString(), 0, QString(), &err);
        QVERIFY2(!zciId.isEmpty(), qPrintable(err));
        QCOMPARE(orch.dispatchNext(&err), zciId);
        const AnchaJob *zciJob = orch.findJob(zciId);
        QVERIFY(zciJob != nullptr);
        QCOMPARE(zciJob->status, JobStatus::Completed);
        QCOMPARE(zciJob->result.value(QStringLiteral("executionBackend")).toString(), QStringLiteral("ollama"));
        QCOMPARE(zciJob->result.value(QStringLiteral("ollamaModel")).toString(), QStringLiteral("gemma3:4b"));
        QCOMPARE(zciJob->result.value(QStringLiteral("keepAlive")).toString(), QStringLiteral("5m"));
        QCOMPARE(zciJob->result.value(QStringLiteral("fallbackUsed")).toBool(true), false);
        QVERIFY(!capturedBodies.isEmpty());
        QCOMPARE(capturedBodies.last().value(QStringLiteral("keep_alive")).toString(), QStringLiteral("5m"));
        QCOMPARE(capturedBodies.last().value(QStringLiteral("model")).toString(), QStringLiteral("gemma3:4b"));
        QCOMPARE(capturedBodies.last().value(QStringLiteral("think")).toBool(true), false);
        QCOMPARE(capturedBodies.last().value(QStringLiteral("options")).toObject().value(QStringLiteral("num_predict")).toInt(0), 256);
        QCOMPARE(capturedBodies.last().value(QStringLiteral("options")).toObject().value(QStringLiteral("temperature")).toDouble(0.0), 0.35);

        // 2. ancha-prod ZEKANS job uses prod model (qwen2.5-coder:14b) and keep_alive="5m"
        QVERIFY(orch.setExecutionProfile(ExecutionProfile::AnchaProduction, &err));
        const QJsonObject zekansEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zekans.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZEKANS")},
            {QStringLiteral("parameters"), QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Birim test yaz")}}}
        };
        const QString zekansId = orch.submitJob(zekansEnv, JobPriority::High, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), zekansId);
        QCOMPARE(orch.findJob(zekansId)->result.value(QStringLiteral("ollamaModel")).toString(), QStringLiteral("qwen2.5-coder:14b"));
        QCOMPARE(capturedBodies.last().value(QStringLiteral("model")).toString(), QStringLiteral("qwen2.5-coder:14b"));
        QCOMPARE(capturedBodies.last().value(QStringLiteral("keep_alive")).toString(), QStringLiteral("5m"));
        QVERIFY(!capturedBodies.last().contains(QStringLiteral("think")));
        QVERIFY(!capturedBodies.last().value(QStringLiteral("options")).toObject().contains(QStringLiteral("num_predict")));

        // 3. Offline Ollama fails when mock is disabled (default)
        server.close();
        QCOMPARE(orch.allowMockExecution(), false);
        const QString offlineFailId = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), offlineFailId);
        const AnchaJob *offlineFailJob = orch.findJob(offlineFailId);
        QCOMPARE(offlineFailJob->status, JobStatus::Failed);
        QCOMPARE(jobExecutionBackend(*offlineFailJob), QStringLiteral("ollama"));
        QCOMPARE(jobFallbackUsed(*offlineFailJob), false);
        QVERIFY(!offlineFailJob->errorMessage.isEmpty());

        // 4. Offline Ollama uses CompletedDegraded fallback only when mock mode is explicitly enabled
        orch.setAllowMockExecution(true);
        const QString offlineDegradedId = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), offlineDegradedId);
        const AnchaJob *offlineJob = orch.findJob(offlineDegradedId);
        QCOMPARE(offlineJob->status, JobStatus::CompletedDegraded);
        QCOMPARE(jobExecutionBackend(*offlineJob), QStringLiteral("local-mock-fallback"));
        QCOMPARE(jobFallbackUsed(*offlineJob), true);
        QVERIFY(!jobFallbackReason(*offlineJob).isEmpty());
    }

    void ollamaModelNotFoundFailsWithoutMockAndDegradesWithMock()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QObject::connect(&server, &QTcpServer::newConnection, &server, [&]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock]() {
                sock->readAll();
                const QByteArray body = R"({"error":"model 'nonexistent:latest' not found"})";
                const QByteArray resp = "HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nContent-Length: "
                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                sock->write(resp);
                sock->flush();
                sock->disconnectFromHost();
            });
        });

        AnchaOrchestrator orch(tempDir.path());
        OllamaRuntimeConfig cfg = orch.ollamaConfig();
        cfg.devPcEndpoint = QStringLiteral("http://127.0.0.1:%1/api/generate").arg(server.serverPort());
        cfg.devPcZciModel = QStringLiteral("nonexistent:latest");
        cfg.allowMockExecution = false;
        orch.setOllamaConfig(cfg);

        QString err;
        const QJsonObject zciEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zci.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
            {QStringLiteral("parameters"), QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Test")}}}
        };

        const QString failId = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), failId);
        const AnchaJob *failJob = orch.findJob(failId);
        QCOMPARE(failJob->status, JobStatus::Failed);
        QVERIFY(failJob->errorMessage.contains(QStringLiteral("not found")));

        orch.setAllowMockExecution(true);
        const QString degId = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), degId);
        QCOMPARE(orch.findJob(degId)->status, JobStatus::CompletedDegraded);
        QCOMPARE(jobFallbackUsed(*orch.findJob(degId)), true);
    }

    void missingAndFailingCliWorkersRespectMockPolicy()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        // 1. Missing ZEPICA CLI fails when mock is disabled, degrades when mock is enabled
        qputenv("ZETHROPOL_ZEPICA_CLI", QByteArrayLiteral("/nonexistent/zethropol-zepica-cli-missing"));
        {
            AnchaOrchestrator orch(tempDir.path());
            QString err;
            const QString id1 = orch.submitZepicaJob(QStringLiteral("Test"), QStringLiteral("anime"), QString(), 512, 512, 20, JobPriority::Normal, &err);
            QVERIFY(!id1.isEmpty());
            QCOMPARE(orch.dispatchNext(&err), id1);
            QCOMPARE(orch.findJob(id1)->status, JobStatus::Failed);
            QCOMPARE(jobExecutionBackend(*orch.findJob(id1)), QStringLiteral("local-cli"));

            orch.setAllowMockExecution(true);
            const QString id2 = orch.submitZepicaJob(QStringLiteral("Test"), QStringLiteral("anime"), QString(), 512, 512, 20, JobPriority::Normal, &err);
            QCOMPARE(orch.dispatchNext(&err), id2);
            QCOMPARE(orch.findJob(id2)->status, JobStatus::CompletedDegraded);
            QCOMPARE(jobFallbackUsed(*orch.findJob(id2)), true);
        }
        qunsetenv("ZETHROPOL_ZEPICA_CLI");

        // 2. Failing ZETONE CLI (exit code 1) ALWAYS fails even when mock is enabled
        const QString fakeFailCli = tempDir.filePath(QStringLiteral("fake-zetone-fail.sh"));
        {
            QFile f(fakeFailCli);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("#!/bin/sh\necho 'sentetik zetone hatasi' >&2\nexit 1\n");
            f.close();
            QVERIFY(f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        }
        qputenv("ZETHROPOL_ZETONE_CLI", fakeFailCli.toUtf8());
        {
            AnchaOrchestrator orch(tempDir.path());
            orch.setAllowMockExecution(true);
            QString err;
            const QString id = orch.submitZetoneJob(QStringLiteral("Test"), QString(), QStringLiteral("anatolian-synth"), QStringLiteral("tr-female-clear"), 112, 8, JobPriority::Normal, &err);
            QVERIFY(!id.isEmpty());
            QCOMPARE(orch.dispatchNext(&err), id);
            QCOMPARE(orch.findJob(id)->status, JobStatus::Failed);
            QVERIFY(orch.findJob(id)->errorMessage.contains(QStringLiteral("sentetik zetone hatasi")));
        }
        qunsetenv("ZETHROPOL_ZETONE_CLI");
    }

    void explicitLocalMockModeRequiresAllowMockFlag()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        AnchaOrchestrator orch(tempDir.path());

        ModelWorkerInfo mockZci = orch.models().first();
        mockZci.endpoint = QStringLiteral("local-mock://zci");
        QString err;
        QVERIFY(orch.registerModel(mockZci, &err));

        const QJsonObject zciEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zci.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
            {QStringLiteral("parameters"), QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Mock testi")}}}
        };

        // Mock closed -> Failed
        const QString idClosed = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), idClosed);
        QCOMPARE(orch.findJob(idClosed)->status, JobStatus::Failed);

        // Mock open -> Mocked (not Completed!)
        orch.setAllowMockExecution(true);
        const QString idOpen = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QCOMPARE(orch.dispatchNext(&err), idOpen);
        QCOMPARE(orch.findJob(idOpen)->status, JobStatus::Mocked);
        QCOMPARE(jobExecutionBackend(*orch.findJob(idOpen)), QStringLiteral("local-mock"));
    }

    void migratesLegacyV1StatePreservingCustomEndpointsAndJobs()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString statePath = tempDir.filePath(QStringLiteral("state.json"));

        // Write legacy v1 state.json with old local-mock://zci and custom http endpoint for zekans
        const QJsonObject legacyRoot{
            {QStringLiteral("version"), 1},
            {QStringLiteral("subsystem"), QStringLiteral("ANCHA")},
            {QStringLiteral("executionProfile"), QStringLiteral("dev-pc")},
            {QStringLiteral("models"), QJsonArray{
                QJsonObject{
                    {QStringLiteral("id"), QStringLiteral("zci")},
                    {QStringLiteral("displayName"), QStringLiteral("ZCI")},
                    {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
                    {QStringLiteral("schemaVersion"), QStringLiteral("zethropol.zci.ancha-job.v1")},
                    {QStringLiteral("endpoint"), QStringLiteral("local-mock://zci")},
                    {QStringLiteral("capabilities"), QJsonArray{QStringLiteral("turkish-chat")}},
                    {QStringLiteral("vramMbRequired"), 4096},
                    {QStringLiteral("ramMbRequired"), 4096},
                    {QStringLiteral("maxConcurrentJobs"), 2},
                    {QStringLiteral("healthy"), true}
                },
                QJsonObject{
                    {QStringLiteral("id"), QStringLiteral("zekans")},
                    {QStringLiteral("displayName"), QStringLiteral("ZEKANS")},
                    {QStringLiteral("subsystem"), QStringLiteral("ZEKANS")},
                    {QStringLiteral("schemaVersion"), QStringLiteral("zethropol.zekans.ancha-job.v1")},
                    {QStringLiteral("endpoint"), QStringLiteral("http://127.0.0.1:22434/api/generate")},
                    {QStringLiteral("capabilities"), QJsonArray{QStringLiteral("deterministic-coding")}},
                    {QStringLiteral("vramMbRequired"), 4096},
                    {QStringLiteral("ramMbRequired"), 4096},
                    {QStringLiteral("maxConcurrentJobs"), 1},
                    {QStringLiteral("healthy"), true}
                }
            }},
            {QStringLiteral("jobs"), QJsonArray{
                QJsonObject{
                    {QStringLiteral("id"), QStringLiteral("legacy-job-1")},
                    {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
                    {QStringLiteral("modelId"), QStringLiteral("zci")},
                    {QStringLiteral("schema"), QStringLiteral("zethropol.zci.ancha-job.v1")},
                    {QStringLiteral("status"), QStringLiteral("completed")},
                    {QStringLiteral("priority"), QStringLiteral("normal")},
                    {QStringLiteral("payload"), QJsonObject{}},
                    {QStringLiteral("result"), QJsonObject{{QStringLiteral("executionBackend"), QStringLiteral("local-mock")}}}
                }
            }}
        };
        {
            QFile f(statePath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QJsonDocument(legacyRoot).toJson(QJsonDocument::Indented));
            f.close();
        }

        AnchaOrchestrator orch(tempDir.path());
        // Legacy job preserved
        QVERIFY(orch.findJob(QStringLiteral("legacy-job-1")) != nullptr);
        // ZCI migrated from local-mock://zci to ollama://...
        QString zciEndpoint, zekansEndpoint;
        bool hasZepica = false, hasZetone = false;
        for (const ModelWorkerInfo &m : orch.models()) {
            if (m.id == QStringLiteral("zci")) zciEndpoint = m.endpoint;
            if (m.id == QStringLiteral("zekans")) zekansEndpoint = m.endpoint;
            if (m.id == QStringLiteral("zepica")) hasZepica = true;
            if (m.id == QStringLiteral("zetone")) hasZetone = true;
        }
        QCOMPARE(zciEndpoint, QStringLiteral("ollama://127.0.0.1:11434/api/generate"));
        // Custom user endpoint for ZEKANS preserved!
        QCOMPARE(zekansEndpoint, QStringLiteral("http://127.0.0.1:22434/api/generate"));
        // Missing default workers appended
        QVERIFY(hasZepica);
        QVERIFY(hasZetone);

        // Verify persisted state.json upgraded to version 2
        QFile f(statePath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        QCOMPARE(doc.object().value(QStringLiteral("version")).toInt(), 2);
    }

    void guiModelAndRuntimeConfigConsistency()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        // Write ancha.conf in dataDir
        const QString confPath = tempDir.filePath(QStringLiteral("ancha.conf"));
        {
            QFile f(confPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Orchestrator]\nallow_mock=true\n[Ollama.DevPc]\nendpoint=http://127.0.0.1:19999/api/generate\nzci_model=custom-zci:1b\n");
            f.close();
        }

        AnchaModel model(tempDir.path());
        QCOMPARE(model.allowMockExecution(), true);
        QVERIFY(model.startCreativePipeline(QStringLiteral("GUI tutarlılık testi")));
        QCOMPARE(model.runQueue(), 3);
        QCOMPARE(model.totalJobs(), 3);
        QVERIFY(model.degradedJobs() >= 1);

        // Verify new QML roles are populated
        const QModelIndex idx = model.index(0, 0);
        QVERIFY(!model.data(idx, AnchaModel::ExecutionBackendRole).toString().isEmpty());
        QVERIFY(!model.data(idx, AnchaModel::ExecutionModeLabelRole).toString().isEmpty());
        QVERIFY(!model.data(idx, AnchaModel::UsedModelRole).toString().isEmpty());
    }

    void pipelineDegradedLineageAndContinuationPolicy()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        // 1. Default policy (allowMockExecution=false): Failed/Degraded upstream blocks downstream
        {
            AnchaOrchestrator orch(tempDir.filePath(QStringLiteral("p-block")));
            QString pipeId, err;
            const QStringList ids = orch.submitCreativePipeline(QStringLiteral("Blok testi"), QStringLiteral("anatolian-synth"), QStringLiteral("anime"), &pipeId, &err);
            QCOMPARE(ids.size(), 3);

            // Allow ZCI to complete as CompletedDegraded, then switch back to default production policy
            orch.setAllowMockExecution(true);
            QCOMPARE(orch.dispatchNext(&err), ids.at(0));
            QCOMPARE(orch.findJob(ids.at(0))->status, JobStatus::CompletedDegraded);

            orch.setAllowMockExecution(false);
            QVERIFY(orch.dispatchNext(&err).isEmpty());
            QCOMPARE(orch.findJob(ids.at(1))->status, JobStatus::Failed);
            QCOMPARE(orch.findJob(ids.at(2))->status, JobStatus::Failed);
            QVERIFY(orch.findJob(ids.at(1))->errorMessage.contains(QStringLiteral("mock/degraded")));
        }

        // 2. Explicit mock policy (allowMockExecution=true): downstream runs but preserves degraded lineage
        {
            AnchaOrchestrator orch(tempDir.filePath(QStringLiteral("p-lineage")));
            orch.setAllowMockExecution(true);
            QString pipeId, err;
            const QStringList ids = orch.submitCreativePipeline(QStringLiteral("Lineage testi"), QStringLiteral("anatolian-synth"), QStringLiteral("anime"), &pipeId, &err);
            QCOMPARE(ids.size(), 3);
            QCOMPARE(orch.runAllPending(&err), 3);

            QCOMPARE(orch.findJob(ids.at(0))->status, JobStatus::CompletedDegraded);
            QCOMPARE(orch.findJob(ids.at(1))->status, JobStatus::CompletedDegraded);
            QCOMPARE(orch.findJob(ids.at(2))->status, JobStatus::CompletedDegraded);
            QCOMPARE(jobDegradedUpstream(*orch.findJob(ids.at(1))), true);
            QCOMPARE(jobDegradedUpstream(*orch.findJob(ids.at(2))), true);
            QCOMPARE(orch.findJob(ids.at(1))->result.value(QStringLiteral("upstreamJobId")).toString(), ids.at(0));
        }

        // 3. Cancelled upstream blocks downstream
        {
            AnchaOrchestrator orch(tempDir.filePath(QStringLiteral("p-cancel")));
            QString pipeId, err;
            const QStringList ids = orch.submitCreativePipeline(QStringLiteral("Cancel testi"), QStringLiteral("anatolian-synth"), QStringLiteral("anime"), &pipeId, &err);
            QVERIFY(orch.cancelJob(ids.at(0), &err));
            QVERIFY(orch.dispatchNext(&err).isEmpty());
            QCOMPARE(orch.findJob(ids.at(1))->status, JobStatus::Failed);
            QCOMPARE(orch.findJob(ids.at(2))->status, JobStatus::Failed);
        }
    }

    void loadsIndependentDevPcAndAnchaProdTimeouts()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString confPath = tempDir.filePath(QStringLiteral("ancha.conf"));
        {
            QFile f(confPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Ollama.DevPc]\ntimeout_ms=3500\n[Ollama.AnchaProd]\ntimeout_ms=22000\n");
            f.close();
        }
        AnchaOrchestrator orch(tempDir.path());
        QCOMPARE(orch.ollamaConfig().timeoutMs, 3500);
        QCOMPARE(orch.ollamaConfig().prodTimeoutMs, 22000);

        // Invalid out-of-range timeout falls back to safe default
        {
            QFile f(confPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Ollama.DevPc]\ntimeout_ms=50\n[Ollama.AnchaProd]\ntimeout_ms=999999\n");
            f.close();
        }
        QVERIFY(orch.reload());
        QCOMPARE(orch.ollamaConfig().timeoutMs, 4000);
        QCOMPARE(orch.ollamaConfig().prodTimeoutMs, 15000);
    }

    void ollamaTimeoutAbortsCleanlyWithClearMessage()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        // Slow server that accepts connection and never responds before timeout
        QTcpServer slowServer;
        QVERIFY(slowServer.listen(QHostAddress::LocalHost, 0));
        QList<QTcpSocket *> heldSockets;
        QObject::connect(&slowServer, &QTcpServer::newConnection, &slowServer, [&]() {
            heldSockets.append(slowServer.nextPendingConnection());
        });

        AnchaOrchestrator orch(tempDir.path());
        OllamaRuntimeConfig cfg = orch.ollamaConfig();
        cfg.devPcEndpoint = QStringLiteral("http://127.0.0.1:%1/api/generate").arg(slowServer.serverPort());
        cfg.timeoutMs = 300;
        cfg.allowMockExecution = false;
        orch.setOllamaConfig(cfg);

        QString err;
        const QJsonObject zciEnv{
            {QStringLiteral("schema"), QStringLiteral("zethropol.zci.ancha-job.v1")},
            {QStringLiteral("subsystem"), QStringLiteral("ZCI")},
            {QStringLiteral("parameters"), QJsonObject{{QStringLiteral("prompt"), QStringLiteral("Timeout testi")}}}
        };
        const QString id = orch.submitJob(zciEnv, JobPriority::Normal, QString(), 0, QString(), &err);
        QVERIFY(!id.isEmpty());
        QCOMPARE(orch.dispatchNext(&err), id);

        const AnchaJob *job = orch.findJob(id);
        QVERIFY(job != nullptr);
        QCOMPARE(job->status, JobStatus::Failed);
        QVERIFY2(job->errorMessage.contains(QStringLiteral("zaman aşımına uğradı"))
                 && job->errorMessage.contains(QStringLiteral("300 ms")),
                 qPrintable(job->errorMessage));

        for (QTcpSocket *s : heldSockets) {
            s->close();
            s->deleteLater();
        }
    }
};

QTEST_GUILESS_MAIN(AnchaCoreTest)
#include "AnchaCoreTest.moc"
