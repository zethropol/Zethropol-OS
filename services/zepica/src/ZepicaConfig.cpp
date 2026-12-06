#include "ZepicaConfig.h"
#include "ZepicaStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <QUrl>
#include <QStandardPaths>

namespace zethropol::zepica {

namespace {

QString expandHomePath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed == QStringLiteral("~")) {
        return QDir::homePath();
    }
    if (trimmed.startsWith(QStringLiteral("~/"))) {
        return QDir::home().filePath(trimmed.mid(2));
    }
    return trimmed;
}

bool isKnownBackendName(const QString &name)
{
    return name == QStringLiteral("local-dev")
        || name == QStringLiteral("http-worker")
        || name == QStringLiteral("ancha-remote")
        || name == QStringLiteral("sdcpp-vulkan")
        || name == QStringLiteral("sdcpp-cpu");
}

bool parseBoolStrict(const QString &raw, bool *out)
{
    const QString v = raw.trimmed().toLower();
    if (v == QStringLiteral("true") || v == QStringLiteral("1") || v == QStringLiteral("yes")) {
        if (out) *out = true;
        return true;
    }
    if (v == QStringLiteral("false") || v == QStringLiteral("0") || v == QStringLiteral("no")) {
        if (out) *out = false;
        return true;
    }
    return false;
}

} // namespace

QString defaultZepicaModelsDir()
{
    return QDir(ZepicaStore::defaultBaseDataDir()).filePath(QStringLiteral("models"));
}

QString defaultZepicaConfigPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
        .filePath(QStringLiteral("zethropol/zepica.conf"));
}

ZepicaConfig defaultZepicaConfig()
{
    ZepicaConfig cfg;
    cfg.outputDir = ZepicaStore::defaultBaseDataDir();
    cfg.modelDir = defaultZepicaModelsDir();
    return cfg;
}

ZepicaConfigLoadResult loadZepicaConfig(const QString &configPath)
{
    ZepicaConfigLoadResult res;
    res.config = defaultZepicaConfig();

    const QString path = configPath.trimmed();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        // Missing config file is not an error; return safe defaults without creating any file
        res.ok = true;
        res.fileFound = false;
        res.config.configSource = QStringLiteral("defaults");
        return res;
    }

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        res.ok = false;
        res.fileFound = true;
        res.errors.append(QStringLiteral("Yapılandırma dosyası açılamadı: %1").arg(f.errorString()));
        return res;
    }

    res.fileFound = true;
    res.config.configSource = path;

    QTextStream in(&f);
    QString currentSection;
    QSet<QString> seenKeys;
    int lineNo = 0;

    while (!in.atEnd()) {
        ++lineNo;
        const QString rawLine = in.readLine().trimmed();
        if (rawLine.isEmpty() || rawLine.startsWith(QLatin1Char('#')) || rawLine.startsWith(QLatin1Char(';'))) {
            continue;
        }
        if (rawLine.startsWith(QLatin1Char('[')) && rawLine.endsWith(QLatin1Char(']'))) {
            currentSection = rawLine.mid(1, rawLine.size() - 2).trimmed().toLower();
            continue;
        }
        const int eq = rawLine.indexOf(QLatin1Char('='));
        if (eq <= 0) {
            res.errors.append(QStringLiteral("Satır %1 geçersiz (anahtar=değer bekleniyor): %2").arg(lineNo).arg(rawLine));
            continue;
        }

        const QString key = rawLine.left(eq).trimmed().toLower();
        const QString val = rawLine.mid(eq + 1).trimmed();
        const QString canonicalKey = currentSection + QLatin1Char('.') + key;
        if (seenKeys.contains(canonicalKey)) {
            res.errors.append(QStringLiteral("Satır %1: Yinelenen yapılandırma anahtarı: %2").arg(lineNo).arg(key));
            continue;
        }
        seenKeys.insert(canonicalKey);

        if (key == QStringLiteral("output_dir")) {
            if (!val.isEmpty()) res.config.outputDir = expandHomePath(val);
        } else if (key == QStringLiteral("model_dir")) {
            if (!val.isEmpty()) res.config.modelDir = expandHomePath(val);
        } else if (key == QStringLiteral("active_backend") || key == QStringLiteral("default_backend")) {
            const QString b = val.toLower();
            if (!isKnownBackendName(b)) {
                res.errors.append(QStringLiteral("Satır %1: Desteklenmeyen backend: %2").arg(lineNo).arg(val));
            } else {
                res.config.defaultBackend = b;
            }
        } else if (key == QStringLiteral("strict_mode")) {
            bool parsed = false;
            if (!parseBoolStrict(val, &parsed)) {
                res.errors.append(QStringLiteral("Satır %1: Geçersiz strict_mode değeri: %2").arg(lineNo).arg(val));
            } else {
                res.config.strictMode = parsed;
            }
        } else if (key == QStringLiteral("backend_url") || key == QStringLiteral("worker_endpoint")) {
            if (!val.isEmpty()) {
                const QUrl u(val);
                const QString sch = u.scheme().toLower();
                if (!u.isValid() || u.host().isEmpty()
                    || (sch != QStringLiteral("http") && sch != QStringLiteral("https"))) {
                    res.errors.append(QStringLiteral("Satır %1: Geçersiz worker URL'si: %2").arg(lineNo).arg(val));
                } else {
                    res.config.workerEndpoint = val;
                }
            }
        } else if (key == QStringLiteral("timeout_ms") || key == QStringLiteral("worker_timeout_ms")) {
            bool numOk = false;
            const int ms = val.toInt(&numOk);
            if (!numOk || ms < 200 || ms > 600000) {
                res.errors.append(QStringLiteral("Satır %1: Geçersiz timeout_ms (200..600000): %2").arg(lineNo).arg(val));
            } else {
                res.config.workerTimeoutMs = ms;
            }
        } else if (key == QStringLiteral("inference_timeout_ms")) {
            bool numOk = false;
            const int ms = val.toInt(&numOk);
            if (!numOk || ms < 1000 || ms > 86400000) {
                res.errors.append(QStringLiteral("Satır %1: Geçersiz inference_timeout_ms (1000..86400000): %2").arg(lineNo).arg(val));
            } else {
                res.config.inferenceTimeoutMs = ms;
            }
        } else if (key == QStringLiteral("diagnostic_level")) {
            const QString level = val.toLower();
            if (level != QStringLiteral("normal") && level != QStringLiteral("verbose") && level != QStringLiteral("debug")) {
                res.errors.append(QStringLiteral("Satır %1: Geçersiz diagnostic_level: %2").arg(lineNo).arg(val));
            } else {
                res.config.diagnosticLevel = level;
            }
        } else if (key == QStringLiteral("diagnostics_max_file_bytes") || key == QStringLiteral("diagnostics_max_total_bytes")) {
            bool ok = false;
            const qint64 bytes = val.toLongLong(&ok);
            if (!ok || bytes < 0) {
                res.errors.append(QStringLiteral("Satır %1: Geçersiz diagnostics kotası: %2").arg(lineNo).arg(val));
            } else if (key == QStringLiteral("diagnostics_max_file_bytes")) {
                res.config.diagnosticsMaxFileBytes = bytes;
            } else {
                res.config.diagnosticsMaxTotalBytes = bytes;
            }
        } else if (key == QStringLiteral("quarantine_timeout_ms")) {
            bool ok = false;
            const int ms = val.toInt(&ok);
            if (!ok || ms < 1000 || ms > 86400000) {
                res.errors.append(QStringLiteral("Satır %1: Geçersiz quarantine_timeout_ms: %2").arg(lineNo).arg(val));
            } else {
                res.config.quarantineTimeoutMs = ms;
            }
        } else if (key == QStringLiteral("sdcpp_executable") || key == QStringLiteral("sdcpp_bin")) {
            if (!val.isEmpty()) res.config.sdCppExecutablePath = expandHomePath(val);
        } else if (key == QStringLiteral("default_model_id")) {
            res.config.defaultModelId = val;
        } else if (key == QStringLiteral("allowed_backends")) {
            const QStringList parts = val.split(QRegularExpression(QStringLiteral("[,;\\s]+")), Qt::SkipEmptyParts);
            QStringList normalized;
            for (const QString &p : parts) {
                const QString b = p.trimmed().toLower();
                if (!isKnownBackendName(b)) {
                    res.errors.append(QStringLiteral("Satır %1: allowed_backends içinde geçersiz backend: %2").arg(lineNo).arg(p));
                } else if (!normalized.contains(b)) {
                    normalized.append(b);
                }
            }
            if (!normalized.isEmpty()) {
                res.config.allowedBackends = normalized;
            }
        } else if (key == QStringLiteral("default_mode")
                   || key == QStringLiteral("default_profile")
                   || key == QStringLiteral("ancha_endpoint")) {
            res.warnings.append(QStringLiteral("Satır %1: Eski uyumluluk anahtarı kullanıldı: %2").arg(lineNo).arg(key));
        } else {
            res.errors.append(QStringLiteral("Satır %1: Bilinmeyen yapılandırma anahtarı: %2").arg(lineNo).arg(key));
        }
    }

    if (!res.config.allowedBackends.contains(res.config.defaultBackend)) {
        res.errors.append(QStringLiteral("Varsayılan backend (%1) allowed_backends listesinde değil.")
                              .arg(res.config.defaultBackend));
    }

    res.ok = res.errors.isEmpty();
    return res;
}

} // namespace zethropol::zepica
