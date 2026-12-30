#include "PhoneBridgeStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace zethropol::phonebridge {

PhoneBridgeStore::PhoneBridgeStore(const QString &dataDir)
    : m_dataDir(dataDir.trimmed().isEmpty() ? defaultDataDir() : dataDir.trimmed())
{
}

QString PhoneBridgeStore::defaultDataDir()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!base.isEmpty()) {
        return QDir(base).filePath(QStringLiteral("zethropol-phone-bridge"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-phone-bridge"));
}

QString PhoneBridgeStore::dataDir() const
{
    return m_dataDir;
}

QString PhoneBridgeStore::stateFilePath() const
{
    return QDir(m_dataDir).filePath(QStringLiteral("state.json"));
}

bool PhoneBridgeStore::load(BridgePersistedState *outState, QString *errorOut) const
{
    if (!outState) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz hedef durum işaretçisi.");
        return false;
    }

    const QString path = stateFilePath();
    QFile file(path);
    if (!file.exists()) {
        *outState = BridgePersistedState{};
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("Durum dosyası okunamadı: %1").arg(file.errorString());
        return false;
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Durum JSON ayrıştırma hatası: %1").arg(parseErr.errorString());
        return false;
    }

    const QJsonObject root = doc.object();
    BridgePersistedState loaded;
    loaded.schemaVersion = root.value(QStringLiteral("schemaVersion")).toInt(1);
    if (root.contains(QStringLiteral("device")) && root.value(QStringLiteral("device")).isObject()) {
        loaded.device = DeviceProfile::fromJson(root.value(QStringLiteral("device")).toObject());
    }
    if (root.contains(QStringLiteral("devices")) && root.value(QStringLiteral("devices")).isArray()) {
        for (const QJsonValue &v : root.value(QStringLiteral("devices")).toArray()) {
            if (v.isObject()) {
                loaded.devices.append(DeviceProfile::fromJson(v.toObject()));
            }
        }
    }
    loaded.activeDeviceId = root.value(QStringLiteral("activeDeviceId")).toString().trimmed();
    if (loaded.devices.isEmpty()) {
        loaded.devices.append(loaded.device);
        loaded.activeDeviceId = loaded.device.deviceId;
    } else {
        if (loaded.activeDeviceId.isEmpty()) {
            loaded.activeDeviceId = loaded.device.deviceId;
        }
        bool matched = false;
        for (const DeviceProfile &dp : loaded.devices) {
            if (dp.deviceId == loaded.activeDeviceId) {
                loaded.device = dp;
                matched = true;
                break;
            }
        }
        if (!matched) {
            loaded.device = loaded.devices.first();
            loaded.activeDeviceId = loaded.device.deviceId;
        }
    }
    if (root.contains(QStringLiteral("filterPolicy")) && root.value(QStringLiteral("filterPolicy")).isObject()) {
        loaded.filterPolicy = RelayFilterPolicy::fromJson(root.value(QStringLiteral("filterPolicy")).toObject());
    }
    for (const QJsonValue &v : root.value(QStringLiteral("queue")).toArray()) {
        if (v.isObject()) {
            loaded.queue.append(RelayNotification::fromJson(v.toObject()));
        }
    }
    for (const QJsonValue &v : root.value(QStringLiteral("history")).toArray()) {
        if (v.isObject()) {
            loaded.history.append(RelayNotification::fromJson(v.toObject()));
        }
    }

    *outState = loaded;
    return true;
}

bool PhoneBridgeStore::save(const BridgePersistedState &state, QString *errorOut) const
{
    QDir dir(m_dataDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) *errorOut = QStringLiteral("Veri dizini oluşturulamadı: %1").arg(m_dataDir);
        return false;
    }

    QJsonArray devicesArr;
    if (state.devices.isEmpty()) {
        devicesArr.append(state.device.toJson());
    } else {
        for (const DeviceProfile &dp : state.devices) {
            devicesArr.append(dp.toJson());
        }
    }
    QJsonArray queueArr;
    for (const RelayNotification &n : state.queue) {
        queueArr.append(n.toJson());
    }
    QJsonArray historyArr;
    for (const RelayNotification &n : state.history) {
        historyArr.append(n.toJson());
    }

    const QJsonObject root{
        {QStringLiteral("schemaVersion"), 2},
        {QStringLiteral("device"), state.device.toJson()},
        {QStringLiteral("devices"), devicesArr},
        {QStringLiteral("activeDeviceId"), state.activeDeviceId.isEmpty() ? state.device.deviceId : state.activeDeviceId},
        {QStringLiteral("filterPolicy"), state.filterPolicy.toJson()},
        {QStringLiteral("queue"), queueArr},
        {QStringLiteral("history"), historyArr}
    };

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile saveFile(stateFilePath());
    if (!saveFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) *errorOut = QStringLiteral("Atomik kayıt açılamadı: %1").arg(saveFile.errorString());
        return false;
    }
    if (saveFile.write(payload) != payload.size()) {
        saveFile.cancelWriting();
        if (errorOut) *errorOut = QStringLiteral("Atomik kayıt yazma hatası: %1").arg(saveFile.errorString());
        return false;
    }
    if (!saveFile.commit()) {
        if (errorOut) *errorOut = QStringLiteral("Atomik kayıt commit hatası: %1").arg(saveFile.errorString());
        return false;
    }
    return true;
}

} // namespace zethropol::phonebridge
