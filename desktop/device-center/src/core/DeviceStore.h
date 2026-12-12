#pragma once

#include "core/DeviceTypes.h"

#include <QList>
#include <QString>

namespace zethropol::devicecenter {

class DeviceStore {
public:
    static constexpr int kMinSupportedRegistrySchemaVersion = 1;
    static constexpr int kRegistrySchemaVersion = 3;

    explicit DeviceStore(const QString &baseDirOverride = QString());

    QString baseDir() const { return m_baseDir; }
    QString registryFilePath() const;
    QString configFilePath() const;

    QList<DeviceRecord> loadRegistry(DeviceError *errorOut = nullptr) const;
    DeviceError saveRegistry(const QList<DeviceRecord> &devices) const;

    DeviceCenterConfig loadConfig(DeviceError *errorOut = nullptr) const;
    DeviceError saveConfig(const DeviceCenterConfig &config) const;

private:
    static DeviceError writeJsonAtomic(const QString &filePath, const QJsonObject &rootObj);
    static QJsonObject readJsonObject(const QString &filePath, bool *existsOut, DeviceError *errorOut);

    QString m_baseDir;
};

} // namespace zethropol::devicecenter
