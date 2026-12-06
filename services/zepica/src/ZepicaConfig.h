#pragma once

#include <QString>
#include <QStringList>

namespace zethropol::zepica {

struct ZepicaConfig {
    QString defaultBackend = QStringLiteral("local-dev");
    QString modelDir;
    QString outputDir;
    bool strictMode = false;
    QString workerEndpoint;
    int workerTimeoutMs = 10000;
    QString sdCppExecutablePath;
    int inferenceTimeoutMs = 1800000;
    QString diagnosticLevel = QStringLiteral("normal");
    qint64 diagnosticsMaxFileBytes = 4 * 1024 * 1024;
    qint64 diagnosticsMaxTotalBytes = 256 * 1024 * 1024;
    int quarantineTimeoutMs = 30000;
    QString defaultModelId;
    QStringList allowedBackends = {
        QStringLiteral("local-dev"),
        QStringLiteral("http-worker"),
        QStringLiteral("ancha-remote"),
        QStringLiteral("sdcpp-vulkan")
    };
    QString configSource = QStringLiteral("defaults");
};

struct ZepicaConfigLoadResult {
    bool ok = true;
    bool fileFound = false;
    ZepicaConfig config;
    QStringList errors;
    QStringList warnings;
};

QString defaultZepicaModelsDir();
QString defaultZepicaConfigPath();
ZepicaConfig defaultZepicaConfig();
ZepicaConfigLoadResult loadZepicaConfig(const QString &configPath = QString());

} // namespace zethropol::zepica
