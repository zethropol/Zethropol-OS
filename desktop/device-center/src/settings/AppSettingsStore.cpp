#include "settings/AppSettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::devicecenter {

AppSettingsStore::AppSettingsStore(const QString &storageDir)
    : m_storageDir(storageDir.isEmpty()
                       ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                       : storageDir)
{
}

QString AppSettingsStore::settingsFilePath() const
{
    return QDir(m_storageDir).filePath(QStringLiteral("app_settings.json"));
}

AppSettingsLoadResult AppSettingsStore::load(AppSettings &outSettings)
{
    outSettings = AppSettings{};
    AppSettingsLoadResult res;
    const QString path = settingsFilePath();

    QFile file(path);
    if (!file.exists()) {
        res.ok = true;
        res.fileMissing = true;
        m_protected = false;
        return res;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        res.ok = false;
        res.errorMessage = QStringLiteral("Ayar dosyası okunamadı: %1").arg(file.errorString());
        return res;
    }

    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Bozuk app_settings.json: %1").arg(parseErr.errorString());
        m_protected = true;
        return res;
    }

    const QJsonObject root = doc.object();
    const int schema = root.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (schema != kSchemaVersion) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = QStringLiteral("Desteklenmeyen app_settings şema sürümü: %1").arg(schema);
        m_protected = true;
        return res;
    }

    AppSettings parsed;
    const QJsonObject gen = root.value(QStringLiteral("general")).toObject();
    parsed.general.defaultWorkspaceTab = gen.value(QStringLiteral("defaultWorkspaceTab")).toString(parsed.general.defaultWorkspaceTab);
    parsed.general.historyDefaultViewMode = gen.value(QStringLiteral("historyDefaultViewMode")).toString(parsed.general.historyDefaultViewMode);
    parsed.general.rememberWindowSize = gen.value(QStringLiteral("rememberWindowSize")).toBool(parsed.general.rememberWindowSize);

    const QJsonObject tr = root.value(QStringLiteral("transfer")).toObject();
    parsed.transfer.defaultDownloadDir = tr.value(QStringLiteral("defaultDownloadDir")).toString();
    parsed.transfer.alwaysConfirmOverwrite = tr.value(QStringLiteral("alwaysConfirmOverwrite")).toBool(parsed.transfer.alwaysConfirmOverwrite);
    parsed.transfer.showTransferWindowOnEnqueue = tr.value(QStringLiteral("showTransferWindowOnEnqueue")).toBool(parsed.transfer.showTransferWindowOnEnqueue);

    const QJsonObject perf = root.value(QStringLiteral("performance")).toObject();
    parsed.performance.cpuHighPercent = perf.value(QStringLiteral("cpuHighPercent")).toDouble(parsed.performance.cpuHighPercent);
    parsed.performance.ramHighPercent = perf.value(QStringLiteral("ramHighPercent")).toDouble(parsed.performance.ramHighPercent);
    parsed.performance.batteryLowPercent = perf.value(QStringLiteral("batteryLowPercent")).toInt(parsed.performance.batteryLowPercent);
    parsed.performance.batteryTempHighC = perf.value(QStringLiteral("batteryTempHighC")).toDouble(parsed.performance.batteryTempHighC);
    parsed.performance.storageHighPercent = perf.value(QStringLiteral("storageHighPercent")).toDouble(parsed.performance.storageHighPercent);
    parsed.performance.monitoringIntervalSeconds = perf.value(QStringLiteral("monitoringIntervalSeconds")).toInt(parsed.performance.monitoringIntervalSeconds);

    const QJsonObject adv = root.value(QStringLiteral("advanced")).toObject();
    parsed.advanced.diagnosticsLoggingEnabled = adv.value(QStringLiteral("diagnosticsLoggingEnabled")).toBool(parsed.advanced.diagnosticsLoggingEnabled);

    QString valErr;
    if (!parsed.validate(&valErr)) {
        res.ok = false;
        res.corruptOrUnsupported = true;
        res.errorMessage = valErr;
        m_protected = true;
        return res;
    }

    outSettings = parsed;
    m_protected = false;
    res.ok = true;
    return res;
}

bool AppSettingsStore::save(const AppSettings &settings, QString *errorOut, bool forceOverwrite)
{
    const QString path = settingsFilePath();
    if (!forceOverwrite && m_protected) {
        if (errorOut) {
            *errorOut = QStringLiteral("Bozuk veya desteklenmeyen şemalı app_settings.json koruma altında; üzerine yazılmadı.");
        }
        return false;
    }

    QString valErr;
    if (!settings.validate(&valErr)) {
        if (errorOut) *errorOut = valErr;
        return false;
    }

    QDir().mkpath(m_storageDir);

    QJsonObject gen;
    gen.insert(QStringLiteral("defaultWorkspaceTab"), settings.general.defaultWorkspaceTab);
    gen.insert(QStringLiteral("historyDefaultViewMode"), settings.general.historyDefaultViewMode);
    gen.insert(QStringLiteral("rememberWindowSize"), settings.general.rememberWindowSize);

    QJsonObject tr;
    tr.insert(QStringLiteral("defaultDownloadDir"), settings.transfer.defaultDownloadDir);
    tr.insert(QStringLiteral("alwaysConfirmOverwrite"), settings.transfer.alwaysConfirmOverwrite);
    tr.insert(QStringLiteral("showTransferWindowOnEnqueue"), settings.transfer.showTransferWindowOnEnqueue);

    QJsonObject perf;
    perf.insert(QStringLiteral("cpuHighPercent"), settings.performance.cpuHighPercent);
    perf.insert(QStringLiteral("ramHighPercent"), settings.performance.ramHighPercent);
    perf.insert(QStringLiteral("batteryLowPercent"), settings.performance.batteryLowPercent);
    perf.insert(QStringLiteral("batteryTempHighC"), settings.performance.batteryTempHighC);
    perf.insert(QStringLiteral("storageHighPercent"), settings.performance.storageHighPercent);
    perf.insert(QStringLiteral("monitoringIntervalSeconds"), settings.performance.monitoringIntervalSeconds);

    QJsonObject adv;
    adv.insert(QStringLiteral("diagnosticsLoggingEnabled"), settings.advanced.diagnosticsLoggingEnabled);

    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    root.insert(QStringLiteral("general"), gen);
    root.insert(QStringLiteral("transfer"), tr);
    root.insert(QStringLiteral("performance"), perf);
    root.insert(QStringLiteral("advanced"), adv);

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }

    m_protected = false;
    ++m_writeCount;
    return true;
}

} // namespace zethropol::devicecenter
