#pragma once

#include "FlightTypes.h"
#include <QString>

namespace zethropol::airradar {

class AirRadarStore {
public:
    explicit AirRadarStore(const QString &configDirOverride = QString());

    QString databasePath() const { return m_dbPath; }
    AirRadarConfig loadConfig() const;
    bool saveConfig(const AirRadarConfig &config) const;

private:
    bool ensureSchema(const QString &connectionName) const;
    QString m_configDir;
    QString m_dbPath;
};

} // namespace zethropol::airradar
