#include "AnchaModel.h"
#include "AnchaOrchestrator.h"
#include "AnchaTypes.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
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
            QCOMPARE(orch.findJob(ids.at(0))->status, JobStatus::Completed);
            QCOMPARE(orch.findJob(ids.at(1))->status, JobStatus::Queued);
            QCOMPARE(orch.findJob(ids.at(2))->status, JobStatus::Queued);

            // Run remaining 2 jobs (ZETONE + ZEPICA)
            const int rem = orch.runAllPending(&err);
            QCOMPARE(rem, 2);
            QCOMPARE(orch.findJob(ids.at(1))->status, JobStatus::Completed);
            QCOMPARE(orch.findJob(ids.at(2))->status, JobStatus::Completed);
        }

        // Verify atomic state.json on disk and reload cleanly
        const QString stateFile = dataDir + QStringLiteral("/state.json");
        QVERIFY(QFile::exists(stateFile));

        AnchaOrchestrator reloaded(dataDir);
        QCOMPARE(reloaded.jobs().size(), 3);
        for (const QString &id : ids) {
            QVERIFY(reloaded.findJob(id) != nullptr);
            QCOMPARE(reloaded.findJob(id)->status, JobStatus::Completed);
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
};

QTEST_GUILESS_MAIN(AnchaCoreTest)
#include "AnchaCoreTest.moc"
