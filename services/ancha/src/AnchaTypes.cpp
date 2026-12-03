#include "AnchaTypes.h"

namespace zethropol::ancha {

QString executionProfileToString(ExecutionProfile p)
{
    return p == ExecutionProfile::AnchaProduction
        ? QStringLiteral("ancha-prod")
        : QStringLiteral("dev-pc");
}

ExecutionProfile executionProfileFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("dev-pc") || v == QStringLiteral("dev") || v == QStringLiteral("development")) {
        if (ok) *ok = true;
        return ExecutionProfile::DevPc;
    }
    if (v == QStringLiteral("ancha-prod") || v == QStringLiteral("prod") || v == QStringLiteral("production")) {
        if (ok) *ok = true;
        return ExecutionProfile::AnchaProduction;
    }
    if (ok) *ok = false;
    return ExecutionProfile::DevPc;
}

QString executionProfileLabelTr(ExecutionProfile p)
{
    return p == ExecutionProfile::AnchaProduction
        ? QStringLiteral("ANCHA Üretim Bilgisayarı (Tam Kapasite)")
        : QStringLiteral("dev-pc Geliştirme & Temel Test Profili");
}

ResourceBudget budgetForExecutionProfile(ExecutionProfile p)
{
    ResourceBudget b;
    b.profile = p;
    if (p == ExecutionProfile::AnchaProduction) {
        b.totalVramMb = 49152;
        b.totalRamMb = 131072;
    } else {
        b.totalVramMb = 16384;
        b.totalRamMb = 32768;
    }
    return b;
}

QString priorityToString(JobPriority p)
{
    switch (p) {
    case JobPriority::Low: return QStringLiteral("low");
    case JobPriority::High: return QStringLiteral("high");
    case JobPriority::Critical: return QStringLiteral("critical");
    case JobPriority::Normal:
    default: return QStringLiteral("normal");
    }
}

JobPriority priorityFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("low") || v == QStringLiteral("düşük")) return JobPriority::Low;
    if (v == QStringLiteral("high") || v == QStringLiteral("yüksek")) return JobPriority::High;
    if (v == QStringLiteral("critical") || v == QStringLiteral("kritik")) return JobPriority::Critical;
    return JobPriority::Normal;
}

QString priorityLabelTr(JobPriority p)
{
    switch (p) {
    case JobPriority::Low: return QStringLiteral("Düşük");
    case JobPriority::High: return QStringLiteral("Yüksek");
    case JobPriority::Critical: return QStringLiteral("Kritik");
    case JobPriority::Normal:
    default: return QStringLiteral("Normal");
    }
}

QString statusToString(JobStatus s)
{
    switch (s) {
    case JobStatus::Running: return QStringLiteral("running");
    case JobStatus::Completed: return QStringLiteral("completed");
    case JobStatus::Failed: return QStringLiteral("failed");
    case JobStatus::Cancelled: return QStringLiteral("cancelled");
    case JobStatus::Mocked: return QStringLiteral("mocked");
    case JobStatus::CompletedDegraded: return QStringLiteral("completed_degraded");
    case JobStatus::Queued:
    default: return QStringLiteral("queued");
    }
}

JobStatus statusFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("running")) return JobStatus::Running;
    if (v == QStringLiteral("completed")) return JobStatus::Completed;
    if (v == QStringLiteral("failed")) return JobStatus::Failed;
    if (v == QStringLiteral("cancelled")) return JobStatus::Cancelled;
    if (v == QStringLiteral("mocked")) return JobStatus::Mocked;
    if (v == QStringLiteral("completed_degraded") || v == QStringLiteral("degraded")) return JobStatus::CompletedDegraded;
    return JobStatus::Queued;
}

QString statusLabelTr(JobStatus s)
{
    switch (s) {
    case JobStatus::Running: return QStringLiteral("Çalışıyor");
    case JobStatus::Completed: return QStringLiteral("Tamamlandı");
    case JobStatus::Failed: return QStringLiteral("Hatalı");
    case JobStatus::Cancelled: return QStringLiteral("İptal");
    case JobStatus::Mocked: return QStringLiteral("Sahte (Mock)");
    case JobStatus::CompletedDegraded: return QStringLiteral("Yedek (Fallback)");
    case JobStatus::Queued:
    default: return QStringLiteral("Kuyrukta");
    }
}

bool isJobStatusSatisfied(JobStatus s, bool allowDegradedContinuation)
{
    if (s == JobStatus::Completed) return true;
    if (allowDegradedContinuation && (s == JobStatus::Mocked || s == JobStatus::CompletedDegraded)) {
        return true;
    }
    return false;
}

bool jobDegradedUpstream(const AnchaJob &job)
{
    return job.result.value(QStringLiteral("degradedUpstream")).toBool(false);
}

QString jobExecutionBackend(const AnchaJob &job)
{
    return job.result.value(QStringLiteral("executionBackend")).toString().trimmed();
}

QString jobUsedModel(const AnchaJob &job)
{
    const QString ollamaModel = job.result.value(QStringLiteral("ollamaModel")).toString().trimmed();
    if (!ollamaModel.isEmpty()) return ollamaModel;
    const QString profileId = job.result.value(QStringLiteral("profileId")).toString().trimmed();
    if (!profileId.isEmpty()) return profileId;
    const QString genreId = job.result.value(QStringLiteral("genreId")).toString().trimmed();
    if (!genreId.isEmpty()) return genreId;
    return job.modelId;
}

bool jobFallbackUsed(const AnchaJob &job)
{
    return job.result.value(QStringLiteral("fallbackUsed")).toBool(false);
}

QString jobFallbackReason(const AnchaJob &job)
{
    return job.result.value(QStringLiteral("fallbackReason")).toString().trimmed();
}

QString jobExecutionModeLabelTr(const AnchaJob &job)
{
    const QString backend = jobExecutionBackend(job);
    if (backend == QStringLiteral("ollama")) {
        return job.status == JobStatus::Failed
            ? QStringLiteral("Gerçek (Ollama — Hata)")
            : QStringLiteral("Gerçek (Ollama)");
    }
    if (backend == QStringLiteral("local-cli")) {
        return job.status == JobStatus::Failed
            ? QStringLiteral("Gerçek (CLI — Hata)")
            : QStringLiteral("Gerçek (CLI)");
    }
    if (backend == QStringLiteral("local-mock-fallback") || jobFallbackUsed(job)) {
        return QStringLiteral("Yedek (Mock Fallback)");
    }
    if (backend == QStringLiteral("local-mock")) {
        return QStringLiteral("Sahte (Mock)");
    }
    if (job.status == JobStatus::Queued) return QStringLiteral("Bekliyor");
    if (job.status == JobStatus::Running) return QStringLiteral("Çalışıyor");
    if (job.status == JobStatus::Cancelled) return QStringLiteral("İptal");
    return QStringLiteral("Bilinmiyor");
}

QStringList jobArtifactPaths(const AnchaJob &job)
{
    QStringList paths;
    const QStringList keys = {
        QStringLiteral("imagePath"),
        QStringLiteral("audioPath"),
        QStringLiteral("lyricsPath"),
        QStringLiteral("metadataPath")
    };
    for (const QString &k : keys) {
        const QString p = job.result.value(k).toString().trimmed();
        if (!p.isEmpty() && !paths.contains(p)) {
            paths.append(p);
        }
    }
    return paths;
}

QVector<ModelWorkerInfo> defaultModelRegistry()
{
    return {
        {
            QStringLiteral("zci"),
            QStringLiteral("ZCI Dil & Konsept Motoru"),
            QStringLiteral("ZCI"),
            QStringLiteral("zethropol.zci.ancha-job.v1"),
            QStringLiteral("ollama://127.0.0.1:11434/api/generate"),
            {QStringLiteral("turkish-chat"), QStringLiteral("intent-routing"), QStringLiteral("creative-concept"), QStringLiteral("ollama-passive-standby")},
            4096,
            4096,
            2,
            0,
            true
        },
        {
            QStringLiteral("zekans"),
            QStringLiteral("Zekans Kod & Mühendislik Motoru"),
            QStringLiteral("ZEKANS"),
            QStringLiteral("zethropol.zekans.ancha-job.v1"),
            QStringLiteral("ollama://127.0.0.1:11434/api/generate"),
            {QStringLiteral("deterministic-coding"), QStringLiteral("staged-execution"), QStringLiteral("ollama-passive-standby")},
            4096,
            4096,
            1,
            0,
            true
        },
        {
            QStringLiteral("zepica"),
            QStringLiteral("ZEPICA Görsel Üretim Motoru"),
            QStringLiteral("ZEPICA"),
            QStringLiteral("zethropol.zepica.ancha-job.v1"),
            QStringLiteral("local-cli://zethropol-zepica-cli"),
            {QStringLiteral("anime"), QStringLiteral("photorealistic"), QStringLiteral("image/png")},
            6144,
            6144,
            1,
            0,
            true
        },
        {
            QStringLiteral("zetone"),
            QStringLiteral("ZETONE Türkçe Ses & Müzik Motoru"),
            QStringLiteral("ZETONE"),
            QStringLiteral("zethropol.zetone.ancha-job.v1"),
            QStringLiteral("local-cli://zethropol-zetone-cli"),
            {QStringLiteral("lyrics-generation"), QStringLiteral("genre-composition"), QStringLiteral("turkish-phonetics"), QStringLiteral("audio/wav")},
            4096,
            4096,
            1,
            0,
            true
        }
    };
}

bool validateJobEnvelope(const QJsonObject &envelope, QString *subsystemOut, QString *errorOut)
{
    auto fail = [&](const QString &msg) {
        if (errorOut) *errorOut = msg;
        return false;
    };

    const QString schema = envelope.value(QStringLiteral("schema")).toString().trimmed();
    const QString subsystem = envelope.value(QStringLiteral("subsystem")).toString().trimmed().toUpper();
    const QJsonObject params = envelope.value(QStringLiteral("parameters")).toObject();

    if (schema.isEmpty() || subsystem.isEmpty() || params.isEmpty()) {
        return fail(QStringLiteral("İş paketi schema, subsystem ve parameters alanlarını içermelidir."));
    }

    if (schema == QStringLiteral("zethropol.zepica.ancha-job.v1")) {
        if (subsystem != QStringLiteral("ZEPICA")) {
            return fail(QStringLiteral("ZEPICA şeması için subsystem='ZEPICA' olmalıdır."));
        }
        if (params.value(QStringLiteral("prompt")).toString().trimmed().isEmpty()) {
            return fail(QStringLiteral("ZEPICA iş paketinde parameters.prompt zorunludur."));
        }
        const int w = params.value(QStringLiteral("width")).toInt(0);
        const int h = params.value(QStringLiteral("height")).toInt(0);
        if (w < 256 || h < 256 || (w % 64) != 0 || (h % 64) != 0) {
            return fail(QStringLiteral("ZEPICA iş paketinde geçerli 64 katı genişlik/yükseklik gereklidir."));
        }
        const QString styleMode = params.value(QStringLiteral("styleMode")).toString().trimmed().toLower();
        if (!styleMode.isEmpty() && styleMode != QStringLiteral("anime")
            && styleMode != QStringLiteral("photorealistic") && styleMode != QStringLiteral("photo")) {
            return fail(QStringLiteral("ZEPICA iş paketinde styleMode 'anime' veya 'photorealistic' olmalıdır."));
        }
    } else if (schema == QStringLiteral("zethropol.zetone.ancha-job.v1")) {
        if (subsystem != QStringLiteral("ZETONE")) {
            return fail(QStringLiteral("ZETONE şeması için subsystem='ZETONE' olmalıdır."));
        }
        if (params.value(QStringLiteral("genreId")).toString().trimmed().isEmpty()) {
            return fail(QStringLiteral("ZETONE iş paketinde parameters.genreId zorunludur."));
        }
        const int bpm = params.value(QStringLiteral("tempoBpm")).toInt(0);
        if (bpm < 60 || bpm > 200) {
            return fail(QStringLiteral("ZETONE iş paketinde tempoBpm 60..200 aralığında olmalıdır."));
        }
    } else if (schema == QStringLiteral("zethropol.zci.ancha-job.v1")
               || schema == QStringLiteral("zethropol.zekans.ancha-job.v1")) {
        if (params.value(QStringLiteral("prompt")).toString().trimmed().isEmpty()
            && params.value(QStringLiteral("task")).toString().trimmed().isEmpty()) {
            return fail(QStringLiteral("ZCI/ZEKANS iş paketinde parameters.prompt veya parameters.task zorunludur."));
        }
    } else {
        return fail(QStringLiteral("Desteklenmeyen ANCHA iş paketi şeması: %1").arg(schema));
    }

    if (subsystemOut) *subsystemOut = subsystem;
    if (errorOut) errorOut->clear();
    return true;
}

} // namespace zethropol::ancha
