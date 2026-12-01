#include "AnchaTypes.h"

namespace zethropol::ancha {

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
    return JobStatus::Queued;
}

QString statusLabelTr(JobStatus s)
{
    switch (s) {
    case JobStatus::Running: return QStringLiteral("Çalışıyor");
    case JobStatus::Completed: return QStringLiteral("Tamamlandı");
    case JobStatus::Failed: return QStringLiteral("Hatalı");
    case JobStatus::Cancelled: return QStringLiteral("İptal");
    case JobStatus::Queued:
    default: return QStringLiteral("Kuyrukta");
    }
}

QVector<ModelWorkerInfo> defaultModelRegistry()
{
    return {
        {
            QStringLiteral("zci"),
            QStringLiteral("ZCI Dil & Konsept Motoru"),
            QStringLiteral("ZCI"),
            QStringLiteral("zethropol.zci.ancha-job.v1"),
            QStringLiteral("local-mock://zci"),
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
            QStringLiteral("local-mock://zekans"),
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
            QStringLiteral("local-mock://zepica"),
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
            QStringLiteral("local-mock://zetone"),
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
