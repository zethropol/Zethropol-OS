#include "AnchaOrchestrator.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

using namespace zethropol::ancha;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-ancha-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Zethropol OS ANCHA Çoklu Model Orkestrasyon CLI"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption statusOpt(QStringLiteral("status"), QStringLiteral("Orkestrasyon kuyruk ve kaynak özetini göster"));
    QCommandLineOption modelsOpt(QStringLiteral("models"), QStringLiteral("Kayıtlı AI model işçilerini listele"));
    QCommandLineOption historyOpt(QStringLiteral("history"), QStringLiteral("İş geçmişini listele"));
    QCommandLineOption submitFileOpt(QStringLiteral("submit-file"), QStringLiteral("JSON iş paketi dosyasını kuyruğa ekle"), QStringLiteral("path"));
    QCommandLineOption priorityOpt(QStringLiteral("priority"), QStringLiteral("Öncelik: low | normal | high | critical"), QStringLiteral("p"), QStringLiteral("normal"));
    QCommandLineOption pipelineOpt(QStringLiteral("pipeline"), QStringLiteral("Çoklu model yaratıcı iş akışı başlat (ZCI -> ZETONE + ZEPICA)"), QStringLiteral("theme"));
    QCommandLineOption profileOpt(QStringLiteral("profile"), QStringLiteral("Çalışma profili: dev-pc | ancha-prod"), QStringLiteral("name"));
    QCommandLineOption runAllOpt(QStringLiteral("run-all"), QStringLiteral("Kuyruktaki tüm uygun işleri yürüt"));
    QCommandLineOption dataDirOpt(QStringLiteral("data-dir"), QStringLiteral("ANCHA veri dizini"), QStringLiteral("dir"));
    QCommandLineOption allowMockOpt(QStringLiteral("allow-mock"), QStringLiteral("Test/geliştirme amaçlı mock ve fallback yürütmesine izin ver"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("JSON çıktısı ver"));

    parser.addOptions({
        statusOpt, modelsOpt, historyOpt, submitFileOpt, priorityOpt,
        pipelineOpt, profileOpt, runAllOpt, dataDirOpt, allowMockOpt, jsonOpt
    });
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    AnchaOrchestrator orch(parser.value(dataDirOpt));
    if (parser.isSet(allowMockOpt)) {
        orch.setAllowMockExecution(true);
    }

    if (parser.isSet(profileOpt)) {
        bool profOk = false;
        const ExecutionProfile prof = executionProfileFromString(parser.value(profileOpt), &profOk);
        if (!profOk) {
            err << "Hata: Geçersiz çalışma profili (dev-pc veya ancha-prod kullanın).\n";
            return 2;
        }
        QString profErr;
        if (!orch.setExecutionProfile(prof, &profErr)) {
            err << "Hata: " << profErr << "\n";
            return 1;
        }
    }

    if (parser.isSet(modelsOpt)) {
        if (parser.isSet(jsonOpt)) {
            QJsonArray arr;
            for (const ModelWorkerInfo &m : orch.models()) {
                arr.append(QJsonObject{
                    {QStringLiteral("id"), m.id},
                    {QStringLiteral("displayName"), m.displayName},
                    {QStringLiteral("subsystem"), m.subsystem},
                    {QStringLiteral("schemaVersion"), m.schemaVersion},
                    {QStringLiteral("vramMbRequired"), m.vramMbRequired},
                    {QStringLiteral("healthy"), m.healthy}
                });
            }
            out << QJsonDocument(arr).toJson(QJsonDocument::Indented);
        } else {
            for (const ModelWorkerInfo &m : orch.models()) {
                out << m.id << " [" << m.subsystem << "] " << m.displayName
                    << " | schema=" << m.schemaVersion
                    << " | VRAM=" << m.vramMbRequired << "MB"
                    << " | healthy=" << (m.healthy ? "true" : "false") << "\n";
            }
        }
        return 0;
    }

    if (parser.isSet(submitFileOpt)) {
        QFile f(parser.value(submitFileOpt));
        if (!f.open(QIODevice::ReadOnly)) {
            err << "Hata: Dosya açılamadı: " << f.errorString() << "\n";
            return 1;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) {
            err << "Hata: Geçersiz JSON iş paketi.\n";
            return 1;
        }
        QString submitErr;
        const QString jobId = orch.submitJob(doc.object(),
                                             priorityFromString(parser.value(priorityOpt)),
                                             QString(), 0, QString(), &submitErr);
        if (jobId.isEmpty()) {
            err << "Hata: " << submitErr << "\n";
            return 1;
        }
        out << "İş kuyruğa eklendi: " << jobId << "\n";
    }

    if (parser.isSet(pipelineOpt)) {
        QString pipeId;
        QString pipeErr;
        const QStringList ids = orch.submitCreativePipeline(
            parser.value(pipelineOpt), QStringLiteral("anatolian-synth"), QStringLiteral("anime"), &pipeId, &pipeErr);
        if (ids.isEmpty()) {
            err << "Hata: " << pipeErr << "\n";
            return 1;
        }
        out << "Çoklu model iş akışı oluşturuldu (" << pipeId << "): " << ids.join(QStringLiteral(", ")) << "\n";
    }

    if (parser.isSet(runAllOpt)) {
        QString runErr;
        const int processed = orch.runAllPending(&runErr);
        if (!runErr.isEmpty()) {
            err << "Uyarı: " << runErr << "\n";
        }
        out << "Yürütülen iş adımı sayısı: " << processed << "\n";
    }

    if (parser.isSet(historyOpt)) {
        if (parser.isSet(jsonOpt)) {
            QJsonArray arr;
            for (const AnchaJob &j : orch.jobs()) {
                arr.append(QJsonObject{
                    {QStringLiteral("id"), j.id},
                    {QStringLiteral("pipelineId"), j.pipelineId},
                    {QStringLiteral("stepIndex"), j.stepIndex},
                    {QStringLiteral("subsystem"), j.subsystem},
                    {QStringLiteral("schema"), j.schema},
                    {QStringLiteral("priority"), priorityToString(j.priority)},
                    {QStringLiteral("status"), statusToString(j.status)},
                    {QStringLiteral("statusLabel"), statusLabelTr(j.status)},
                    {QStringLiteral("executionBackend"), jobExecutionBackend(j)},
                    {QStringLiteral("executionModeLabel"), jobExecutionModeLabelTr(j)},
                    {QStringLiteral("usedModel"), jobUsedModel(j)},
                    {QStringLiteral("fallbackUsed"), jobFallbackUsed(j)},
                    {QStringLiteral("fallbackReason"), jobFallbackReason(j)},
                    {QStringLiteral("errorMessage"), j.errorMessage},
                    {QStringLiteral("artifacts"), QJsonArray::fromStringList(jobArtifactPaths(j))}
                });
            }
            out << QJsonDocument(arr).toJson(QJsonDocument::Indented);
        } else {
            for (const AnchaJob &j : orch.jobs()) {
                const QString backend = jobExecutionBackend(j);
                const QString model = jobUsedModel(j);
                const QString mode = jobExecutionModeLabelTr(j);
                const QString fbReason = jobFallbackReason(j);
                const QStringList artifacts = jobArtifactPaths(j);
                out << j.id.left(8)
                    << " | " << j.subsystem
                    << " | " << priorityToString(j.priority)
                    << " | " << statusToString(j.status)
                    << " | backend=" << (backend.isEmpty() ? QStringLiteral("-") : backend)
                    << " | model=" << (model.isEmpty() ? QStringLiteral("-") : model)
                    << " | mode=" << mode;
                if (!fbReason.isEmpty()) {
                    out << " | fallback=" << fbReason;
                } else if (!j.errorMessage.isEmpty()) {
                    out << " | error=" << j.errorMessage;
                }
                if (!artifacts.isEmpty()) {
                    out << " | artifacts=" << artifacts.join(QStringLiteral(","));
                }
                out << "\n";
            }
        }
        return 0;
    }

    if (parser.isSet(statusOpt) || (!parser.isSet(submitFileOpt) && !parser.isSet(pipelineOpt) && !parser.isSet(runAllOpt))) {
        int queued = 0, completed = 0, degraded = 0, mocked = 0, failed = 0;
        for (const AnchaJob &j : orch.jobs()) {
            if (j.status == JobStatus::Queued) ++queued;
            else if (j.status == JobStatus::Completed) ++completed;
            else if (j.status == JobStatus::CompletedDegraded) ++degraded;
            else if (j.status == JobStatus::Mocked) ++mocked;
            else if (j.status == JobStatus::Failed) ++failed;
        }
        const ResourceBudget b = orch.budget();
        if (parser.isSet(jsonOpt)) {
            QJsonObject o{
                {QStringLiteral("executionProfile"), executionProfileToString(orch.executionProfile())},
                {QStringLiteral("executionProfileLabel"), executionProfileLabelTr(orch.executionProfile())},
                {QStringLiteral("allowMockExecution"), orch.allowMockExecution()},
                {QStringLiteral("totalJobs"), static_cast<int>(orch.jobs().size())},
                {QStringLiteral("queued"), queued},
                {QStringLiteral("completed"), completed},
                {QStringLiteral("degraded"), degraded},
                {QStringLiteral("mocked"), mocked},
                {QStringLiteral("failed"), failed},
                {QStringLiteral("models"), static_cast<int>(orch.models().size())},
                {QStringLiteral("totalVramMb"), b.totalVramMb},
                {QStringLiteral("totalRamMb"), b.totalRamMb}
            };
            out << QJsonDocument(o).toJson(QJsonDocument::Indented);
        } else {
            out << "ANCHA Durumu [" << executionProfileToString(orch.executionProfile()) << "] — Modeller: " << orch.models().size()
                << " | Toplam İş: " << orch.jobs().size()
                << " (Kuyrukta: " << queued << ", Gerçek Tamamlanan: " << completed
                << ", Yedek: " << degraded << ", Mock: " << mocked << ", Hatalı: " << failed << ")\n"
                << "Kaynak Bütçesi — VRAM: " << b.totalVramMb << " MB | RAM: " << b.totalRamMb << " MB\n";
        }
    }
    return 0;
}
